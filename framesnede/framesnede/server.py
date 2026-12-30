"""Lokale bediening. De server luistert alleen op deze computer."""

from __future__ import annotations

import json
import os
import threading
import traceback
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

from . import __version__
from . import project as project_store
from .batch import collect_skipped, process_folder, report_skipped, restore_skipped, scan_folder
from .crop import (
    ANCHOR_TEXT,
    SIDE_NL,
    CropBox,
    CropOffsets,
    attach_picture_to_soundtrack,
    _aligned_opposite,
    clamp_box,
    nominal_picture_box,
    opposite_holes,
    second_hole,
    separate_picture_from_soundtrack,
    suggest_soundtrack_box,
)
from .detect import (
    DEFAULT_BAND,
    DEFAULT_SENSITIVITY,
    SIDES,
    find_perforations,
    manual_perforation,
    pad_values,
)
from .duplicates import find_duplicate_frames, move_duplicates
from .whiteband import find_white_bands, move_white_bands
from .images import IMAGE_EXTENSIONS, entry_kind, list_frames, load_frame, natural_key, save_frame, to_rgb8
from .imprint import clean_imprints
from .watermark import clean_watermark
from .pair import choose_reference, clean_pair, hole_from_rect, partner_for_placed, pitch_partner, side_of_hole
from .filters import clean_filters
from .repair import clean_repair
from .framefix import (
    apply_fix,
    damaged_names,
    find_frame,
    fixed_names,
    restore_damaged,
    restore_fixed,
    restored_for_crop,
    sequence_names,
)
from .sequence import insert_frame, name_between, remove_frame, renumber_frames
from .tween import frames_between
from .picker import pick_folder, windows_drives
from .synthetic import write_demo

STATIC = Path(__file__).resolve().parent / "static"
_MAX_BODY = 1_000_000


def _idle_job() -> dict:
    return {
        "running": False,
        "done": False,
        "current": 0,
        "total": 0,
        "name": "",
        "succeeded": 0,
        "failed": 0,
        "cancelled": False,
        "stopping": False,
        "pausing": False,
        "paused": False,
        "project_name": None,
        "remaining": None,
        "completed": [],
        "error": None,
        "report_path": None,
        "output_dir": None,
        "geluid_dir": None,
        "failures": [],
        "skipped": [],
        "retry": False,
        "kind": None,
        "sensitivity": None,
        "band_fraction": None,
        "duplicates": [],
        "white_bands": [],
        "frames": None,
        "fixed": None,
        "damaged": None,
        "order": None,
    }


class State:
    def __init__(self) -> None:
        self.lock = threading.Lock()
        self.token = 0
        self.input_dir: Path | None = None
        self.frames: list[Path] = []
        self.cache: dict = {}
        self.job = _idle_job()
        self.cancel = threading.Event()
        self.pause_request: dict | None = None
        self.request: dict | None = None
        self.held: dict | None = None


STATE = State()


def reset_state() -> None:
    global STATE
    STATE = State()


def serve(port: int = 8765) -> ThreadingHTTPServer:
    ThreadingHTTPServer.allow_reuse_address = True
    last_error: OSError | None = None
    for candidate in range(port, port + 20):
        try:
            server = ThreadingHTTPServer(("127.0.0.1", candidate), Handler)
            break
        except OSError as error:
            last_error = error
    else:
        raise last_error or OSError("Geen vrije poort")
    server.daemon_threads = True
    return server


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt: str, *args) -> None:
        return

    def do_GET(self) -> None:
        try:
            parsed = urlparse(self.path)
            path = parsed.path
            query = parse_qs(parsed.query)
            if path in ("/", "/index.html"):
                html = (STATIC / "index.html").read_text(encoding="utf-8")
                html = html.replace("__FRAMESNEDE_VERSION__", __version__)
                self._send_bytes(200, html.encode("utf-8"), "text/html; charset=utf-8")
            elif path == "/static/style.css":
                self._send_file(STATIC / "style.css", "text/css; charset=utf-8")
            elif path == "/static/app.js":
                self._send_file(STATIC / "app.js", "text/javascript; charset=utf-8")
            elif path == "/favicon.ico":
                self.send_response(204)
                self.end_headers()
            elif path == "/api/browse":
                raw = query.get("path", [str(Path.home())])[0]
                include_files = query.get("files", ["0"])[0] == "1"
                self._send_json(200, _browse(raw, include_files=include_files))
            elif path == "/api/count":
                raw = query.get("path", [""])[0]
                self._send_json(200, _count(raw))
            elif path == "/api/frame":
                index = int(query.get("index", ["0"])[0])
                side = query.get("side", ["auto"])[0]
                band = float(query.get("band", [str(DEFAULT_BAND)])[0])
                sensitivity = float(query.get("sensitivity", [str(DEFAULT_SENSITIVITY)])[0])
                edge = _edge_name(query.get("edge", ["dark"])[0])
                second = query.get("second", [""])[0]
                manual = query.get("manual", ["0"])[0] == "1"
                film_format = query.get("format", ["16mm"])[0]
                auto_crop = query.get("auto", ["0"])[0] == "1"
                self._send_json(
                    200,
                    _frame(
                        index,
                        side,
                        band,
                        sensitivity,
                        edge,
                        _pair_from_query(query),
                        second,
                        _hole_from_query(query),
                        manual,
                        film_format,
                        auto_crop,
                    ),
                )
            elif path == "/api/fixed-preview":
                name = query.get("name", [""])[0]
                self._send_bytes(200, _fixed_preview(name), "image/jpeg")
            elif path.startswith("/api/preview/"):
                index = int(path.removeprefix("/api/preview/").removesuffix(".jpg"))
                side = query.get("side", ["auto"])[0]
                band = float(query.get("band", [str(DEFAULT_BAND)])[0])
                sensitivity = float(query.get("sensitivity", [str(DEFAULT_SENSITIVITY)])[0])
                edge = _edge_name(query.get("edge", ["dark"])[0])
                self._send_bytes(200, _preview(index, side, band, sensitivity, edge), "image/jpeg")
            elif path == "/api/job":
                self._send_json(200, _job_payload())
            elif path == "/api/projects":
                self._send_json(200, {"projects": project_store.list_projects(), "folder": str(project_store.projects_dir())})
            elif path == "/api/project":
                name = query.get("name", [""])[0]
                self._send_json(200, _project_view(project_store.load_project(name)))
            else:
                self._send_json(404, {"error": "Niet gevonden."})
        except Exception as error:
            self._send_error(error)

    def do_POST(self) -> None:
        try:
            parsed = urlparse(self.path)
            payload = self._read_json()
            if parsed.path == "/api/open":
                self._send_json(200, _open_folder(payload.get("path", "")))
            elif parsed.path == "/api/close":
                self._send_json(200, _close_folder())
            elif parsed.path == "/api/pick-folder":
                self._send_json(200, _pick_folder(payload))
            elif parsed.path == "/api/demo":
                folder = Path.home() / ".cache" / "framesnede" / "voorbeeld"
                write_demo(folder)
                self._send_json(200, _open_folder(str(folder)))
            elif parsed.path == "/api/collect-skipped":
                self._send_json(200, _collect_skipped(payload))
            elif parsed.path == "/api/process":
                self._send_json(200, _start_job(payload))
            elif parsed.path == "/api/scan":
                self._send_json(200, _start_scan(payload))
            elif parsed.path == "/api/duplicates":
                self._send_json(200, _start_duplicates(payload))
            elif parsed.path == "/api/duplicates/extract":
                self._send_json(200, _extract_duplicates(payload))
            elif parsed.path == "/api/white-band":
                self._send_json(200, _start_white_bands(payload))
            elif parsed.path == "/api/white-band/extract":
                self._send_json(200, _extract_white_bands(payload))
            elif parsed.path == "/api/frame/remove":
                self._send_json(200, _remove_frame(payload))
            elif parsed.path == "/api/frame/fix":
                self._send_json(200, _fix_frame(payload))
            elif parsed.path == "/api/frame/restore-fixed":
                self._send_json(200, _restore_fixed())
            elif parsed.path == "/api/frame/restore-damaged":
                self._send_json(200, _restore_damaged())
            elif parsed.path == "/api/frame/insert":
                self._send_json(200, _insert_frame(payload))
            elif parsed.path == "/api/frame/tween":
                self._send_json(200, _tween_frames(payload))
            elif parsed.path == "/api/frame/renumber":
                self._send_json(200, _renumber_frames(payload))
            elif parsed.path == "/api/cancel":
                STATE.cancel.set()
                with STATE.lock:
                    if STATE.job["running"]:
                        STATE.job["stopping"] = True
                        STATE.job["pausing"] = False
                    STATE.pause_request = None
                self._send_json(200, {"ok": True})
            elif parsed.path == "/api/pause":
                self._send_json(200, _pause_job(payload))
            elif parsed.path == "/api/resume":
                self._send_json(200, _resume_job())
            elif parsed.path == "/api/project":
                self._send_json(200, _save_project(payload))
            elif parsed.path == "/api/project/folder":
                folder = project_store.set_projects_dir(str(payload.get("folder") or ""))
                self._send_json(200, {"ok": True, "folder": str(folder), "projects": project_store.list_projects()})
            elif parsed.path == "/api/project/new":
                created = project_store.create_project(str(payload.get("name") or ""))
                self._send_json(200, {"ok": True, "name": created["name"], "folder": str(project_store.projects_dir()), "projects": project_store.list_projects()})
            elif parsed.path == "/api/project/delete":
                project_store.delete_project(str(payload.get("name") or ""))
                self._send_json(200, {"ok": True, "folder": str(project_store.projects_dir()), "projects": project_store.list_projects()})
            elif parsed.path == "/api/project/rename":
                renamed = project_store.rename_project(
                    str(payload.get("name") or ""),
                    str(payload.get("new_name") or ""),
                )
                self._send_json(200, {"ok": True, "name": renamed, "folder": str(project_store.projects_dir()), "projects": project_store.list_projects()})
            elif parsed.path == "/api/project/order":
                names = payload.get("names") if isinstance(payload.get("names"), list) else []
                project_store.save_project_order(str(payload.get("mode") or ""), names)
                self._send_json(200, {"ok": True, "folder": str(project_store.projects_dir()), "projects": project_store.list_projects()})
            else:
                self._send_json(404, {"error": "Niet gevonden."})
        except Exception as error:
            self._send_error(error)

    def _read_json(self) -> dict:
        length = int(self.headers.get("Content-Length", "0"))
        if length > _MAX_BODY:
            raise ValueError("Het verzoek is te groot.")
        raw = self.rfile.read(length) if length else b"{}"
        data = json.loads(raw.decode("utf-8"))
        if not isinstance(data, dict):
            raise ValueError("Ongeldig verzoek.")
        return data

    def _send_error(self, error: Exception) -> None:
        if isinstance(error, (ValueError, FileNotFoundError, NotADirectoryError)):
            self._send_json(400, {"error": str(error)})
            return
        traceback.print_exc()
        self._send_json(500, {"error": "Er ging iets mis bij het verwerken."})

    def _send_json(self, status: int, payload: dict) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self._send_bytes(status, body, "application/json; charset=utf-8")

    def _send_file(self, path: Path, content_type: str) -> None:
        if not path.is_file():
            self._send_json(404, {"error": "Bestand ontbreekt."})
            return
        self._send_bytes(200, path.read_bytes(), content_type)

    def _send_bytes(self, status: int, body: bytes, content_type: str) -> None:
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


