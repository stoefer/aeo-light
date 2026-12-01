"""Lokale webserver voor de framepositie-tool. Luistert alleen op localhost."""

from __future__ import annotations

from collections import OrderedDict
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import string
import threading
from urllib.parse import parse_qs, urlparse

from framepositie_core import __version__
from framepositie_core.demo import create_demo
from framepositie_core.detect import PERFORATION_PRESETS, normalize_perforation_mode
from framepositie_core.images import FRAME_EXTENSIONS, frame_thumbnail, preview_image
from framepositie_core.scan import (
    REPORT_NAME,
    ScanError,
    clean_prefix,
    list_frames,
    rename_frames,
    restore_moved,
    run_batch,
    run_scan,
    transfer_frames,
)

import io


WEB_ROOT = Path(__file__).resolve().parents[1] / "web"


def settings_path() -> Path:
    override = os.environ.get("FRAMEPOSITIE_SETTINGS")
    if override:
        return Path(override)
    return Path.home() / ".framepositie" / "settings.json"


def default_settings() -> dict[str, object]:
    return {
        "lineY": None,
        "topLineY": None,
        "fixedFolder": False,
        "fixedDestination": "",
        "sourcePath": "",
        "destination": "",
        "sensitivity": 50,
        "tolerance": 8,
        "referenceName": "",
        "moveFiles": True,
        "frameIndex": 0,
        "perforationMode": "donker",
        "perforationRegion": None,
        "regionPresets": [],
        "panels": {},
        "ranges": [],
        "projectPath": "",
        "projectName": "",
        "panelRatio": None,
        "renamePrefix": "Frame",
    }


def preset_payload() -> dict[str, dict[str, object]]:
    return {
        mode: {
            "tolerance": int(preset["tolerance"]),
            "sensitivity": int(preset["sensitivity"]),
            "hint": str(preset["hint"]),
        }
        for mode, preset in PERFORATION_PRESETS.items()
    }


def public_settings() -> dict[str, object]:
    settings = load_settings()
    settings["presets"] = preset_payload()
    return settings


def clean_ranges(value: object) -> list[dict[str, object]]:
    if not isinstance(value, list):
        return []
    cleaned: list[dict[str, object]] = []
    for item in value[:80]:
        if not isinstance(item, dict):
            continue
        numbers = {}
        valid = True
        for key, low, high in (
            ("fromFrame", 1, 1_000_000),
            ("toFrame", 1, 1_000_000),
            ("lineY", 0, 200_000),
            ("tolerance", 0, 100_000),
            ("searchRadius", 0, 100_000),
            ("sensitivity", 0, 100),
        ):
            raw = item.get(key)
            if isinstance(raw, bool) or not isinstance(raw, int) or not low <= raw <= high:
                valid = False
                break
            numbers[key] = raw
        if not valid or numbers["fromFrame"] > numbers["toFrame"]:
            continue
        raw_top = item.get("topLineY", None)
        if raw_top is None:
            top_line = None
        elif isinstance(raw_top, bool) or not isinstance(raw_top, int) or not 0 <= raw_top <= 200_000:
            continue
        else:
            top_line = raw_top
        folder = item.get("folder", "")
        reference = item.get("referenceName", "")
        identity = item.get("id", "")
        if not isinstance(folder, str) or not isinstance(reference, str) or not isinstance(identity, str):
            continue
        if "\x00" in folder or "\x00" in reference or len(folder) > 1024 or len(reference) > 255:
            continue
        cleaned.append(
            {
                "id": identity.strip()[:40] or f"{numbers['fromFrame']}-{numbers['toFrame']}",
                "folder": folder.strip(),
                "fromFrame": numbers["fromFrame"],
                "toFrame": numbers["toFrame"],
                "referenceName": reference.strip(),
                "lineY": numbers["lineY"],
                "topLineY": top_line,
                "tolerance": numbers["tolerance"],
                "searchRadius": numbers["searchRadius"],
                "sensitivity": numbers["sensitivity"],
                "selected": bool(item.get("selected", True)),
            }
        )
        mode = item.get("perforationMode")
        if mode in ("donker", "grijs", "transparant"):
            cleaned[-1]["perforationMode"] = mode
        region = clean_region(item.get("perforationRegion"), strict=False)
        if region is not None:
            cleaned[-1]["perforationRegion"] = region
    return cleaned


def clean_region(value: object, strict: bool = False) -> dict[str, int] | None:
    """A rectangle in image pixels. None clears it. A bad value is refused when strict."""
    if value is None:
        return None
    if not isinstance(value, dict):
        if strict:
            raise ValueError("Perforatiegebied is ongeldig.")
        return None
    numbers: dict[str, int] = {}
    for key in ("left", "top", "right", "bottom"):
        raw = value.get(key)
        if isinstance(raw, bool) or not isinstance(raw, int) or not 0 <= raw <= 200_000:
            if strict:
                raise ValueError("Perforatiegebied is ongeldig.")
            return None
        numbers[key] = raw
    left, right = sorted((numbers["left"], numbers["right"]))
    top, bottom = sorted((numbers["top"], numbers["bottom"]))
    if right - left < 4 or bottom - top < 4:
        if strict:
            raise ValueError("Perforatiegebied is te klein.")
        return None
    return {"left": left, "top": top, "right": right, "bottom": bottom}


def region_label(region: dict[str, int]) -> str:
    return f"{region['left']}–{region['right']} × {region['top']}–{region['bottom']}"


