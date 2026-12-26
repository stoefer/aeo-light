"""Projecten: instellingen en welke bestanden al klaar zijn."""

from __future__ import annotations

import json
import os
import re
from datetime import datetime, timezone
from pathlib import Path

from .images import IMAGE_EXTENSIONS, list_frames

_UNSAFE = re.compile(r'[<>:"/\\|?*\x00-\x1f]')


def projects_dir() -> Path:
    raw = os.environ.get("FRAMESNEDE_PROJECTS", "").strip()
    path = Path(raw).expanduser() if raw else Path.home() / ".framesnede" / "projecten"
    path.mkdir(parents=True, exist_ok=True)
    return path


def set_projects_dir(folder: str) -> Path:
    text = str(folder or "").strip()
    if not text:
        os.environ.pop("FRAMESNEDE_PROJECTS", None)
    else:
        os.environ["FRAMESNEDE_PROJECTS"] = text
    return projects_dir()


def safe_name(name: str) -> str:
    cleaned = _UNSAFE.sub(" ", str(name)).strip().rstrip(".")
    cleaned = re.sub(r"\s+", " ", cleaned)
    return cleaned[:80] or "Project"


def default_project_name(input_dir: str) -> str:
    text = str(input_dir).strip().rstrip("\\/")
    folder = text.replace("\\", "/").rsplit("/", 1)[-1] if text else ""
    return safe_name(folder or "Project")


def project_path(name: str) -> Path:
    return projects_dir() / f"{safe_name(name)}.json"


def image_names(folder: Path) -> list[str]:
    names: list[str] = []
    try:
        with os.scandir(folder) as entries:
            for entry in entries:
                filename = entry.name
                if not filename or filename.startswith("."):
                    continue
                dot = filename.rfind(".")
                if dot <= 0 or filename[dot:].lower() not in IMAGE_EXTENSIONS:
                    continue
                try:
                    if entry.is_file(follow_symlinks=False):
                        names.append(filename)
                except OSError:
                    continue
    except OSError:
        return []
    return names


def finished_names(input_dir: Path, output_dir: Path | None) -> list[str]:
    """Bronbestanden waarvan het uitgesneden beeld in de doelmap staat."""

    if output_dir is None or not output_dir.is_dir() or not input_dir.is_dir():
        return []
    present = set(image_names(output_dir))
    if not present:
        return []
    return [frame.name for frame in list_frames(input_dir) if frame.name in present]


def write_project(payload: dict) -> Path:
    path = project_path(str(payload["name"]))
    _write_json(path, payload)
    output = str(payload.get("output_dir") or "").strip()
    if output:
        folder = Path(output).expanduser()
        if folder.is_dir():
            _write_json(folder / "framesnede-project.json", payload)
    return path


def load_project(name: str) -> dict:
    path = project_path(name)
    if not path.is_file():
        raise ValueError("Dat project bestaat niet.")
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise ValueError("Het projectbestand is niet leesbaar.") from error
    if not isinstance(data, dict):
        raise ValueError("Het projectbestand is niet leesbaar.")
    return data


ORDER_FILE = "volgorde.json"


def _order_path() -> Path:
    return projects_dir() / ORDER_FILE


def _read_order() -> dict:
    path = _order_path()
    if not path.is_file():
        return {"mode": "recent", "names": []}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {"mode": "recent", "names": []}
    if not isinstance(data, dict):
        return {"mode": "recent", "names": []}
    mode = data.get("mode") if data.get("mode") in ("recent", "name", "custom") else "recent"
    names = [safe_name(name) for name in data.get("names") or [] if isinstance(name, str) and name.strip()]
    return {"mode": mode, "names": names}


def save_project_order(mode: str, names: list | None = None) -> dict:
    if mode not in ("recent", "name", "custom"):
        raise ValueError("Kies hoe de projecten gerangschikt worden.")
    clean: list[str] = []
    for name in names or []:
        if not isinstance(name, str) or not name.strip():
            continue
        safe = safe_name(name)
        if safe not in clean:
            clean.append(safe)
    _write_json(_order_path(), {"mode": mode, "names": clean})
    return {"mode": mode, "names": clean}


def create_project(name: str) -> dict:
    if not str(name or "").strip():
        raise ValueError("Geef het project een naam.")
    renamed = safe_name(name)
    path = project_path(renamed)
    if path.exists():
        raise ValueError("Er bestaat al een project met die naam.")
    stored = {
        "version": 1,
        "name": renamed,
        "saved_at": stamp(),
        "input_dir": "",
        "output_dir": "",
        "side": "",
        "offsets": {},
        "completed": [],
        "done": 0,
        "total": 0,
        "remaining": 0,
    }
    write_project(stored)
    return stored


def delete_project(name: str) -> None:
    path = project_path(name)
    if not path.is_file():
        raise ValueError("Dat project bestaat niet.")
    path.unlink()
    sibling = path.with_suffix(".aeo")
    if sibling.is_file():
        sibling.unlink()
    order = _read_order()
    if order["mode"] == "custom":
        save_project_order("custom", [item for item in order["names"] if item != safe_name(name)])


def rename_project(name: str, new_name: str) -> str:
    source = project_path(name)
    if not source.is_file():
        raise ValueError("Dat project bestaat niet.")
    renamed = safe_name(new_name)
    dest = project_path(renamed)
    if dest != source and dest.exists():
        raise ValueError("Er bestaat al een project met die naam.")
    data = load_project(name)
    data["name"] = renamed
    write_project(data)
    if dest != source:
        source.unlink()
        old_aeo = source.with_suffix(".aeo")
        new_aeo = dest.with_suffix(".aeo")
        if old_aeo.is_file() and not new_aeo.exists():
            old_aeo.rename(new_aeo)
    order = _read_order()
    if order["mode"] == "custom":
        save_project_order(
            "custom",
            [renamed if item == safe_name(name) else item for item in order["names"]],
        )
    return renamed


def list_projects() -> list[dict]:
    folder = projects_dir()
    files = [path for path in folder.glob("*.json") if path.is_file() and path.name != ORDER_FILE]
    files.sort(key=lambda path: path.stat().st_mtime, reverse=True)
    items: list[dict] = []
    for path in files:
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        if not isinstance(data, dict):
            continue
        items.append(
            {
                "name": data.get("name") or path.stem,
                "saved_at": data.get("saved_at"),
                "done": int(data.get("done") or 0),
                "remaining": data.get("remaining"),
                "total": data.get("total"),
                "input_dir": data.get("input_dir") or "",
                "output_dir": data.get("output_dir") or "",
            }
        )
    order = _read_order()
    if order["mode"] == "name":
        items.sort(key=lambda item: str(item["name"]).lower())
    elif order["mode"] == "custom":
        rank = {name: index for index, name in enumerate(order["names"])}
        items.sort(key=lambda item: (rank.get(safe_name(str(item["name"])), len(rank)), str(item["name"]).lower()))
    return items


def clean_aeo_settings(raw) -> str:
    """AEO-Light-instellingen die bij dit project horen."""

    text = str(raw or "")
    if not text.startswith("AEO-Light Project Settings"):
        return ""
    if len(text) > 2_000_000 or "\x00" in text:
        return ""
    return text


def clean_aeo_project(raw) -> str:
    """Pad van het AEO-Light-project, of leeg als het geen pad is."""

    text = str(raw or "").strip()
    if not text or len(text) > 1024 or "\n" in text or "\r" in text:
        return ""
    return text


def stamp() -> str:
    return datetime.now(timezone.utc).isoformat()


def _write_json(path: Path, payload: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(
        json.dumps(payload, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    temporary.replace(path)