def _browse(raw: str, include_files: bool = False) -> dict:
    if not str(raw).strip():
        raw = str(Path.home())
    path = Path(raw).expanduser()
    if not path.exists():
        raise FileNotFoundError("Die map bestaat niet.")
    path = path.resolve()
    if not path.is_dir():
        raise NotADirectoryError("Dat is geen map.")
    directories: list[str] = []
    files: list[str] = []
    images = 0
    truncated = False
    files_truncated = False
    try:
        entries = sorted(path.iterdir(), key=lambda item: item.name.lower())
    except OSError as error:
        drives = windows_drives()
        if not drives:
            raise ValueError("Geen toegang tot die map.") from error
        parent = None if path.parent == path else str(path.parent)
        return {
            "path": str(path),
            "parent": parent,
            "directories": [],
            "images": 0,
            "truncated": False,
            "drives": drives,
            "notice": "Geen toegang tot die map. Kies een schijf.",
        }
    for entry in entries:
        kind = entry_kind(entry)
        if kind == "dir":
            if len(directories) < 400:
                directories.append(entry.name)
            else:
                truncated = True
        elif kind == "image":
            images += 1
            if include_files:
                if len(files) < 400:
                    files.append(entry.name)
                else:
                    files_truncated = True
    parent = None if path.parent == path else str(path.parent)
    payload = {
        "path": str(path),
        "parent": parent,
        "directories": directories,
        "images": images,
        "truncated": truncated,
        "drives": windows_drives(),
    }
    if include_files:
        files.sort(key=natural_key)
        payload["files"] = files
        payload["files_truncated"] = files_truncated
    return payload


def _count(raw: str) -> dict:
    text = str(raw).strip()
    if not text:
        return {"exists": False, "images": 0}
    path = Path(text).expanduser()
    if not path.exists() or not path.is_dir():
        return {"exists": False, "images": 0}
    return {"exists": True, "images": _count_images(path)}


def _count_images(path: Path) -> int:
    """Tel beelden zonder voor elk bestand een extra schijfaanroep.

    Een volledige telling tijdens het uitsnijden liep op Windows vast zodra
    de map groot werd: de pagina bleef op het laatste getal staan terwijl
    de verwerking doorging.
    """

    total = 0
    try:
        with os.scandir(path) as entries:
            for entry in entries:
                name = entry.name
                if not name or name.startswith("."):
                    continue
                dot = name.rfind(".")
                if dot <= 0 or name[dot:].lower() not in IMAGE_EXTENSIONS:
                    continue
                try:
                    if entry.is_file(follow_symlinks=False):
                        total += 1
                except OSError:
                    continue
    except OSError:
        return 0
    return total


def _job_payload() -> dict:
    """Kleine momentopname. De lange foutenlijst gaat pas mee als het werk klaar is."""

    with STATE.lock:
        job = STATE.job
        failures = list(job["failures"])
        job_completed = list(job.get("completed") or [])
        job_skipped = list(job.get("skipped") or [])
        running = bool(job["running"])
        payload = {
            "running": running,
            "done": job["done"],
            "current": job["current"],
            "total": job["total"],
            "name": job["name"],
            "succeeded": job["succeeded"],
            "failed": job["failed"],
            "cancelled": job["cancelled"],
            "stopping": job["stopping"],
            "pausing": job.get("pausing", False),
            "paused": job.get("paused", False),
            "project_name": job.get("project_name"),
            "remaining": job.get("remaining"),
            "error": job["error"],
            "report_path": job["report_path"],
            "output_dir": job["output_dir"],
            "geluid_dir": job["geluid_dir"],
            "retry": bool(job.get("retry")),
            "rescan": bool(job.get("rescan")),
            "kind": job["kind"],
            "sensitivity": job["sensitivity"],
            "band_fraction": job["band_fraction"],
        }
        duplicates = list(job.get("duplicates") or [])
        white_bands = list(job.get("white_bands") or [])
        checked = list(job.get("checked") or [])
    payload["failures"] = failures[-20:] if running else failures
    payload["completed"] = [] if running else list(job_completed)
    payload["skipped"] = [] if running else list(job_skipped)
    payload["duplicates"] = [] if running else duplicates
    payload["white_bands"] = [] if running else white_bands
    payload["checked"] = [] if running else checked
    if not running:
        for key in ("frames", "fixed", "damaged", "order"):
            if job.get(key) is not None:
                payload[key] = list(job[key])
    return payload


def _pick_folder(payload: dict) -> dict:
    if os.name != "nt":
        return {"available": False}
    purpose = str(payload.get("purpose") or "input")
    title = "Doelmap kiezen" if purpose == "output" else "Bronmap kiezen"
    initial = str(payload.get("initial") or "").strip()
    try:
        chosen = pick_folder(title, initial or None)
    except Exception:
        traceback.print_exc()
        return {"available": False}
    if not chosen:
        return {"available": True, "cancelled": True}
    path = Path(chosen)
    if not path.is_dir():
        raise NotADirectoryError("Dat is geen map.")
    return {
        "available": True,
        "cancelled": False,
        "path": str(path.resolve()),
        "images": _count_images(path),
    }


def _open_folder(raw: str) -> dict:
    if not str(raw).strip():
        raise ValueError("Kies een map.")
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Wacht tot de lopende verwerking klaar is.")
    path = Path(raw).expanduser()
    if not path.exists() or not path.is_dir():
        raise FileNotFoundError("Die map bestaat niet.")
    path = path.resolve()
    frames = list_frames(path)
    if not frames and not fixed_names(path) and not damaged_names(path):
        raise ValueError("Die map bevat geen JPG, PNG, TIFF, BMP of WebP.")
    with STATE.lock:
        STATE.token += 1
        STATE.input_dir = path
        STATE.frames = frames
        STATE.cache.clear()
        token = STATE.token
    return {
        "path": str(path),
        "token": token,
        "count": len(frames),
        "frames": [frame.name for frame in frames],
        "fixed": fixed_names(path),
        "damaged": damaged_names(path),
        "order": sequence_names(path),
    }


def _close_folder() -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Wacht tot de lopende verwerking klaar is.")
        STATE.token += 1
        STATE.input_dir = None
        STATE.frames = []
        STATE.cache.clear()
    return {"ok": True}


def _edge_name(value) -> str:
    text = str(value or "dark").strip().lower()
    if text in ("", "dark"):
        return "dark"
    if text == "clear":
        return "clear"
    if text == "auto":
        return "auto"
    raise ValueError("Onbekende rand.")


def _pair_from_query(query) -> dict | None:
    flag = query.get("pair", ["0"])[0]
    if flag not in ("1", "true", "yes"):
        return None
    return clean_pair(
        {
            "enabled": True,
            "dx": query.get("pdx", ["0"])[0],
            "dy": query.get("pdy", ["0"])[0],
            "primary_x": query.get("px", ["0"])[0],
            "primary_y": query.get("py", ["0"])[0],
            "primary_w": query.get("pw", ["0"])[0],
            "primary_h": query.get("ph", ["0"])[0],
            "side": query.get("pside", ["left"])[0],
            "sensitivity": query.get("psens", ["40"])[0],
        }
    )


def _hole_from_query(query) -> tuple[int, int, int, int] | None:
    try:
        x = int(float(query.get("hx", [""])[0]))
        y = int(float(query.get("hy", [""])[0]))
        w = int(float(query.get("hw", [""])[0]))
        h = int(float(query.get("hh", [""])[0]))
    except (TypeError, ValueError):
        return None
    if w < 8 or h < 8:
        return None
    return x, y, w, h


def _frame(
    index: int,
    side: str,
    band: float,
    sensitivity: float,
    edge: str = "dark",
    pair: dict | None = None,
    second: str = "",
    placed: tuple[int, int, int, int] | None = None,
    manual: bool = False,
    film_format: str = "16mm",
    auto_crop: bool = False,
) -> dict:
    record = _record(
        index, side, band, sensitivity, edge, pair, second, placed, manual, film_format, auto_crop
    )
    return {key: value for key, value in record.items() if key != "preview_bytes"}