def clean_region_presets(value: object) -> list[dict[str, object]]:
    """Named perforation boxes. An empty name becomes the pixel values."""
    if not isinstance(value, list):
        return []
    cleaned: list[dict[str, object]] = []
    seen: set[str] = set()
    for item in value[:40]:
        if not isinstance(item, dict):
            continue
        region = clean_region(item.get("region"), strict=False)
        if region is None:
            continue
        raw_name = item.get("name", "")
        if not isinstance(raw_name, str) or "\x00" in raw_name:
            raw_name = ""
        name = " ".join(raw_name.split())[:80] or region_label(region)
        identity = item.get("id", "")
        if not isinstance(identity, str) or "\x00" in identity:
            identity = ""
        identity = identity.strip()[:40] or f"vak-{len(cleaned) + 1}"
        if identity in seen:
            continue
        seen.add(identity)
        cleaned.append({"id": identity, "name": name, "region": region})
    return cleaned


def clean_panels(value: object) -> dict[str, bool]:
    if not isinstance(value, dict):
        return {}
    panels: dict[str, bool] = {}
    for key in ("folders", "lines", "perforations", "measure", "ranges"):
        if key in value:
            panels[key] = bool(value[key])
    return panels


def load_settings() -> dict[str, object]:
    path = settings_path()
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return default_settings()
    return _interpret_settings(data)


def _interpret_settings(data: object) -> dict[str, object]:
    if not isinstance(data, dict):
        return default_settings()
    settings = default_settings()
    line = data.get("lineY")
    if isinstance(line, int) and not isinstance(line, bool) and 0 <= line <= 200_000:
        settings["lineY"] = line
    top = data.get("topLineY")
    if isinstance(top, int) and not isinstance(top, bool) and 0 <= top <= 200_000:
        settings["topLineY"] = top
    settings["fixedFolder"] = bool(data.get("fixedFolder"))
    destination = data.get("fixedDestination")
    if isinstance(destination, str) and "\x00" not in destination and len(destination) <= 1024:
        settings["fixedDestination"] = destination.strip()
    sensitivity = data.get("sensitivity")
    if isinstance(sensitivity, int) and not isinstance(sensitivity, bool) and 0 <= sensitivity <= 100:
        settings["sensitivity"] = sensitivity
    settings["ranges"] = clean_ranges(data.get("ranges"))
    source = data.get("sourcePath")
    if isinstance(source, str) and "\x00" not in source and len(source) <= 1024:
        settings["sourcePath"] = source.strip()
    destination = data.get("destination")
    if isinstance(destination, str) and "\x00" not in destination and len(destination) <= 1024:
        settings["destination"] = destination.strip()
    tolerance = data.get("tolerance")
    if isinstance(tolerance, int) and not isinstance(tolerance, bool) and 0 <= tolerance <= 100_000:
        settings["tolerance"] = tolerance
    reference = data.get("referenceName")
    if isinstance(reference, str) and "\x00" not in reference and len(reference) <= 255:
        settings["referenceName"] = reference.strip()
    if "moveFiles" in data:
        settings["moveFiles"] = bool(data.get("moveFiles"))
    frame_index = data.get("frameIndex")
    if isinstance(frame_index, int) and not isinstance(frame_index, bool) and 0 <= frame_index <= 1_000_000:
        settings["frameIndex"] = frame_index
    mode = data.get("perforationMode")
    if mode in ("donker", "grijs", "transparant"):
        settings["perforationMode"] = mode
    settings["perforationRegion"] = clean_region(data.get("perforationRegion"), strict=False)
    settings["regionPresets"] = clean_region_presets(data.get("regionPresets"))
    settings["panels"] = clean_panels(data.get("panels"))
    project_path = data.get("projectPath")
    if isinstance(project_path, str) and "\x00" not in project_path and len(project_path) <= 1024:
        settings["projectPath"] = project_path.strip()
    project_name = data.get("projectName")
    if isinstance(project_name, str) and "\x00" not in project_name and len(project_name) <= 80:
        settings["projectName"] = " ".join(project_name.split())
    settings["panelRatio"] = clean_panel_ratio(data.get("panelRatio"))
    try:
        settings["renamePrefix"] = clean_prefix(data.get("renamePrefix", "Frame"))
    except ScanError:
        settings["renamePrefix"] = "Frame"
    return settings


def clean_panel_ratio(value: object) -> float | None:
    """Share of the workspace used by the control panel. None keeps the automatic fit."""
    if value is None:
        return None
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return None
    ratio = float(value)
    if not 0.18 <= ratio <= 0.72:
        return None
    return round(ratio, 4)


def clean_project_name(value: object) -> str:
    """A project title that is also safe as a file name."""
    if not isinstance(value, str):
        raise ValueError("Geef het project een naam.")
    name = value.replace("\\", " ").replace("/", " ")
    for char in '<>:"|?*':
        name = name.replace(char, "")
    name = " ".join(name.split())
    lowered = name.casefold()
    for suffix in (".framepositie.json", ".json"):
        if lowered.endswith(suffix):
            name = name[: -len(suffix)].strip()
            lowered = name.casefold()
            break
    name = name.strip(" .")[:80]
    if not name or name in {".", ".."}:
        raise ValueError("Geef het project een naam.")
    return name


