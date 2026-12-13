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


def list_projects() -> list[dict]:
    folder = projects_dir()
    files = [path for path in folder.glob("*.json") if path.is_file()]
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
    return items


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