def _preview(index: int, side: str, band: float, sensitivity: float, edge: str = "dark") -> bytes:
    return _record(index, side, band, sensitivity, edge)["preview_bytes"]


def _record(
    index: int,
    side: str,
    band: float,
    sensitivity: float,
    edge: str = "dark",
    pair: dict | None = None,
    second: str = "",
    placed: tuple[int, int, int, int] | None = None,
    manual: bool = False,
    film_format: str = "16mm",
    auto_crop: bool = False,
) -> dict:
    if side not in ("auto",) + SIDES:
        raise ValueError("Onbekende kant.")
    edge = _edge_name(edge)
    band = float(min(0.5, max(0.08, band)))
    sensitivity = float(min(100.0, max(0.0, sensitivity)))
    from .film_format import clean_format

    film_format = clean_format(film_format)
    path, token = _frame_path(index)
    pair_key = None
    if pair:
        pair_key = (
            pair["dx"],
            pair["dy"],
            round(pair["primary_x"], 5),
            round(pair["primary_y"], 5),
            pair["primary_w"],
            pair["primary_h"],
            pair["side"],
            round(pair["sensitivity"]),
        )
    if second not in SIDES:
        second = ""
    key = (
        token,
        index,
        side,
        edge,
        round(band, 3),
        round(sensitivity),
        path.stat().st_mtime_ns,
        pair_key,
        second,
        placed,
        bool(manual),
        film_format,
        bool(auto_crop),
    )
    with STATE.lock:
        cached = STATE.cache.get(key)
    if cached is None:
        cached = _inspect(
            path, side, band, sensitivity, edge, token, index, pair, second, placed, manual, film_format, auto_crop
        )
        with STATE.lock:
            if len(STATE.cache) > 32:
                STATE.cache.clear()
            STATE.cache[key] = cached
    return cached


def _inspect(
    path: Path,
    side: str,
    band: float,
    sensitivity: float,
    edge: str,
    token: int,
    index: int,
    pair: dict | None = None,
    second_side: str = "",
    placed: tuple[int, int, int, int] | None = None,
    manual: bool = False,
    film_format: str = "16mm",
    auto_crop: bool = False,
) -> dict:
    from .film_format import set_film_format

    set_film_format(film_format)
    image = load_frame(path)
    width, height = image.size
    preview_bytes, preview_width, preview_height = _jpeg_preview(image)
    rgb = to_rgb8(image)
    choice = None
    if auto_crop:
        from .autocrop import choose_frame

        choice = choose_frame(
            rgb, side=side, band=band, sensitivity=sensitivity, edge=edge
        )
        if choice is not None:
            edge = choice.edge
            sensitivity = choice.sensitivity
            side = choice.side
            placed = None
            manual = False
    asked = edge
    if edge == "auto":
        from .detect import resolve_edge

        edge = resolve_edge(rgb, side=side, band_fraction=band, sensitivity=sensitivity)
    search_side = side
    placed_hole = None
    if placed is not None:
        px, py, pw, ph = placed
        placed_side = side_of_hole(px, py, pw, ph, width, height)
        # Een met de hand gezet vlak houdt de zoekkant vast. Een eerder
        # gemeten vlak niet: dat vlak kan op de verkeerde plek staan, en
        # dan blijft elke nieuwe meting op die foute kant zoeken.
        if manual and (side == "auto" or side == placed_side):
            search_side = placed_side
        placed_hole = hole_from_rect(px, py, pw, ph, placed_side)
    holes = find_perforations(
        rgb, side=search_side, band_fraction=band, sensitivity=sensitivity, edge=edge
    )
    if placed_hole is not None:
        partner = partner_for_placed(
            rgb,
            placed_hole,
            holes,
            band_fraction=band,
            sensitivity=sensitivity,
            edge=edge,
        )
    else:
        partner = pitch_partner(holes[0], holes) if holes else None
    role = "off"
    if pair:
        perforation, role = choose_reference(holes, pair, width, height)
    else:
        perforation = holes[0] if holes else None
    if perforation is None and choice is not None and choice.holes:
        holes = choice.holes
        perforation = holes[0]
        partner = pitch_partner(perforation, holes)
    suggestion = None
    soundtrack = None
    attached_suggestion = None
    manual = None
    manual_suggestion = None
    other = None
    second = None
    opposite = []
    if perforation is None:
        message = (
            "Geen perforatie op een donkere of doorzichtige rand gevonden."
            if asked == "auto"
            else "Geen perforatie in de doorzichtige rand gevonden."
            if edge == "clear"
            else "Geen lichte perforatie in een donkere rand gevonden."
        )
        anchor_text = (
            "Zet het groene venster op het zichtbare stuk van het gat. "
            "Je kunt het over het hele beeld schuiven."
        )
        found = None
        chosen = side if side in SIDES else "left"
        manual_hole = manual_perforation(width, height, chosen)
        manual = manual_hole.to_dict()
        manual_suggestion = clamp_box(nominal_picture_box(manual_hole), width, height).to_dict()
    else:
        opposite = opposite_holes(
            rgb, perforation, band_fraction=band, sensitivity=sensitivity, edge=edge
        )
        other = _aligned_opposite(perforation, opposite)
        picture = nominal_picture_box(perforation, holes, opposite)
        second = None
        if second_side in SIDES:
            second = second_hole(
                rgb,
                perforation,
                second_side,
                band_fraction=band,
                sensitivity=sensitivity,
                edge=edge,
            )
        soundtrack_box = suggest_soundtrack_box(rgb, perforation)
        if perforation.side in ("left", "right"):
            soundtrack_box = CropBox(
                soundtrack_box.left, picture.top, soundtrack_box.right, picture.bottom
            )
        else:
            soundtrack_box = CropBox(
                picture.left, soundtrack_box.top, picture.right, soundtrack_box.bottom
            )
        box = separate_picture_from_soundtrack(picture, soundtrack_box, perforation)
        box = clamp_box(box, width, height)
        if choice is not None:
            box = choice.box
        attached = clamp_box(
            attach_picture_to_soundtrack(box, soundtrack_box, perforation),
            width,
            height,
        )
        suggestion = box.to_dict()
        soundtrack = soundtrack_box.to_dict()
        attached_suggestion = attached.to_dict()
        found = perforation.to_dict()
        where = "op de doorzichtige rand, " if edge == "clear" else ""
        message = f"Perforatie gevonden, {where}{SIDE_NL[perforation.side]}."
        anchor_text = ANCHOR_TEXT[perforation.side]
    return {
        "index": index,
        "name": path.name,
        "token": token,
        "width": width,
        "height": height,
        "preview_width": preview_width,
        "preview_height": preview_height,
        "preview_url": (
            f"/api/preview/{index}.jpg?s={token}&side={side}&band={band}"
            f"&sensitivity={sensitivity}&edge={edge}"
        ),
        "perforation": found,
        "manual_perforation": manual,
        "manual_suggestion": manual_suggestion,
        "suggestion": suggestion,
        "attached": attached_suggestion,
        "soundtrack": soundtrack,
        "anchor_text": anchor_text,
        "message": (
            "De gekozen perforatie is te zwak. De andere perforatie houdt het kader op zijn plek."
            if role == "second"
            else message
        ),
        "perforations": [hole.to_dict() for hole in holes],
        "opposite": None if perforation is None or other is None else other.to_dict(),
        "opposites": [] if perforation is None else [hole.to_dict() for hole in opposite],
        "second": None if perforation is None or second is None else second.to_dict(),
        "partner": None if partner is None else partner.to_dict(),
        "pair_role": role,
        "preview_bytes": preview_bytes,
    }


def _jpeg_preview(image, max_edge: int = 1500) -> tuple[bytes, int, int]:
    import io

    from PIL import Image

    preview = image.copy()
    preview.thumbnail((max_edge, max_edge), Image.Resampling.LANCZOS)
    if preview.mode != "RGB":
        preview = preview.convert("RGB")
    buffer = io.BytesIO()
    preview.save(buffer, format="JPEG", quality=86)
    return buffer.getvalue(), preview.size[0], preview.size[1]


def _frame_path(index: int) -> tuple[Path, int]:
    with STATE.lock:
        frames = list(STATE.frames)
        token = STATE.token
    if not frames:
        raise ValueError("Open eerst een map.")
    if index < 0 or index >= len(frames):
        raise ValueError("Dat frame bestaat niet.")
    return frames[index], token


def _pause_job(payload: dict) -> dict:
    with STATE.lock:
        if not STATE.job["running"] or STATE.job.get("kind") not in ("process", "scan", "duplicates"):
            raise ValueError("Er loopt geen taak om te pauzeren.")
        request = dict(payload)
        if STATE.job.get("output_dir"):
            request["output_dir"] = STATE.job["output_dir"]
        original = STATE.request or {}
        for key in ("fixed_reference", "frame_fixes", "place_fixes", "range_names", "second_side", "second_pad"):
            if key not in request and original.get(key) is not None:
                request[key] = original[key]
        STATE.pause_request = request
        STATE.job["stopping"] = True
        STATE.job["pausing"] = True
    STATE.cancel.set()
    return {"ok": True, "pausing": True}


def _remember_job(payload: dict) -> None:
    """Bewaar het verzoek. Een nieuwe taak laat een pauze los."""

    if not payload.get("continuing"):
        STATE.held = None
    STATE.request = dict(payload)
    STATE.pause_request = None