def _write_json(path: Path, payload: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")
    temporary.replace(path)


def save_project(directory: object, name: object, raw: object) -> dict[str, object]:
    if not isinstance(directory, str) or not directory.strip():
        raise ValueError("Kies een map voor het project.")
    if not isinstance(raw, dict):
        raise ValueError("Projectinstellingen zijn ongeldig.")
    folder = Path(directory).expanduser()
    if not folder.is_dir():
        raise ValueError(f"Geen map: {folder}")
    folder = folder.resolve()
    cleaned_name = clean_project_name(name)
    path = (folder / f"{cleaned_name}.framepositie.json").resolve()
    if path.parent != folder:
        raise ValueError("Projectnaam is ongeldig.")
    settings = _interpret_settings(raw)
    settings["projectName"] = cleaned_name
    settings["projectPath"] = str(path)
    document = {
        "kind": "framepositie-project",
        "name": cleaned_name,
        "settings": {
            key: value
            for key, value in settings.items()
            if key not in {"projectPath", "projectName"}
        },
    }
    _write_json(path, document)
    stored = update_settings(settings)
    return {"name": cleaned_name, "path": str(path), "settings": stored}


def open_project(raw_path: object) -> dict[str, object]:
    if not isinstance(raw_path, str) or not raw_path.strip() or "\x00" in raw_path:
        raise ValueError("Kies een projectbestand.")
    path = Path(raw_path).expanduser()
    if not path.is_file():
        raise ValueError("Projectbestand niet gevonden.")
    if not path.name.casefold().endswith(".framepositie.json"):
        raise ValueError("Kies een Framepositie-project (.framepositie.json).")
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        raise ValueError(f"Project niet leesbaar: {error}") from error
    if not isinstance(data, dict) or data.get("kind") != "framepositie-project":
        raise ValueError("Dit bestand is geen Framepositie-project.")
    raw_settings = data.get("settings")
    if not isinstance(raw_settings, dict):
        raise ValueError("Project bevat geen instellingen.")
    settings = _interpret_settings(raw_settings)
    raw_name = data.get("name")
    settings["projectName"] = clean_project_name(raw_name if isinstance(raw_name, str) else path.name)
    settings["projectPath"] = str(path.resolve())
    stored = update_settings(settings)
    return {"name": settings["projectName"], "path": settings["projectPath"], "settings": stored}


def reset_session() -> dict[str, object]:
    """Close the project: forget the session and unload the open frame folder."""
    with _lock:
        _state["folder"] = None
        _state["frames"] = []
    settings = default_settings()
    _write_json(settings_path(), settings)
    public = dict(settings)
    public["presets"] = preset_payload()
    return public


def _clean_path(value: object, message: str) -> str:
    if not isinstance(value, str) or "\x00" in value or len(value) > 1024:
        raise ValueError(message)
    return value.strip()


def update_settings(body: dict[str, object]) -> dict[str, object]:
    settings = load_settings()
    if "lineY" in body:
        value = body["lineY"]
        if value is None:
            settings["lineY"] = None
        elif isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 200_000:
            raise ValueError("Lijnpositie is geen geldig aantal pixels.")
        else:
            settings["lineY"] = value
    if "topLineY" in body:
        value = body["topLineY"]
        if value is None:
            settings["topLineY"] = None
        elif isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 200_000:
            raise ValueError("Bovenrand is geen geldig aantal pixels.")
        else:
            settings["topLineY"] = value
    if "fixedFolder" in body:
        settings["fixedFolder"] = bool(body["fixedFolder"])
    if "fixedDestination" in body:
        destination = body["fixedDestination"]
        if not isinstance(destination, str) or "\x00" in destination or len(destination) > 1024:
            raise ValueError("Bestemmingsmap is ongeldig.")
        settings["fixedDestination"] = destination.strip()
    if "sensitivity" in body:
        sensitivity = body["sensitivity"]
        if isinstance(sensitivity, bool) or not isinstance(sensitivity, int) or not 0 <= sensitivity <= 100:
            raise ValueError("Gevoeligheid moet een geheel getal van 0 tot 100 zijn.")
        settings["sensitivity"] = sensitivity
    if "ranges" in body:
        settings["ranges"] = clean_ranges(body.get("ranges"))
    if "sourcePath" in body:
        settings["sourcePath"] = _clean_path(body.get("sourcePath"), "Bronmap is ongeldig.")
    if "destination" in body:
        settings["destination"] = _clean_path(body.get("destination"), "Bestemmingsmap is ongeldig.")
    if "tolerance" in body:
        tolerance = body.get("tolerance")
        if isinstance(tolerance, bool) or not isinstance(tolerance, int) or not 0 <= tolerance <= 100_000:
            raise ValueError("Pixelafwijking moet een geheel getal zijn.")
        settings["tolerance"] = tolerance
    if "referenceName" in body:
        reference = body.get("referenceName")
        if not isinstance(reference, str) or "\x00" in reference or len(reference) > 255:
            raise ValueError("Referentieframe is ongeldig.")
        settings["referenceName"] = reference.strip()
    if "moveFiles" in body:
        settings["moveFiles"] = bool(body.get("moveFiles"))
    if "frameIndex" in body:
        frame_index = body.get("frameIndex")
        if isinstance(frame_index, bool) or not isinstance(frame_index, int) or not 0 <= frame_index <= 1_000_000:
            raise ValueError("Framenummer is ongeldig.")
        settings["frameIndex"] = frame_index
    if "perforationMode" in body:
        mode = body.get("perforationMode")
        if mode not in ("donker", "grijs", "transparant"):
            raise ValueError("Perforatie-achtergrond is ongeldig.")
        settings["perforationMode"] = mode
    if "perforationRegion" in body:
        settings["perforationRegion"] = clean_region(body.get("perforationRegion"), strict=True)
    if "regionPresets" in body:
        settings["regionPresets"] = clean_region_presets(body.get("regionPresets"))
    if "panels" in body:
        settings["panels"] = clean_panels(body.get("panels"))
    if "projectPath" in body:
        settings["projectPath"] = _clean_path(body.get("projectPath"), "Projectpad is ongeldig.")
    if "projectName" in body:
        raw_name = body.get("projectName")
        if raw_name is None or raw_name == "":
            settings["projectName"] = ""
        else:
            settings["projectName"] = clean_project_name(raw_name)
    if "panelRatio" in body:
        ratio = body.get("panelRatio")
        if ratio is None:
            settings["panelRatio"] = None
        else:
            cleaned = clean_panel_ratio(ratio)
            if cleaned is None:
                raise ValueError("Previewverdeling is ongeldig.")
            settings["panelRatio"] = cleaned
    if "renamePrefix" in body:
        settings["renamePrefix"] = clean_prefix(body.get("renamePrefix"))
    _write_json(settings_path(), settings)
    settings["presets"] = preset_payload()
    return settings


def list_drives() -> list[str]:
    """Schijven of koppelpunten die in de mapkiezer gekozen kunnen worden."""
    if os.name == "nt":
        if hasattr(os, "listdrives"):
            found = [item for item in os.listdrives() if item]
            if found:
                return found
        found = []
        for letter in string.ascii_uppercase:
            root = f"{letter}:\\"
            if Path(root).exists():
                found.append(root)
        return found

    drives = ["/"]
    for base in (Path("/mnt"), Path("/media"), Path("/run/media"), Path("/Volumes")):
        if not base.is_dir():
            continue
        try:
            children = sorted(base.iterdir(), key=lambda item: item.name.casefold())
        except OSError:
            continue
        for child in children:
            if child.is_dir() and not child.name.startswith("."):
                drives.append(str(child))
    return drives


def current_drive(path: Path, drives: list[str]) -> str | None:
    if os.name == "nt":
        anchor = path.drive
        if not anchor:
            return None
        for candidate in drives:
            if Path(candidate).drive.upper() == anchor.upper():
                return candidate
        return anchor + "\\"
    resolved = str(path)
    best = None
    best_length = -1
    for candidate in drives:
        prefix = candidate.rstrip("/") or "/"
        matches = resolved == prefix or resolved.startswith(prefix + "/")
        if prefix == "/":
            matches = resolved.startswith("/")
        if matches and len(prefix) > best_length:
            best = candidate
            best_length = len(prefix)
    return best

def _fresh_job() -> dict[str, object]:
    return {
        "running": False,
        "cancel": threading.Event(),
        "processed": 0,
        "total": 0,
        "error": None,
        "summary": None,
        "live": None,
        "thread": None,
    }


_lock = threading.Lock()
_state: dict[str, object] = {"folder": None, "frames": []}
_job: dict[str, object] = _fresh_job()
_thumbnails: OrderedDict[tuple[str, int, int], bytes] = OrderedDict()
_THUMBNAIL_CACHE = 240


def reset_state() -> None:
    with _lock:
        _state["folder"] = None
        _state["frames"] = []
        _job.clear()
        _job.update(_fresh_job())
        _thumbnails.clear()


def make_server(host: str, port: int) -> ThreadingHTTPServer:
    server = ThreadingHTTPServer((host, port), Handler)
    server.daemon_threads = True
    return server


def serve(host: str, port: int) -> None:
    server = make_server(host, port)
    bound_host, bound_port = server.server_address[:2]
    print(f"Framepositie {__version__} luistert op http://{bound_host}:{bound_port}")
    print("Stoppen met Ctrl+C.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nGestopt.")
    finally:
        server.server_close()


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt: str, *args: object) -> None:
        return

    def handle(self) -> None:
        try:
            super().handle()
        except ConnectionError:
            # The browser closed the socket, usually because a thumbnail
            # scrolled out of view before the bytes were written.
            self.close_connection = True

    def do_GET(self) -> None:
        parsed = urlparse(self.path)
        if parsed.path == "/api/health":
            self._send_json(200, {"ok": True, "version": __version__})
            return
        if parsed.path == "/api/settings":
            self._send_json(200, public_settings())
            return
        if parsed.path == "/api/browse":
            self._browse(parse_qs(parsed.query))
            return
        if parsed.path == "/api/preview":
            self._preview(parse_qs(parsed.query))
            return
        if parsed.path == "/api/frames":
            self._frames(parse_qs(parsed.query))
            return
        if parsed.path == "/api/thumb":
            self._thumb(parse_qs(parsed.query))
            return
        if parsed.path == "/api/logs":
            self._logs(parse_qs(parsed.query))
            return
        if parsed.path == "/api/text":
            self._text(parse_qs(parsed.query))
            return
        if parsed.path == "/api/job":
            self._send_json(200, _job_payload(include_details=True))
            return
        if parsed.path == "/":
            self._send_file(WEB_ROOT / "index.html", "text/html; charset=utf-8")
            return
        relative = parsed.path.lstrip("/")
        target = (WEB_ROOT / relative).resolve()
        if WEB_ROOT.resolve() not in target.parents and target != WEB_ROOT.resolve():
            self._send_json(404, {"error": "Niet gevonden."})
            return
        if target.is_file():
            self._send_file(target, _content_type(target))
            return
        self._send_json(404, {"error": "Niet gevonden."})

    def do_POST(self) -> None:
        parsed = urlparse(self.path)
        try:
            body = self._read_json()
        except ValueError as error:
            self._send_json(400, {"error": str(error)})
            return
        try:
            if parsed.path == "/api/open":
                self._open_folder(body)
            elif parsed.path == "/api/demo":
                self._open_demo()
            elif parsed.path == "/api/scan":
                self._start_scan(body)
            elif parsed.path == "/api/batch":
                self._start_batch(body)
            elif parsed.path == "/api/cancel":
                self._cancel()
            elif parsed.path == "/api/restore":
                self._restore(body)
            elif parsed.path == "/api/rename":
                self._rename(body)
            elif parsed.path == "/api/transfer":
                self._transfer(body)
            elif parsed.path == "/api/settings":
                self._send_json(200, update_settings(body))
            elif parsed.path == "/api/project/save":
                self._send_json(200, save_project(body.get("directory"), body.get("name"), body.get("settings")))
            elif parsed.path == "/api/project/open":
                self._send_json(200, open_project(body.get("path")))
            elif parsed.path == "/api/project/close":
                self._send_json(200, reset_session())
            else:
                self._send_json(404, {"error": "Niet gevonden."})
        except (ScanError, ValueError) as error:
            self._send_json(400, {"error": str(error)})
        except Exception as error:
            self._send_json(500, {"error": f"Onverwachte fout: {error}"})

    def _browse(self, query: dict[str, list[str]]) -> None:
        raw = query.get("path", [str(Path.home())])[0]
        path = Path(raw).expanduser()
        if not path.is_dir():
            self._send_json(400, {"error": f"Geen map: {path}"})
            return
        resolved = path.resolve()
        dirs = []
        image_count = 0
        try:
            entries = sorted(resolved.iterdir(), key=lambda item: item.name.casefold())
        except OSError as error:
            self._send_json(400, {"error": f"Map niet leesbaar: {error}"})
            return
        from framepositie_core.images import FRAME_EXTENSIONS

        list_projects = query.get("files", [""])[0] == "project"
        files: list[str] = []
        for entry in entries:
            if entry.name.startswith("."):
                continue
            if entry.is_dir():
                dirs.append(entry.name)
            elif entry.is_file() and entry.suffix.lower() in FRAME_EXTENSIONS:
                image_count += 1
            elif list_projects and entry.is_file() and entry.name.casefold().endswith(".framepositie.json"):
                files.append(entry.name)
        parent = None if resolved.parent == resolved else str(resolved.parent)
        drives = list_drives()
        self._send_json(
            200,
            {
                "path": str(resolved),
                "parent": parent,
                "dirs": dirs,
                "files": files,
                "imageCount": image_count,
                "drives": drives,
                "drive": current_drive(resolved, drives),
            },
        )

    def _open_folder(self, body: dict[str, object]) -> None:
        raw = str(body.get("path", "")).strip()
        if not raw:
            raise ScanError("Kies eerst een map.")
        folder = Path(raw).expanduser()
        frames = list_frames(folder)
        with _lock:
            _state["folder"] = folder.resolve()
            _state["frames"] = frames
        self._send_json(200, _folder_payload(folder.resolve(), frames))

    def _open_demo(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        frames = list_frames(folder)
        with _lock:
            _state["folder"] = folder
            _state["frames"] = frames
        payload = _folder_payload(folder, frames)
        payload.update(demo)
        self._send_json(200, payload)

    def _preview(self, query: dict[str, list[str]]) -> None:
        try:
            index = int(query.get("index", ["0"])[0])
        except ValueError as error:
            self._send_json(400, {"error": "Ongeldig framenummer."})
            return
        with _lock:
            frames = list(_state["frames"])
        if index < 0 or index >= len(frames):
            self._send_json(404, {"error": "Frame bestaat niet."})
            return
        try:
            image, width, height = preview_image(frames[index])
        except (OSError, ValueError) as error:
            self._send_json(400, {"error": str(error)})
            return
        buffer = io.BytesIO()
        image.convert("RGB").save(buffer, format="JPEG", quality=85)
        payload = buffer.getvalue()
        header = {
            "X-Width": str(width),
            "X-Height": str(height),
            "X-Preview-Width": str(image.width),
            "X-Preview-Height": str(image.height),
            "Cache-Control": "no-store",
        }
        self._send_bytes(200, payload, "image/jpeg", header)

    def _frames(self, query: dict[str, list[str]]) -> None:
        raw = query.get("path", [""])[0].strip()
        if not raw:
            self._send_json(400, {"error": "Kies eerst een map."})
            return
        folder = Path(raw).expanduser()
        try:
            frames = list_frames(folder) if folder.is_dir() else []
        except ScanError as error:
            self._send_json(400, {"error": str(error)})
            return
        if not folder.is_dir():
            self._send_json(200, {"path": str(folder), "frames": []})
            return
        self._send_json(
            200,
            {"path": str(folder.resolve()), "frames": [path.name for path in frames]},
        )

    def _thumb(self, query: dict[str, list[str]]) -> None:
        try:
            path = _frame_in_folder(query.get("path", [""])[0], query.get("name", [""])[0])
            size = int(query.get("size", ["128"])[0])
        except (ScanError, ValueError) as error:
            self._send_json(400, {"error": str(error)})
            return
        try:
            stamp = path.stat().st_mtime_ns
        except OSError as error:
            self._send_json(400, {"error": str(error)})
            return
        key = (str(path), stamp, size)
        with _lock:
            cached = _thumbnails.get(key)
            if cached is not None:
                _thumbnails.move_to_end(key)
        if cached is None:
            try:
                image = frame_thumbnail(path, size)
            except (OSError, ValueError) as error:
                self._send_json(400, {"error": str(error)})
                return
            buffer = io.BytesIO()
            image.save(buffer, format="JPEG", quality=80)
            cached = buffer.getvalue()
            with _lock:
                _thumbnails[key] = cached
                _thumbnails.move_to_end(key)
                while len(_thumbnails) > _THUMBNAIL_CACHE:
                    _thumbnails.popitem(last=False)
        self._send_bytes(200, cached, "image/jpeg", {"Cache-Control": "private, max-age=3600"})

    def _logs(self, query: dict[str, list[str]]) -> None:
        folders = []
        for key in ("source", "destination"):
            raw = query.get(key, [""])[0].strip()
            if not raw:
                folders.append({"role": key, "path": "", "files": []})
                continue
            folder = Path(raw).expanduser()
            files = _text_files(folder) if folder.is_dir() else []
            folders.append({
                "role": key,
                "path": str(folder.resolve()) if folder.is_dir() else str(folder),
                "files": files,
            })
        self._send_json(200, {"folders": folders})

    def _text(self, query: dict[str, list[str]]) -> None:
        try:
            path = _text_in_folder(query.get("path", [""])[0], query.get("name", [""])[0])
        except ScanError as error:
            self._send_json(400, {"error": str(error)})
            return
        try:
            data = path.read_bytes()
        except OSError as error:
            self._send_json(400, {"error": str(error)})
            return
        truncated = len(data) > _TEXT_LIMIT
        text = data[:_TEXT_LIMIT].decode("utf-8", errors="replace")
        self._send_json(
            200,
            {"name": path.name, "text": text, "truncated": truncated, "size": len(data)},
        )

    def _transfer(self, body: dict[str, object]) -> None:
        with _lock:
            if _job["running"]:
                self._send_json(409, {"error": "Er loopt al een controle."})
                return
        origin = Path(str(body.get("from", "")).strip())
        target = Path(str(body.get("to", "")).strip())
        names = body.get("names")
        if not isinstance(names, list):
            raise ScanError("Kies eerst een of meer frames.")
        summary = transfer_frames(origin, target, names)
        folders = []
        for raw in (origin, target):
            folder = raw.expanduser().resolve()
            if folder.is_dir():
                folders.append((folder, list_frames(folder)))
        with _lock:
            open_folder = _state.get("folder")
            for folder, frames in folders:
                if open_folder == folder:
                    _state["frames"] = frames
        self._send_json(
            200,
            {
                "moved": [{"from": old, "to": new} for old, new in summary.moved],
                "missing": summary.missing,
                "count": len(summary.moved),
            },
        )

    def _restore(self, body: dict[str, object]) -> None:
        with _lock:
            if _job["running"]:
                self._send_json(409, {"error": "Er loopt al een controle."})
                return
        source = Path(str(body.get("source", "")).strip())
        destination = Path(str(body.get("destination", "")).strip())
        if not str(source):
            raise ScanError("Kies eerst de bronmap.")
        if not str(destination):
            raise ScanError("Kies eerst de bestemmingsmap.")
        summary = restore_moved(source, destination)
        folder = source.expanduser().resolve()
        frames = list_frames(folder) if folder.is_dir() else []
        with _lock:
            if _state.get("folder") == folder:
                _state["frames"] = frames
        self._send_json(
            200,
            {
                "restored": summary.restored,
                "blocked": summary.blocked,
                "reportRemoved": summary.report_removed,
                "names": summary.names,
                "frames": _folder_payload(folder, frames)["frames"] if frames else [],
                "count": len(frames),
            },
        )

    def _rename(self, body: dict[str, object]) -> None:
        with _lock:
            if _job["running"]:
                self._send_json(409, {"error": "Er loopt al een controle."})
                return
            reference = ""
        source = Path(str(body.get("source", "")).strip())
        if not str(source):
            raise ScanError("Kies eerst de bronmap.")
        summary = rename_frames(source, str(body.get("prefix", "Frame")))
        folder = source.expanduser().resolve()
        frames = list_frames(folder)
        mapping = {old: new for old, new in summary.names}
        requested = body.get("referenceName")
        if isinstance(requested, str):
            reference = mapping.get(requested, requested)
        with _lock:
            if _state.get("folder") == folder:
                _state["frames"] = frames
        self._send_json(
            200,
            {
                "renamed": summary.renamed,
                "prefix": summary.prefix,
                "names": [{"from": old, "to": new} for old, new in summary.names],
                "referenceName": reference,
                "count": len(frames),
            },
        )

    def _start_scan(self, body: dict[str, object]) -> None:
        with _lock:
            if _job["running"]:
                self._send_json(409, {"error": "Er loopt al een controle."})
                return
            folder = _state["folder"]
        if not isinstance(folder, Path):
            raise ScanError("Open eerst een map met filmframes.")
        reference = str(body.get("referenceName", "")).strip()
        if not reference:
            raise ScanError("Kies een referentieframe.")
        try:
            line_y = int(body.get("lineY", 0))
            raw_top = body.get("topLineY", None)
            top_line_y = None if raw_top is None or raw_top == "" else int(raw_top)
            tolerance = int(body.get("tolerance", 8))
            search_radius = int(body.get("searchRadius", 200))
            raw_sensitivity = body.get("sensitivity", 50)
            if isinstance(raw_sensitivity, bool) or not isinstance(raw_sensitivity, (int, float)):
                raise ScanError("Gevoeligheid moet een getal van 0 tot 100 zijn.")
            sensitivity = int(raw_sensitivity)
        except (TypeError, ValueError) as error:
            raise ScanError("Lijn, tolerantie en zoekbereik moeten hele getallen zijn.") from error
        move = bool(body.get("move", True))
        background = normalize_perforation_mode(str(body.get("perforationMode") or "donker"))
        region = clean_region(body.get("perforationRegion"), strict=False)
        destination = Path(str(body.get("destination", "")).strip() or (folder / "fout-gepositioneerd"))
        cancel_event = threading.Event()

        def progress(processed: int, total: int, summary: object) -> None:
            with _lock:
                _job["processed"] = processed
                _job["total"] = total
                _job["live"] = {
                    "startFrames": summary.start_frames,
                    "moved": summary.moved,
                    "outside": summary.outside,
                    "kept": summary.kept,
                    "unreadable": summary.unreadable,
                    "moveFailed": summary.move_failed,
                    "cancelled": summary.cancelled,
                }

        def worker() -> None:
            try:
                summary = run_scan(
                    folder,
                    destination,
                    reference,
                    line_y,
                    tolerance,
                    search_radius,
                    sensitivity,
                    move=move,
                    top_line_y=top_line_y,
                    progress=progress,
                    cancel=cancel_event.is_set,
                    perforation_mode=background,
                    perforation_region=region,
                )
                error = None
            except ScanError as failure:
                summary = None
                error = str(failure)
            except Exception as failure:
                summary = None
                error = f"Onverwachte fout: {failure}"
            with _lock:
                _job["running"] = False
                _job["summary"] = summary
                _job["error"] = error
                if summary is not None:
                    try:
                        _state["frames"] = list_frames(folder)
                    except ScanError:
                        _state["frames"] = []

        with _lock:
            _job["running"] = True
            _job["cancel"] = cancel_event
            _job["processed"] = 0
            _job["total"] = 0
            _job["error"] = None
            _job["summary"] = None
            _job["live"] = None
            thread = threading.Thread(target=worker, daemon=True)
            _job["thread"] = thread
        thread.start()
        self._send_json(202, _job_payload(include_details=False))

    def _start_batch(self, body: dict[str, object]) -> None:
        with _lock:
            if _job["running"]:
                self._send_json(409, {"error": "Er loopt al een controle."})
                return
            folder = _state["folder"]
        if not isinstance(folder, Path):
            raise ScanError("Open eerst een map met filmframes.")
        ranges = body.get("ranges")
        if not isinstance(ranges, list) or not ranges:
            raise ScanError("Selecteer minstens één range.")
        move = bool(body.get("move", True))
        background = normalize_perforation_mode(str(body.get("perforationMode") or "donker"))
        region = clean_region(body.get("perforationRegion"), strict=False)
        destination = Path(str(body.get("destination", "")).strip() or (folder / "fout-gepositioneerd"))
        cancel_event = threading.Event()

        def progress(processed: int, total: int, summary: object) -> None:
            with _lock:
                _job["processed"] = processed
                _job["total"] = total
                _job["live"] = {
                    "startFrames": summary.start_frames,
                    "moved": summary.moved,
                    "outside": summary.outside,
                    "kept": summary.kept,
                    "unreadable": summary.unreadable,
                    "moveFailed": summary.move_failed,
                    "cancelled": summary.cancelled,
                }

        def worker() -> None:
            try:
                summary = run_batch(
                    folder,
                    destination,
                    ranges,
                    move=move,
                    progress=progress,
                    cancel=cancel_event.is_set,
                    perforation_mode=background,
                    perforation_region=region,
                )
                error = None
            except ScanError as failure:
                summary = None
                error = str(failure)
            except Exception as failure:
                summary = None
                error = f"Onverwachte fout: {failure}"
            with _lock:
                _job["running"] = False
                _job["summary"] = summary
                _job["error"] = error
                if summary is not None:
                    try:
                        _state["frames"] = list_frames(folder)
                    except ScanError:
                        _state["frames"] = []

        with _lock:
            _job["running"] = True
            _job["cancel"] = cancel_event
            _job["processed"] = 0
            _job["total"] = 0
            _job["error"] = None
            _job["summary"] = None
            _job["live"] = None
            thread = threading.Thread(target=worker, daemon=True)
            _job["thread"] = thread
        thread.start()
        self._send_json(202, _job_payload(include_details=False))

    def _cancel(self) -> None:
        with _lock:
            cancel = _job.get("cancel")
            running = bool(_job["running"])
        if isinstance(cancel, threading.Event):
            cancel.set()
        self._send_json(200, {"cancelling": running})

    def _read_json(self) -> dict[str, object]:
        length = int(self.headers.get("Content-Length", "0") or 0)
        if length > 1_000_000:
            raise ValueError("Verzoek is te groot.")
        if length <= 0:
            return {}
        raw = self.rfile.read(length)
        try:
            data = json.loads(raw.decode("utf-8"))
        except json.JSONDecodeError as error:
            raise ValueError("Ongeldige JSON.") from error
        if not isinstance(data, dict):
            raise ValueError("JSON-object verwacht.")
        return data

    def _send_json(self, status: int, payload: dict[str, object]) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self._send_bytes(status, body, "application/json; charset=utf-8", {"Cache-Control": "no-store"})

    def _send_file(self, path: Path, content_type: str) -> None:
        try:
            data = path.read_bytes()
        except OSError:
            self._send_json(404, {"error": "Niet gevonden."})
            return
        self._send_bytes(200, data, content_type, {"Cache-Control": "no-store"})

    def _send_bytes(
        self,
        status: int,
        payload: bytes,
        content_type: str,
        extra: dict[str, str] | None = None,
    ) -> None:
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(payload)))
        if extra:
            for key, value in extra.items():
                self.send_header(key, value)
        try:
            self.end_headers()
            self.wfile.write(payload)
        except ConnectionError:
            self.close_connection = True


_TEXT_EXTENSIONS = {".txt", ".log"}
_TEXT_LIMIT = 1_500_000


def _safe_file_name(name: str) -> None:
    if (
        not isinstance(name, str)
        or not name
        or name in {".", ".."}
        or "/" in name
        or "\\" in name
    ):
        raise ScanError("Een bestandsnaam is ongeldig.")


def _text_files(folder: Path) -> list[dict[str, object]]:
    found: list[dict[str, object]] = []
    try:
        entries = list(folder.iterdir())
    except OSError:
        return found
    for entry in entries:
        if entry.name.startswith(".") or not entry.is_file():
            continue
        if entry.suffix.lower() not in _TEXT_EXTENSIONS:
            continue
        try:
            stat = entry.stat()
        except OSError:
            continue
        found.append({"name": entry.name, "size": stat.st_size})
    found.sort(key=lambda item: (item["name"] != REPORT_NAME, str(item["name"]).casefold()))
    return found


def _text_in_folder(folder_value: str, name: str) -> Path:
    raw = str(folder_value).strip()
    if not raw:
        raise ScanError("Kies eerst een map.")
    _safe_file_name(name)
    folder = Path(raw).expanduser().resolve()
    if not folder.is_dir():
        raise ScanError(f"Geen map: {folder}")
    path = (folder / name).resolve()
    if path.parent != folder or path.suffix.lower() not in _TEXT_EXTENSIONS:
        raise ScanError("Dat logbestand staat niet in deze map.")
    if not path.is_file():
        raise ScanError(f"Bestand bestaat niet: {name}")
    return path