def _fixed_reference(payload: dict) -> dict | None:
    raw = payload.get("fixed_reference")
    if raw is None:
        return None
    if not isinstance(raw, dict):
        raise ValueError("Het zichtbare beeld heeft nog geen lijnen en perforatie.")
    crop = raw.get("crop") or {}
    hole = raw.get("perforation") or {}
    try:
        box = {
            "left": int(crop["left"]),
            "top": int(crop["top"]),
            "right": int(crop["right"]),
            "bottom": int(crop["bottom"]),
        }
        perf = {
            "x": int(hole["x"]),
            "y": int(hole["y"]),
            "width": int(hole["width"]),
            "height": int(hole["height"]),
            "side": str(hole.get("side") or ""),
        }
    except (KeyError, TypeError, ValueError):
        raise ValueError("Het zichtbare beeld heeft nog geen lijnen en perforatie.")
    if perf["side"] not in SIDES or perf["width"] < 4 or perf["height"] < 4:
        raise ValueError("Het zichtbare beeld heeft nog geen lijnen en perforatie.")
    if box["right"] - box["left"] < 8 or box["bottom"] - box["top"] < 8:
        raise ValueError("De uitsnede is te klein.")
    fixed = {"crop": box, "perforation": perf}
    for key in ("left_inner", "right_inner"):
        if raw.get(key) is None:
            continue
        try:
            fixed[key] = int(raw[key])
        except (TypeError, ValueError):
            raise ValueError("Het zichtbare beeld heeft nog geen lijnen en perforatie.")
    return fixed


def _frame_fixes(payload: dict) -> dict[str, dict] | None:
    """Bewaarde correcties per frame. Een onbruikbare correctie wordt overgeslagen."""

    raw = payload.get("frame_fixes")
    if raw is None:
        return None
    if not isinstance(raw, dict):
        raise ValueError("De bewaarde correcties zijn ongeldig.")
    fixes: dict[str, dict] = {}
    for name, item in raw.items():
        if not isinstance(name, str) or not name or Path(name).name != name:
            continue
        if not isinstance(item, dict):
            continue
        try:
            fixed = _fixed_reference({"fixed_reference": item})
        except ValueError:
            continue
        if fixed is not None:
            fixes[name] = fixed
    return fixes


def _selection_batches(payload: dict) -> list[dict] | None:
    """Elke batch houdt de namen en de instellingen die bij het toevoegen golden."""
    raw = payload.get("selection_batches")
    if not isinstance(raw, list) or not raw:
        return None
    batches: list[dict] = []
    for item in raw:
        if not isinstance(item, dict):
            continue
        names = item.get("names")
        if not isinstance(names, list):
            continue
        clean_names = []
        for name in names:
            if isinstance(name, str) and name and name not in clean_names:
                clean_names.append(name)
        if not clean_names:
            continue
        batch = dict(item)
        batch["names"] = clean_names
        batches.append(batch)
    return batches or None


def _batch_offsets(batch: dict, fallback: CropOffsets) -> CropOffsets:
    raw = batch.get("offsets")
    if not isinstance(raw, dict):
        return fallback
    return CropOffsets.from_dict(raw).normalized()


def _run_selection_batches(
    input_dir: Path,
    output_dir: Path,
    payload: dict,
    batches: list[dict],
    *,
    fallback_offsets: CropOffsets,
    fallback_side: str,
    fallback_band: float,
    fallback_sensitivity: float,
    fallback_edge: str,
    fallback_reference,
    skip: set[str],
    on_progress,
    on_result,
) -> object:
    frames = list_frames(input_dir)
    present = {path.name for path in frames}
    planned: list[tuple[dict, set[str]]] = []
    total = 0
    for batch in batches:
        names = {name for name in batch["names"] if name in present and name not in skip}
        if not names:
            continue
        planned.append((batch, names))
        total += len(names)
    if not planned:
        raise ValueError("Er zijn geen frames in de selecties.")

    done = 0
    results = []
    succeeded = 0
    failed = 0
    cancelled = False
    report_path = ""
    geluid_dir = None
    output = str(output_dir)

    def progress(current: int, _batch_total: int, name: str) -> None:
        if on_progress:
            on_progress(done + current, total, name)

    def result(frame, current: int, _batch_total: int) -> None:
        if on_result:
            on_result(frame, done + current, total)

    for batch, names in planned:
        side = batch.get("side") if batch.get("side") in SIDES else fallback_side
        offsets = _batch_offsets(batch, fallback_offsets)
        size = batch.get("reference_size") or {}
        reference = fallback_reference
        if isinstance(size, dict) and size.get("width") and size.get("height"):
            reference = (int(size["width"]), int(size["height"]))
        outcome = process_folder(
            input_dir,
            output_dir,
            offsets,
            side=side,
            band_fraction=float(batch.get("band", fallback_band)),
            sensitivity=float(batch.get("sensitivity", fallback_sensitivity)),
            edge=_edge_name(batch.get("edge", fallback_edge)),
            reference_size=reference,
            on_progress=progress,
            on_result=result,
            should_cancel=STATE.cancel.is_set,
            skip_names=skip,
            perf_pad=pad_values(batch.get("perf_pad", payload.get("perf_pad"))),
            second_side=str(batch.get("second_side") or ""),
            second_pad=pad_values(batch.get("second_pad")),
            manual_window=bool(batch.get("manual_window", payload.get("manual_window"))),
            imprints=clean_imprints(batch.get("imprints")),
            repair=clean_repair(batch.get("repair")),
            pair=clean_pair(batch.get("pair")),
            film_format=str(batch.get("film_format") or payload.get("film_format") or "16mm"),
            fixed=_fixed_reference(batch),
            range_names=names,
            filters=clean_filters(batch.get("filters")),
                    watermark=clean_watermark(batch.get("watermark")),
                    auto_crop=bool(batch.get("auto_crop", payload.get("auto_crop"))),
        )
        results.extend(outcome.frames)
        succeeded += outcome.succeeded
        failed += outcome.failed
        done += outcome.total
        report_path = outcome.report_path
        geluid_dir = outcome.geluid_dir
        output = outcome.output_dir
        if outcome.cancelled:
            cancelled = True
            break
    from .batch import BatchResult

    return BatchResult(
        total=total,
        succeeded=succeeded,
        failed=failed,
        cancelled=cancelled,
        output_dir=output,
        report_path=report_path,
        geluid_dir=geluid_dir,
        frames=results,
    )


def _range_names(payload: dict) -> set[str] | None:
    raw = payload.get("range_names")
    if raw is None:
        return None
    if not isinstance(raw, list):
        raise ValueError("Er zijn geen frames in dit bereik.")
    names = {name for name in raw if isinstance(name, str) and name}
    if not names:
        raise ValueError("Er zijn geen frames in dit bereik.")
    return names


def _skip_names(raw) -> set[str]:
    if not isinstance(raw, list):
        return set()
    return {name for name in raw if isinstance(name, str) and name}


def _position_list(raw) -> list[int | None] | None:
    if not isinstance(raw, list) or not raw:
        return None
    positions: list[int | None] = []
    for item in raw:
        if item is None:
            positions.append(None)
            continue
        try:
            positions.append(int(item))
        except (TypeError, ValueError):
            positions.append(None)
    return positions


def _resume_job() -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Er loopt al een verwerking.")
        held = STATE.held
    if not held:
        raise ValueError("Er is niets om verder te zetten.")
    payload = dict(held.get("payload") or {})
    payload["continuing"] = True
    kind = held.get("kind")
    try:
        if kind == "process":
            payload["resume"] = True
            if not str(payload.get("project") or "").strip():
                payload["project"] = str(payload.get("name") or "").strip()
            return _start_job(payload)
        if kind == "scan":
            payload["skip"] = list(held.get("checked") or [])
            return _start_scan(payload)
        if kind == "duplicates":
            payload["positions"] = list(held.get("positions") or [])
            return _start_duplicates(payload)
    except Exception:
        with STATE.lock:
            STATE.held = held
        raise
    raise ValueError("Er is niets om verder te zetten.")


def _offsets_ready(offsets: CropOffsets) -> bool:
    if offsets.right - offsets.left < 8 or offsets.bottom - offsets.top < 8:
        return False
    if offsets.has_soundtrack and offsets.sound_right - offsets.sound_left < 4:
        return False
    return True


def _read_offsets(raw) -> CropOffsets | None:
    if not isinstance(raw, dict) or not raw:
        return None
    try:
        offsets = CropOffsets.from_dict(raw).normalized()
    except (KeyError, TypeError, ValueError):
        return None
    return offsets if _offsets_ready(offsets) else None