def _frame_in_folder(folder_value: str, name: str) -> Path:
    raw = str(folder_value).strip()
    if not raw:
        raise ScanError("Kies eerst een map.")
    try:
        _safe_file_name(name)
    except ScanError:
        raise ScanError("Een framenaam is ongeldig.") from None
    folder = Path(raw).expanduser().resolve()
    if not folder.is_dir():
        raise ScanError(f"Geen map: {folder}")
    path = (folder / name).resolve()
    if path.parent != folder or path.suffix.lower() not in FRAME_EXTENSIONS:
        raise ScanError("Dat frame staat niet in deze map.")
    if not path.is_file():
        raise ScanError(f"Frame bestaat niet: {name}")
    return path


def _folder_payload(folder: Path, frames: list[Path]) -> dict[str, object]:
    return {
        "folder": str(folder),
        "startFrames": len(frames),
        "frames": [{"index": index, "name": path.name} for index, path in enumerate(frames)],
    }


def _job_payload(include_details: bool) -> dict[str, object]:
    with _lock:
        running = bool(_job["running"])
        processed = int(_job["processed"])
        total = int(_job["total"])
        error = _job["error"]
        summary = _job["summary"]
        live = _job["live"]
        frames = list(_state["frames"]) if not running else []
    payload: dict[str, object] = {
        "running": running,
        "processed": processed,
        "total": total,
        "error": error,
    }
    if summary is None:
        payload.update(
            {
                "done": False,
                "startFrames": None,
                "moved": None,
                "outside": None,
                "kept": None,
                "unreadable": None,
                "moveFailed": None,
                "cancelled": False,
            }
        )
        if isinstance(live, dict):
            payload.update(live)
        return payload
    payload.update(
        {
            "done": not running,
            "startFrames": summary.start_frames,
            "moved": summary.moved,
            "outside": summary.outside,
            "kept": summary.kept,
            "unreadable": summary.unreadable,
            "moveFailed": summary.move_failed,
            "cancelled": summary.cancelled,
            "destination": summary.destination,
            "report": summary.report,
        }
    )
    if include_details and not running:
        payload["movedFiles"] = [
            {
                "name": item.name,
                "shift": item.shift,
                "detail": item.detail,
                "action": item.action,
            }
            for item in summary.decisions
            if item.action in ("move", "move_failed")
        ]
        payload["decisions"] = [
            {
                "name": item.name,
                "action": item.action,
                "shift": item.shift,
                "correlation": item.correlation,
                "detail": item.detail,
            }
            for item in summary.decisions
        ]
        payload["frames"] = [
            {"index": index, "name": path.name} for index, path in enumerate(frames)
        ]
    return payload


def _content_type(path: Path) -> str:
    return {
        ".html": "text/html; charset=utf-8",
        ".css": "text/css; charset=utf-8",
        ".js": "text/javascript; charset=utf-8",
        ".svg": "image/svg+xml",
    }.get(path.suffix.lower(), "application/octet-stream")