def _save_project(payload: dict) -> dict:
    partial = bool(payload.get("partial"))
    name = str(payload.get("name") or "").strip()
    if partial and not name:
        raise ValueError("Kies een projectnaam.")
    if name:
        name = project_store.safe_name(name)
    try:
        previous = project_store.load_project(name) if name else {}
    except ValueError:
        previous = {}
    if partial and not previous:
        raise ValueError("Dat project bestaat niet.")
    input_raw = str(payload.get("input_dir") or "").strip()
    if not input_raw and partial:
        input_raw = str(previous.get("input_dir") or "").strip()
    input_dir = None
    if input_raw:
        input_dir = Path(input_raw).expanduser()
        if not input_dir.is_dir():
            raise ValueError("De bronmap bestaat niet.")
        input_dir = input_dir.resolve()
    elif not partial:
        raise ValueError("Open eerst een bronmap.")
    output_raw = str(payload.get("output_dir") or "").strip()
    if not output_raw and partial:
        output_raw = str(previous.get("output_dir") or "").strip()
    if not output_raw and not partial:
        raise ValueError("Kies een doelmap.")
    output_dir = Path(output_raw).expanduser() if output_raw else None
    side = payload.get("side")
    if side not in SIDES:
        if partial and previous.get("side") in SIDES:
            side = previous.get("side")
        elif partial:
            side = ""
        else:
            raise ValueError("Zet eerst de kant van de perforatie vast.")
    offsets = _read_offsets(payload.get("offsets"))
    if offsets is None and partial:
        offsets = _read_offsets(previous.get("offsets"))
    if offsets is None and not partial:
        raw_offsets = payload.get("offsets") or {}
        try:
            checked = CropOffsets.from_dict(raw_offsets).normalized()
        except (KeyError, TypeError, ValueError) as error:
            raise ValueError("Zet eerst de uitsnedelijnen.") from error
        if checked.has_soundtrack and checked.sound_right - checked.sound_left < 4:
            raise ValueError("De geluidstrack is te smal.")
        raise ValueError("Zet eerst de uitsnedelijnen.")
    if not name:
        name = project_store.default_project_name(str(input_dir))
        name = project_store.safe_name(name)
        try:
            previous = project_store.load_project(name)
        except ValueError:
            previous = {}
    if "band" in payload:
        band = float(payload.get("band", DEFAULT_BAND))
    elif partial:
        band = float(previous.get("band", DEFAULT_BAND))
    else:
        band = float(DEFAULT_BAND)
    if "sensitivity" in payload:
        sensitivity = float(payload.get("sensitivity", DEFAULT_SENSITIVITY))
    elif partial:
        sensitivity = float(previous.get("sensitivity", DEFAULT_SENSITIVITY))
    else:
        sensitivity = float(DEFAULT_SENSITIVITY)
    edge = _edge_name(payload.get("edge", previous.get("edge", "dark") if partial else "dark"))
    size = payload.get("reference_size") or None
    reference = None
    if isinstance(size, dict) and size.get("width") and size.get("height"):
        reference = {"width": int(size["width"]), "height": int(size["height"])}
    frames = list_frames(input_dir) if input_dir is not None else []
    present = {frame.name for frame in frames}
    completed = project_store.finished_names(input_dir, output_dir if output_dir is not None and output_dir.is_dir() else None) if input_dir is not None else []
    total = len(frames)
    done = len(completed)
    remaining = total - done
    try:
        previous = project_store.load_project(name)
    except ValueError:
        previous = {}
    if "edge" not in payload:
        edge = _edge_name(previous.get("edge", "dark"))
    skipped = _clean_skipped(payload.get("skipped"), set(completed))
    if "skipped" not in payload:
        skipped = _clean_skipped(previous.get("skipped"), set(completed))
        if not skipped and output_dir is not None and output_dir.is_dir():
            skipped = _clean_skipped(report_skipped(output_dir), set(completed))
    if "faults" in payload:
        faults = _clean_faults(payload.get("faults"), present)
    else:
        faults = _clean_faults(previous.get("faults"), present)
    if "kept_faults" in payload:
        kept_faults = _clean_faults(payload.get("kept_faults"), present)
    else:
        kept_faults = _clean_faults(previous.get("kept_faults"), present)
    if "imprints" in payload:
        imprints = clean_imprints(payload.get("imprints"))
    else:
        imprints = clean_imprints(previous.get("imprints"))
    if "filters" in payload:
        filters = clean_filters(payload.get("filters"))
    else:
        filters = clean_filters(previous.get("filters"))
    if "watermark" in payload:
        watermark = clean_watermark(payload.get("watermark"))
    else:
        watermark = clean_watermark(previous.get("watermark"))
    if "crop_selections" in payload:
        crop_selections = _clean_selections(payload.get("crop_selections"))
    else:
        crop_selections = _clean_selections(previous.get("crop_selections"))
    if "repair" in payload:
        repair = clean_repair(payload.get("repair"))
    else:
        repair = clean_repair(previous.get("repair"))
    if "pair" in payload:
        pair = clean_pair(payload.get("pair"))
    else:
        pair = clean_pair(previous.get("pair"))
    if "frame_fixes" in payload:
        frame_fixes = _frame_fixes(payload) or {}
    else:
        frame_fixes = _frame_fixes(previous) or {}
    if "aeo_project" in payload:
        aeo_project = project_store.clean_aeo_project(payload.get("aeo_project"))
    else:
        aeo_project = project_store.clean_aeo_project(previous.get("aeo_project"))
    if "aeo_settings" in payload:
        aeo_settings = project_store.clean_aeo_settings(payload.get("aeo_settings"))
    else:
        aeo_settings = project_store.clean_aeo_settings(previous.get("aeo_settings"))
    stored = {
        "version": 1,
        "name": name,
        "saved_at": project_store.stamp(),
        "input_dir": str(input_dir) if input_dir is not None else "",
        "output_dir": str(output_dir) if output_dir is not None else "",
        "side": side,
        "band": band,
        "sensitivity": sensitivity,
        "edge": edge,
        "shift_pixels": _shift_pixels(payload),
        "manual_window": bool(payload.get("manual_window")),
        "offsets": offsets.to_dict() if offsets is not None else {},
        "sound": bool(payload.get("sound")),
        "sound_attached": bool(payload.get("sound_attached")),
        "crop_locked": bool(payload.get("crop_locked")),
        "perf_pad": {
            "left": pad_values(payload.get("perf_pad"))[0],
            "top": pad_values(payload.get("perf_pad"))[1],
            "right": pad_values(payload.get("perf_pad"))[2],
            "bottom": pad_values(payload.get("perf_pad"))[3],
        },
        "second_side": str(payload.get("second_side") or ""),
        "second_pad": {
            "left": pad_values(payload.get("second_pad"))[0],
            "top": pad_values(payload.get("second_pad"))[1],
            "right": pad_values(payload.get("second_pad"))[2],
            "bottom": pad_values(payload.get("second_pad"))[3],
        },
        "reference_size": reference,
        "completed": completed,
        "skipped": skipped,
        "faults": faults,
        "kept_faults": kept_faults,
        "imprints": imprints,
        "filters": filters,
        "watermark": watermark,
        "crop_selections": crop_selections,
        "repair": repair,
        "pair": pair,
        "film_format": str(payload.get("film_format") or previous.get("film_format") or "16mm"),
        "frame_fixes": frame_fixes,
        "aeo_project": aeo_project,
        "aeo_settings": aeo_settings,
        "done": done,
        "total": total,
        "remaining": remaining,
    }
    project_store.write_project(stored)
    if remaining == 0 and done:
        message = f"Project {name} bewaard. Alle {done} bestanden zijn klaar."
    elif done:
        message = f"Project {name} bewaard. {done} bestanden zijn klaar, nog {remaining}."
    else:
        message = f"Project {name} bewaard."
    return {
        "ok": True,
        "name": name,
        "done": done,
        "remaining": remaining,
        "total": total,
        "completed": completed,
        "skipped": skipped,
        "faults": faults,
        "kept_faults": kept_faults,
        "imprints": imprints,
        "message": message,
    }


def _clean_selections(raw) -> list[dict]:
    """Bewaar elk selectiebereik en het tijdstip waarop het verwerkt is."""
    if not isinstance(raw, list):
        return []
    cleaned: list[dict] = []
    for item in raw:
        if not isinstance(item, dict):
            continue
        try:
            start = int(item.get("from"))
            end = int(item.get("to"))
        except (TypeError, ValueError):
            continue
        if start < 1 or end < 1:
            continue
        if end < start:
            start, end = end, start
        processed = item.get("processed")
        kept = {
            "from": start,
            "to": end,
            "processed": processed if isinstance(processed, str) else "",
        }
        if isinstance(item.get("settings"), dict):
            kept["settings"] = item.get("settings")
        if isinstance(item.get("job"), dict):
            kept["job"] = item.get("job")
        cleaned.append(kept)
    return cleaned


def _clean_faults(names, present: set[str]) -> list[str]:
    """Foute frames blijven bewaard zolang het bestand nog in de bronmap staat."""

    if not isinstance(names, list):
        return []
    faults: list[str] = []
    for name in names:
        if not isinstance(name, str) or not name or name in faults or name not in present:
            continue
        if name != Path(name).name or name.startswith("."):
            continue
        faults.append(name)
    return faults


def _clean_skipped(names, done: set[str]) -> list[str]:
    if not isinstance(names, list):
        return []
    skipped: list[str] = []
    for name in names:
        if not isinstance(name, str) or not name or name in done or name in skipped:
            continue
        skipped.append(name)
    return skipped


def _project_view(data: dict) -> dict:
    view = dict(data)
    output_raw = str(data.get("output_dir") or "").strip()
    output_dir = Path(output_raw).expanduser() if output_raw else None
    done = set(data.get("completed") or [])
    if output_dir is not None and output_dir.is_dir():
        done |= set(project_store.image_names(output_dir))
    skipped = _clean_skipped(data.get("skipped"), done)
    if not skipped and "skipped" not in data and output_dir is not None and output_dir.is_dir():
        skipped = _clean_skipped(report_skipped(output_dir), done)
    view["skipped"] = skipped
    present: set[str] | None = None
    input_raw = str(data.get("input_dir") or "").strip()
    if input_raw:
        folder = Path(input_raw).expanduser()
        if folder.is_dir():
            present = {frame.name for frame in list_frames(folder)}
    view["faults"] = _clean_faults(data.get("faults"), present if present is not None else set())
    view["kept_faults"] = _clean_faults(data.get("kept_faults"), present if present is not None else set())
    view["imprints"] = clean_imprints(data.get("imprints"))
    view["filters"] = clean_filters(data.get("filters"))
    view["watermark"] = clean_watermark(data.get("watermark"))
    view["crop_selections"] = _clean_selections(data.get("crop_selections"))
    view["frame_fixes"] = _frame_fixes(data) or {}
    return view


def _skipped_after(prior: list, frames, replace: bool) -> list[str]:
    if replace:
        return [frame.name for frame in frames if not frame.ok]
    attempted = {frame.name: frame.ok for frame in frames}
    kept: list[str] = []
    seen: set[str] = set()
    for name in _clean_skipped(prior, set()):
        if attempted.get(name) is True or name in seen:
            continue
        kept.append(name)
        seen.add(name)
    for frame in frames:
        if not frame.ok and frame.name not in seen:
            kept.append(frame.name)
            seen.add(frame.name)
    return kept


def _start_job(payload: dict) -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Er loopt al een verwerking.")
        input_dir = STATE.input_dir
        if input_dir is None:
            raise ValueError("Open eerst een bronmap.")
    output_raw = str(payload.get("output_dir", "")).strip()
    if not output_raw:
        raise ValueError("Kies een doelmap.")
    output_dir = Path(output_raw).expanduser()
    side = payload.get("side")
    auto_crop = bool(payload.get("auto_crop"))
    if side not in SIDES and not (auto_crop and side == "auto"):
        raise ValueError("Zet eerst de kant van de perforatie vast.")
    offsets = CropOffsets.from_dict(payload.get("offsets") or {}).normalized()
    if offsets.right - offsets.left < 8:
        raise ValueError("De uitsnede is te smal.")
    if offsets.bottom - offsets.top < 8:
        raise ValueError("De uitsnede is te laag.")
    if offsets.has_soundtrack and (offsets.sound_left is None or offsets.sound_right is None):
        raise ValueError("Zet beide lijnen van de geluidstrack.")
    if offsets.has_soundtrack and offsets.sound_right - offsets.sound_left < 4:
        raise ValueError("De geluidstrack is te smal.")
    band = float(payload.get("band", DEFAULT_BAND))
    sensitivity = float(payload.get("sensitivity", DEFAULT_SENSITIVITY))
    edge = _edge_name(payload.get("edge", "dark"))
    size = payload.get("reference_size") or {}
    reference = None
    if size:
        reference = (int(size["width"]), int(size["height"]))
    perf_pad = pad_values(payload.get("perf_pad"))
    manual_window = bool(payload.get("manual_window"))
    retry = bool(payload.get("retry_skipped"))
    only_names: set[str] | None = None
    skip: set[str] = set()
    if retry:
        names = _clean_skipped(payload.get("skipped"), set())
        if not names and output_dir.is_dir():
            names = report_skipped(output_dir)
        if not names:
            project_name = str(payload.get("project") or "").strip()
            if project_name:
                try:
                    names = _clean_skipped(
                        project_store.load_project(project_name).get("skipped"), set()
                    )
                except ValueError:
                    names = []
        if not names:
            raise ValueError("Er zijn geen overgeslagen frames om toe te voegen.")
        restore_skipped(input_dir, names)
        only_names = set(names)
    elif payload.get("resume"):
        project_name = str(payload.get("project") or "").strip()
        if not project_name:
            raise ValueError("Kies een projectnaam om verder te gaan.")
        stored = project_store.load_project(project_name)
        stored_input = Path(str(stored.get("input_dir") or "")).expanduser()
        if stored_input.exists():
            stored_input = stored_input.resolve()
        if str(stored_input) != str(input_dir.resolve()):
            raise ValueError("Dit project hoort bij een andere bronmap.")
        recorded = set(stored.get("completed") or [])
        if output_dir.is_dir():
            recorded &= set(project_store.image_names(output_dir))
        skip = recorded
    resume_settings = {
        "name": str(payload.get("project") or "").strip(),
        "input_dir": str(input_dir),
        "output_dir": str(output_dir),
        "side": side,
        "band": band,
        "sensitivity": sensitivity,
        "edge": edge,
        "shift_pixels": _shift_pixels(payload),
        "manual_window": manual_window,
        "offsets": offsets.to_dict(),
        "sound": bool(payload.get("sound")),
        "sound_attached": bool(payload.get("sound_attached")),
        "crop_locked": bool(payload.get("crop_locked")),
        "perf_pad": {
            "left": pad_values(payload.get("perf_pad"))[0],
            "top": pad_values(payload.get("perf_pad"))[1],
            "right": pad_values(payload.get("perf_pad"))[2],
            "bottom": pad_values(payload.get("perf_pad"))[3],
        },
        "second_side": str(payload.get("second_side") or ""),
        "second_pad": {
            "left": pad_values(payload.get("second_pad"))[0],
            "top": pad_values(payload.get("second_pad"))[1],
            "right": pad_values(payload.get("second_pad"))[2],
            "bottom": pad_values(payload.get("second_pad"))[3],
        },
        "reference_size": (
            {"width": reference[0], "height": reference[1]} if reference else None
        ),
        "pair": clean_pair(payload.get("pair")),
        "film_format": str(payload.get("film_format") or "16mm"),
        "auto_crop": auto_crop,
    }
    if "faults" in payload:
        resume_settings["faults"] = payload.get("faults")
    if "kept_faults" in payload:
        resume_settings["kept_faults"] = payload.get("kept_faults")
    if "imprints" in payload:
        resume_settings["imprints"] = payload.get("imprints")
    if "watermark" in payload:
        resume_settings["watermark"] = payload.get("watermark")
    fixed = _fixed_reference(payload)
    fixes = _frame_fixes(payload)
    range_names = _range_names(payload)
    if payload.get("place_fixes"):
        if not fixes:
            raise ValueError("Er zijn geen gecorrigeerde frames om terug te plaatsen.")
        restore_skipped(input_dir, list(fixes))
        range_names = set(fixes)
        skip -= range_names
    selection_batches = _selection_batches(payload)
    if selection_batches:
        for batch in selection_batches:
            side_name = batch.get("side") if batch.get("side") in SIDES else side
            if side_name not in SIDES:
                raise ValueError("Zet eerst de kant van de perforatie vast.")
            batch_offsets = _batch_offsets(batch, offsets)
            if batch_offsets.right - batch_offsets.left < 8:
                raise ValueError("De uitsnede is te smal.")
            if batch_offsets.bottom - batch_offsets.top < 8:
                raise ValueError("De uitsnede is te laag.")
    if payload.get("place_fixed"):
        range_names = set(restored_for_crop(input_dir))
        _replace_open_frames(input_dir)
        skip -= range_names
        selection_batches = None
    STATE.cancel.clear()
    with STATE.lock:
        _remember_job(payload)
        STATE.job = _idle_job()
        STATE.job["running"] = True
        STATE.job["kind"] = "process"
        STATE.job["retry"] = retry
        STATE.job["output_dir"] = str(output_dir)
        STATE.job["sensitivity"] = sensitivity
        STATE.job["band_fraction"] = band

    def on_progress(current: int, total: int, name: str) -> None:
        with STATE.lock:
            STATE.job["current"] = current
            STATE.job["total"] = total
            STATE.job["name"] = name

    def on_result(result, current: int, total: int) -> None:
        with STATE.lock:
            STATE.job["current"] = current
            STATE.job["total"] = total
            if result.ok:
                STATE.job["succeeded"] += 1
            else:
                STATE.job["failed"] += 1
                if len(STATE.job["failures"]) < 20:
                    STATE.job["failures"].append(
                        {"name": result.name, "message": result.message}
                    )

    def run() -> None:
        try:
            if selection_batches:
                outcome = _run_selection_batches(
                    input_dir,
                    output_dir,
                    payload,
                    selection_batches,
                    fallback_offsets=offsets,
                    fallback_side=side,
                    fallback_band=band,
                    fallback_sensitivity=sensitivity,
                    fallback_edge=edge,
                    fallback_reference=reference,
                    skip=skip,
                    on_progress=on_progress,
                    on_result=on_result,
                )
            else:
                outcome = process_folder(
                    input_dir,
                    output_dir,
                    offsets,
                    side=side,
                    band_fraction=band,
                    sensitivity=sensitivity,
                    edge=edge,
                    reference_size=reference,
                    on_progress=on_progress,
                    on_result=on_result,
                    should_cancel=STATE.cancel.is_set,
                    skip_names=skip,
                    only_names=only_names,
                    perf_pad=perf_pad,
                    second_side=str(payload.get("second_side") or ""),
                    second_pad=pad_values(payload.get("second_pad")),
                    manual_window=manual_window,
                    imprints=clean_imprints(payload.get("imprints")),
                    repair=clean_repair(payload.get("repair")),
                    pair=clean_pair(payload.get("pair")),
                    film_format=str(payload.get("film_format") or "16mm"),
                    fixed=fixed,
                    fixes=fixes,
                    range_names=range_names,
                    filters=clean_filters(payload.get("filters")),
                    watermark=clean_watermark(payload.get("watermark")),
                    auto_crop=auto_crop,
                )
            with STATE.lock:
                pause_payload = STATE.pause_request
            replace = not outcome.cancelled and not retry and not payload.get("resume")
            skipped = _skipped_after(payload.get("skipped"), outcome.frames, replace)
            if output_dir.is_dir():
                present = set(project_store.image_names(output_dir))
                skipped = [name for name in skipped if name not in present]
            if input_dir is not None and not outcome.cancelled:
                collect_skipped(input_dir, output_dir)
                _replace_open_frames(input_dir)
            saved = None
            save_error = None
            settings_name = str((pause_payload or resume_settings).get("name") or "").strip()
            project_exists = bool(settings_name) and project_store.project_path(settings_name).is_file()
            remember = pause_payload is not None or bool(payload.get("resume")) or retry or project_exists
            if remember:
                settings = dict(pause_payload or resume_settings)
                settings["skipped"] = skipped
                try:
                    saved = _save_project(settings)
                    skipped = list(saved["skipped"])
                except Exception as error:
                    save_error = str(error)
            with STATE.lock:
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["cancelled"] = outcome.cancelled
                STATE.job["succeeded"] = outcome.succeeded
                STATE.job["failed"] = outcome.failed
                STATE.job["total"] = outcome.total
                STATE.job["report_path"] = outcome.report_path
                STATE.job["output_dir"] = outcome.output_dir
                STATE.job["geluid_dir"] = outcome.geluid_dir
                STATE.job["retry"] = retry
                STATE.job["skipped"] = skipped
                STATE.job["failures"] = [
                    {"name": frame.name, "message": frame.message}
                    for frame in outcome.frames
                    if not frame.ok
                ]
                if saved is not None:
                    STATE.job["paused"] = bool(outcome.cancelled and pause_payload is not None)
                    STATE.job["project_name"] = saved["name"]
                    STATE.job["remaining"] = saved["remaining"]
                    STATE.job["completed"] = saved["completed"]
                STATE.job["pausing"] = False
                if STATE.job.get("paused"):
                    remembered = dict(pause_payload or {})
                    remembered["name"] = saved["name"]
                    remembered["project"] = saved["name"]
                    STATE.held = {"kind": "process", "payload": remembered}
                else:
                    STATE.held = None
                if save_error:
                    STATE.job["error"] = save_error
                if payload.get("place_fixed") and input_dir is not None:
                    STATE.job["frames"] = [path.name for path in list_frames(input_dir)]
                    STATE.job["fixed"] = fixed_names(input_dir)
                    STATE.job["damaged"] = damaged_names(input_dir)
                    STATE.job["order"] = sequence_names(input_dir)
            STATE.pause_request = None
        except Exception as error:
            with STATE.lock:
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["error"] = str(error)
                STATE.job["pausing"] = False
                if not payload.get("continuing"):
                    STATE.held = None
            STATE.pause_request = None

    threading.Thread(target=run, daemon=True).start()
    return {"ok": True}


def _scan_only(raw, folder: Path) -> set[str] | None:
    """None betekent de hele map. Een lijst beperkt de scan tot die frames."""

    if raw is None:
        return None
    if not isinstance(raw, list) or not raw:
        raise ValueError("Er zijn geen foute frames om opnieuw te scannen.")
    present = {frame.name for frame in list_frames(folder)}
    names: set[str] = set()
    for name in raw:
        if isinstance(name, str) and name in present:
            names.add(name)
    if not names:
        raise ValueError("De foute frames staan niet meer in de bronmap.")
    return names


def _start_scan(payload: dict) -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Er loopt al een verwerking.")
        input_dir = STATE.input_dir
        if input_dir is None:
            raise ValueError("Open eerst een bronmap.")
    side = payload.get("side")
    auto_crop = bool(payload.get("auto_crop"))
    if side not in SIDES and not (auto_crop and side == "auto"):
        raise ValueError("Zet eerst de kant van de perforatie vast.")
    offsets = CropOffsets.from_dict(payload.get("offsets") or {}).normalized()
    if offsets.right - offsets.left < 8:
        raise ValueError("De uitsnede is te smal.")
    if offsets.bottom - offsets.top < 8:
        raise ValueError("De uitsnede is te laag.")
    if offsets.has_soundtrack and (offsets.sound_left is None or offsets.sound_right is None):
        raise ValueError("Zet beide lijnen van de geluidstrack.")
    if offsets.has_soundtrack and offsets.sound_right - offsets.sound_left < 4:
        raise ValueError("De geluidstrack is te smal.")
    band = float(payload.get("band", DEFAULT_BAND))
    sensitivity = float(payload.get("sensitivity", DEFAULT_SENSITIVITY))
    edge = _edge_name(payload.get("edge", "dark"))
    size = payload.get("reference_size") or {}
    reference = None
    if size:
        reference = (int(size["width"]), int(size["height"]))
    perf_pad = pad_values(payload.get("perf_pad"))
    second_side = str(payload.get("second_side") or "")
    second_pad = pad_values(payload.get("second_pad"))
    only_names = _scan_only(payload.get("only"), input_dir)
    skip_names = _skip_names(payload.get("skip"))
    fixed = _fixed_reference(payload)
    STATE.cancel.clear()
    with STATE.lock:
        _remember_job(payload)
        STATE.job = _idle_job()
        STATE.job["running"] = True
        STATE.job["kind"] = "scan"
        STATE.job["rescan"] = only_names is not None
        STATE.job["checked"] = []
        STATE.job["sensitivity"] = sensitivity
        STATE.job["band_fraction"] = band

    def on_progress(current: int, total: int, name: str) -> None:
        with STATE.lock:
            STATE.job["current"] = current
            STATE.job["total"] = total
            STATE.job["name"] = name

    def on_result(result, current: int, total: int) -> None:
        with STATE.lock:
            STATE.job["current"] = current
            STATE.job["total"] = total
            if result.ok:
                STATE.job["succeeded"] += 1
            else:
                STATE.job["failed"] += 1
                STATE.job["failures"].append(
                    {"name": result.name, "message": result.message}
                )

    def run() -> None:
        try:
            outcome = scan_folder(
                input_dir,
                offsets,
                side=side,
                band_fraction=band,
                sensitivity=sensitivity,
                edge=edge,
                reference_size=reference,
                on_progress=on_progress,
                on_result=on_result,
                should_cancel=STATE.cancel.is_set,
                perf_pad=perf_pad,
                second_side=second_side,
                second_pad=second_pad,
                only_names=only_names,
                skip_names=skip_names or None,
                pair=clean_pair(payload.get("pair")),
                fixed=fixed,
                auto_crop=auto_crop,
            )
            prior = [name for name in (payload.get("skip") or []) if isinstance(name, str)]
            checked = list(dict.fromkeys([*prior, *outcome.checked]))
            with STATE.lock:
                pause_payload = STATE.pause_request
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["cancelled"] = outcome.cancelled
                STATE.job["succeeded"] = outcome.succeeded
                STATE.job["failed"] = outcome.failed
                STATE.job["total"] = outcome.total
                STATE.job["checked"] = list(outcome.checked)
                STATE.job["failures"] = outcome.to_dict()["failures"]
                STATE.job["sensitivity"] = outcome.sensitivity
                STATE.job["band_fraction"] = outcome.band_fraction
                STATE.job["pausing"] = False
                paused = bool(outcome.cancelled and pause_payload is not None)
                STATE.job["paused"] = paused
                if paused:
                    STATE.held = {
                        "kind": "scan",
                        "payload": dict(STATE.request or payload),
                        "checked": checked,
                    }
                else:
                    STATE.held = None
                STATE.pause_request = None
        except Exception as error:
            with STATE.lock:
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["error"] = str(error)
                STATE.job["pausing"] = False
                if not payload.get("continuing"):
                    STATE.held = None
            STATE.pause_request = None

    threading.Thread(target=run, daemon=True).start()
    return {"ok": True}


def _shift_pixels(payload: dict) -> int | None:
    raw = payload.get("shift_pixels")
    if raw in (None, "", 0, "0"):
        return None
    try:
        value = int(round(float(raw)))
    except (TypeError, ValueError):
        raise ValueError("De verschuiving moet een aantal pixels zijn.") from None
    if value < 1 or value > 4000:
        raise ValueError("De verschuiving moet tussen 1 en 4000 pixels liggen.")
    return value


def _start_duplicates(payload: dict) -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Er loopt al een verwerking.")
        input_dir = STATE.input_dir
        if input_dir is None:
            raise ValueError("Open eerst een bronmap.")
    side = payload.get("side")
    if side not in SIDES:
        raise ValueError("Zet eerst de kant van de perforatie vast.")
    band = float(payload.get("band", DEFAULT_BAND))
    sensitivity = float(payload.get("sensitivity", DEFAULT_SENSITIVITY))
    edge = _edge_name(payload.get("edge", "dark"))
    shift_pixels = _shift_pixels(payload)
    positions = _position_list(payload.get("positions"))
    STATE.cancel.clear()
    with STATE.lock:
        _remember_job(payload)
        STATE.job = _idle_job()
        STATE.job["running"] = True
        STATE.job["kind"] = "duplicates"
        STATE.job["sensitivity"] = sensitivity
        STATE.job["band_fraction"] = band
        STATE.job["shift_pixels"] = shift_pixels

    def on_progress(current: int, total: int, name: str) -> None:
        with STATE.lock:
            STATE.job["current"] = current
            STATE.job["total"] = total
            STATE.job["name"] = name

    def run() -> None:
        try:
            outcome = find_duplicate_frames(
                input_dir,
                side=side,
                band_fraction=band,
                sensitivity=sensitivity,
                edge=edge,
                shift_pixels=shift_pixels,
                on_progress=on_progress,
                should_cancel=STATE.cancel.is_set,
                start_positions=positions,
            )
            with STATE.lock:
                pause_payload = STATE.pause_request
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["cancelled"] = outcome.cancelled
                STATE.job["total"] = outcome.total
                STATE.job["current"] = outcome.total
                STATE.job["duplicates"] = [item.to_dict() for item in outcome.duplicates]
                STATE.job["failed"] = len(outcome.duplicates)
                STATE.job["pausing"] = False
                paused = bool(outcome.cancelled and pause_payload is not None)
                STATE.job["paused"] = paused
                if paused:
                    STATE.held = {
                        "kind": "duplicates",
                        "payload": dict(STATE.request or payload),
                        "positions": [None if value is None else int(value) for value in outcome.positions],
                    }
                else:
                    STATE.held = None
                STATE.pause_request = None
        except Exception as error:
            with STATE.lock:
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["error"] = str(error)
                STATE.job["pausing"] = False
                if not payload.get("continuing"):
                    STATE.held = None
            STATE.pause_request = None

    threading.Thread(target=run, daemon=True).start()
    return {"ok": True}


def _output_folder(payload: dict) -> Path:
    raw = str(payload.get("output_dir") or "").strip()
    if not raw:
        raise ValueError("Kies een doelmap.")
    folder = Path(raw).expanduser()
    if not folder.is_dir():
        raise ValueError("De doelmap bestaat niet.")
    return folder


def _start_white_bands(payload: dict) -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Er loopt al een verwerking.")
    folder = _output_folder(payload)
    if not list_frames(folder):
        raise ValueError("Er staan geen uitgesneden frames in de doelmap.")
    STATE.cancel.clear()
    with STATE.lock:
        STATE.job = _idle_job()
        STATE.job["running"] = True
        STATE.job["kind"] = "white-band"
        STATE.job["output_dir"] = str(folder)

    def on_progress(current: int, total: int, name: str) -> None:
        with STATE.lock:
            STATE.job["current"] = current
            STATE.job["total"] = total
            STATE.job["name"] = name

    def run() -> None:
        try:
            outcome = find_white_bands(
                folder,
                on_progress=on_progress,
                should_cancel=STATE.cancel.is_set,
            )
            with STATE.lock:
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["cancelled"] = outcome.cancelled
                STATE.job["total"] = outcome.total
                STATE.job["current"] = outcome.total
                STATE.job["white_bands"] = [item.to_dict() for item in outcome.frames]
                STATE.job["failed"] = len(outcome.frames)
                STATE.job["pausing"] = False
                STATE.held = None
                STATE.pause_request = None
        except Exception as error:
            with STATE.lock:
                STATE.job["running"] = False
                STATE.job["done"] = True
                STATE.job["error"] = str(error)
                STATE.job["pausing"] = False
            STATE.pause_request = None

    threading.Thread(target=run, daemon=True).start()
    return {"ok": True}


def _extract_white_bands(payload: dict) -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Wacht tot het zoeken klaar is.")
    folder = _output_folder(payload)
    names = payload.get("names") or []
    if not isinstance(names, list) or not names:
        raise ValueError("Er zijn geen frames met een witte band om te verplaatsen.")
    moved, destination = move_white_bands(folder, [str(name) for name in names])
    if not moved:
        raise ValueError("Die bestanden staan niet meer in de doelmap.")
    remaining = list_frames(folder)
    return {
        "moved": moved,
        "folder": str(destination),
        "images": len(remaining),
    }


def _require_open_folder() -> Path:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Wacht tot de lopende verwerking klaar is.")
        folder = STATE.input_dir
    if folder is None:
        raise ValueError("Open eerst een bronmap.")
    return folder


def _open_frames() -> tuple[Path, list[Path]]:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Wacht tot de lopende verwerking klaar is.")
        folder = STATE.input_dir
        frames = list(STATE.frames)
    if folder is None or not frames:
        raise ValueError("Open eerst een bronmap.")
    return folder, frames


def _replace_open_frames(folder: Path) -> list[Path]:
    frames = list_frames(folder)
    with STATE.lock:
        if STATE.input_dir is not None and STATE.input_dir.resolve() == folder.resolve():
            STATE.token += 1
            STATE.frames = frames
            STATE.cache.clear()
    return frames


def _collect_skipped(payload: dict) -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Wacht tot het uitsnijden klaar is.")
        input_dir = STATE.input_dir
    if input_dir is None:
        raise ValueError("Open eerst een bronmap.")
    output_raw = str(payload.get("output_dir") or "").strip()
    if not output_raw:
        raise ValueError("Kies een doelmap.")
    output_dir = Path(output_raw).expanduser()
    moved = collect_skipped(input_dir, output_dir) if output_dir.is_dir() else []
    frames = _replace_open_frames(input_dir)
    return {"moved": moved, "frames": [path.name for path in frames], "folder": "overgeslagen"}


def _fix_frame(payload: dict) -> dict:
    folder = _require_open_folder()
    name = str(payload.get("name") or "")
    patches = payload.get("patches")
    if not isinstance(patches, list):
        patches = []
    result = apply_fix(folder, name, patches)
    _replace_open_frames(folder)
    result["preview_url"] = f"/api/fixed-preview?name={name}"
    return result


def _restore_fixed() -> dict:
    folder = _require_open_folder()
    result = restore_fixed(folder)
    _replace_open_frames(folder)
    return result


def _restore_damaged() -> dict:
    folder = _require_open_folder()
    result = restore_damaged(folder)
    _replace_open_frames(folder)
    return result


def _fixed_preview(name: str) -> bytes:
    folder = _require_open_folder()
    path = find_frame(folder, name)
    preview, _width, _height = _jpeg_preview(load_frame(path))
    return preview


def _remove_frame(payload: dict) -> dict:
    folder, frames = _open_frames()
    present = {frame.name: index for index, frame in enumerate(frames)}
    requested = payload.get("names")
    names: list[str] = []
    if isinstance(requested, list) and requested:
        for raw in requested:
            name = raw if isinstance(raw, str) else ""
            if name in present and name not in names:
                names.append(name)
        if not names:
            raise ValueError("Die frames staan niet meer in de bronmap.")
        first = present[names[0]]
    else:
        index = int(payload.get("index", -1))
        if index < 0 or index >= len(frames):
            raise ValueError("Er is geen frame in beeld.")
        names = [frames[index].name]
        first = index
    destination = str(payload.get("folder") or "verwijderd")
    target = remove_frame(folder, names[0], destination)
    for name in names[1:]:
        remove_frame(folder, name, destination)
    updated = _replace_open_frames(folder)
    show = min(first, max(0, len(updated) - 1))
    label = names[0] if len(names) == 1 else f"{len(names)} frames"
    verb = "staat" if len(names) == 1 else "staan"
    return {
        "frames": [frame.name for frame in updated],
        "index": show,
        "removed": names[0] if len(names) == 1 else names,
        "moved": names,
        "message": f"{label} {verb} nu in de map {target.parent.name}.",
        "folder": str(target.parent),
    }


def _insert_frame(payload: dict) -> dict:
    index = int(payload.get("index", -1))
    where = str(payload.get("where") or "")
    raw = str(payload.get("path") or "").strip()
    if not raw:
        raise ValueError("Kies een beeld.")
    folder, frames = _open_frames()
    if index < 0 or index >= len(frames):
        raise ValueError("Er is geen frame in beeld.")
    anchor = frames[index].name
    added = insert_frame(folder, [frame.name for frame in frames], index, where, Path(raw))
    updated = _replace_open_frames(folder)
    names = [frame.name for frame in updated]
    if added not in names:
        raise ValueError("Het beeld staat niet in de bronmap.")
    place = "voor" if where == "before" else "na"
    return {
        "frames": names,
        "index": names.index(added),
        "name": added,
        "message": f"{added} staat {place} {anchor}. Het origineel blijft staan.",
    }


def _renumber_frames(payload: dict) -> dict:
    folder, frames = _open_frames()
    prefix = str(payload.get("prefix") or "")
    try:
        start = int(payload.get("start"))
        end = int(payload.get("end"))
    except (TypeError, ValueError) as error:
        raise ValueError("Van en Tot moeten getallen zijn.") from error
    raw_faults = payload.get("faults")
    fault_names = [name for name in raw_faults if isinstance(name, str)] if isinstance(raw_faults, list) else []
    written = renumber_frames(folder, prefix, start, end, fault_names)
    updated = _replace_open_frames(folder)
    names = [frame.name for frame in updated]
    return {
        "frames": names,
        "index": 0,
        "renamed": written,
        "message": f"{len(written)} frames heten nu {written[0]} tot {written[-1]}.",
    }


def _tween_frames(payload: dict) -> dict:
    index = int(payload.get("index", -1))
    count = int(payload.get("count", 1))
    span = int(payload.get("span", 1))
    if count < 1 or count > 4:
        raise ValueError("Kies 1 tot 4 tussenframes.")
    if span < 1 or span > 4:
        raise ValueError("Het bereik is 1 tot 4 frames.")
    folder, frames = _open_frames()
    if index < 0 or index + span >= len(frames):
        raise ValueError("Het bereik loopt voorbij het laatste frame.")
    left_path = frames[index]
    right_path = frames[index + span]
    gap = frames[index + 1:index + span]
    left = to_rgb8(load_frame(left_path))
    right = to_rgb8(load_frame(right_path))
    made = frames_between(left, right, count)
    from PIL import Image

    names = [frame.name for frame in frames]
    cursor = left_path.name
    taken = set(names)
    planned: list[str] = []
    for _ in made:
        new_name = name_between(cursor, right_path.name, ".png", taken)
        planned.append(new_name)
        taken.add(new_name)
        cursor = new_name
    for new_name, image in zip(planned, made, strict=True):
        save_frame(Image.fromarray(image, mode="RGB"), folder / new_name)
    removed = [remove_frame(folder, path.name).name for path in gap]
    written = planned
    updated = _replace_open_frames(folder)
    updated_names = [frame.name for frame in updated]
    word = "1 tussenframe" if len(written) == 1 else f"{len(written)} tussenframes"
    gap_note = ""
    if removed:
        gap_note = " De frames ertussen staan in de map verwijderd."
    return {
        "frames": updated_names,
        "index": updated_names.index(written[0]),
        "names": written,
        "removed": removed,
        "message": (
            f"{word} van {left_path.name} tot {right_path.name}. "
            f"Dit is een schatting van de beweging, opgeslagen als PNG.{gap_note}"
        ),
    }


def _extract_duplicates(payload: dict) -> dict:
    with STATE.lock:
        if STATE.job["running"]:
            raise ValueError("Wacht tot het zoeken klaar is.")
        input_dir = STATE.input_dir
        if input_dir is None:
            raise ValueError("Open eerst een bronmap.")
    names = payload.get("names") or []
    if not isinstance(names, list) or not names:
        raise ValueError("Er zijn geen dubbele opnames om uit de map te halen.")
    moved, destination = move_duplicates(input_dir, [str(name) for name in names])
    if not moved:
        raise ValueError("Die bestanden staan niet meer in de bronmap.")
    frames = list_frames(input_dir)
    with STATE.lock:
        if STATE.input_dir is not None and STATE.input_dir.resolve() == input_dir.resolve():
            STATE.frames = frames
    return {
        "moved": moved,
        "folder": str(destination),
        "frames": [frame.name for frame in frames],
        "count": len(frames),
    }
