"""Herstel een beschadigd frame met een stuk van het vorige of volgende frame."""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image

from .images import list_frames, load_frame, natural_key, save_frame

FIXED_FOLDER = "fixed frames"
DAMAGED_FOLDER = "Beschadigde frames"
_SIDECAR = "herstel.json"


def _safe_name(name: str) -> str:
    if not name or Path(name).name != name:
        raise ValueError("Die framenaam is niet bruikbaar.")
    return name


def _folder_file(folder: Path, name: str) -> Path | None:
    path = folder / name
    return path if path.is_file() else None


def find_frame(input_dir: Path, name: str) -> Path:
    """Zoek het frame in de bronmap, bij de herstelde frames, of bij de beschadigde frames."""

    name = _safe_name(name)
    for folder in (input_dir, input_dir / FIXED_FOLDER, input_dir / DAMAGED_FOLDER):
        found = _folder_file(folder, name)
        if found is not None:
            return found
    raise ValueError(f"{name} is niet gevonden.")


def _sidecar_path(input_dir: Path) -> Path:
    return input_dir / FIXED_FOLDER / _SIDECAR


def load_patches(input_dir: Path) -> dict:
    path = _sidecar_path(input_dir)
    if not path.is_file():
        return {}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return data if isinstance(data, dict) else {}


def save_patches(input_dir: Path, data: dict) -> None:
    folder = input_dir / FIXED_FOLDER
    folder.mkdir(exist_ok=True)
    _sidecar_path(input_dir).write_text(json.dumps(data, indent=2), encoding="utf-8")


def clean_patch(raw) -> dict | None:
    if not isinstance(raw, dict):
        return None
    neighbor = str(raw.get("neighbor") or "")
    if not neighbor or Path(neighbor).name != neighbor:
        return None
    try:
        left = int(raw["left"])
        top = int(raw["top"])
        right = int(raw["right"])
        bottom = int(raw["bottom"])
    except (KeyError, TypeError, ValueError):
        return None
    if right < left:
        left, right = right, left
    if bottom < top:
        top, bottom = bottom, top
    if right - left < 2 or bottom - top < 2:
        return None
    return {"neighbor": neighbor, "left": left, "top": top, "right": right, "bottom": bottom}


def paste_patch(base: Image.Image, donor: Image.Image, patch: dict) -> Image.Image:
    """Kopieer hetzelfde vlak van het donorframe naar het beschadigde frame."""

    if donor.size != base.size:
        raise ValueError("Het vorige of volgende frame heeft een andere afmeting.")
    left = max(0, min(base.width, patch["left"]))
    top = max(0, min(base.height, patch["top"]))
    right = max(0, min(base.width, patch["right"]))
    bottom = max(0, min(base.height, patch["bottom"]))
    if right - left < 2 or bottom - top < 2:
        raise ValueError("Teken een groter vlak om te kopiëren.")
    piece = donor.crop((left, top, right, bottom))
    out = base.copy()
    out.paste(piece, (left, top))
    return out


def apply_fix(input_dir: Path, name: str, patches: list) -> dict:
    """Pas de kopieën toe, bewaar het herstel, en zet het origineel apart."""

    input_dir = input_dir.resolve()
    name = _safe_name(name)
    cleaned = []
    for item in patches or []:
        patch = clean_patch(item)
        if patch is not None:
            cleaned.append(patch)
    if not cleaned:
        raise ValueError("Er is nog geen vlak gekopieerd.")
    damaged = input_dir / DAMAGED_FOLDER / name
    source = input_dir / name
    original_path = damaged if damaged.is_file() else source
    if not original_path.is_file():
        raise ValueError(f"{name} is niet gevonden.")
    image = load_frame(original_path)
    for patch in cleaned:
        donor = load_frame(find_frame(input_dir, patch["neighbor"]))
        image = paste_patch(image, donor, patch)
    fixed_dir = input_dir / FIXED_FOLDER
    fixed_dir.mkdir(exist_ok=True)
    save_frame(image, fixed_dir / name)
    if source.is_file():
        damaged.parent.mkdir(exist_ok=True)
        if damaged.exists():
            damaged.unlink()
        source.rename(damaged)
    stored = load_patches(input_dir)
    stored[name] = cleaned
    save_patches(input_dir, stored)
    frames = list_frames(input_dir)
    return {
        "name": name,
        "frames": [frame.name for frame in frames],
        "fixed": fixed_names(input_dir),
        "damaged": damaged_names(input_dir),
        "order": sequence_names(input_dir),
        "message": f"{name} staat hersteld in de map {FIXED_FOLDER}. Het origineel staat in {DAMAGED_FOLDER}.",
    }


def fixed_names(input_dir: Path) -> list[str]:
    folder = input_dir / FIXED_FOLDER
    if not folder.is_dir():
        return []
    return [path.name for path in list_frames(folder)]


def damaged_names(input_dir: Path) -> list[str]:
    folder = input_dir / DAMAGED_FOLDER
    if not folder.is_dir():
        return []
    return [path.name for path in list_frames(folder)]


def sequence_names(input_dir: Path) -> list[str]:
    """Alle framnamen in de bronmap, fixed frames en Beschadigde frames, in scanvolgorde."""

    names = {path.name for path in list_frames(input_dir)}
    names.update(fixed_names(input_dir))
    names.update(damaged_names(input_dir))
    return sorted(names, key=natural_key)


def restored_for_crop(input_dir: Path) -> list[str]:
    """Zet de goedgekeurde herstelde frames terug, zodat ze uitgesneden kunnen worden."""

    input_dir = input_dir.resolve()
    names = fixed_names(input_dir)
    if not names:
        raise ValueError("Er zijn geen herstelde frames om uit te snijden.")
    restore_fixed(input_dir)
    return names


def restore_fixed(input_dir: Path) -> dict:
    """Zet de herstelde frames terug bij de andere filmframes."""

    input_dir = input_dir.resolve()
    moved = []
    for name in fixed_names(input_dir):
        target = input_dir / name
        if target.exists():
            continue
        (input_dir / FIXED_FOLDER / name).rename(target)
        moved.append(name)
    frames = list_frames(input_dir)
    return {
        "frames": [frame.name for frame in frames],
        "moved": moved,
        "fixed": fixed_names(input_dir),
        "damaged": damaged_names(input_dir),
        "order": sequence_names(input_dir),
        "message": f"{len(moved)} herstelde frames staan terug bij de filmframes.",
    }


def restore_damaged(input_dir: Path) -> dict:
    """Zet de oude beschadigde frames terug. Een al teruggezet herstel gaat weer naar fixed frames."""

    input_dir = input_dir.resolve()
    moved = []
    fixed_dir = input_dir / FIXED_FOLDER
    for name in damaged_names(input_dir):
        target = input_dir / name
        if target.is_file():
            fixed_dir.mkdir(exist_ok=True)
            back = fixed_dir / name
            if back.exists():
                back.unlink()
            target.rename(back)
        (input_dir / DAMAGED_FOLDER / name).rename(input_dir / name)
        moved.append(name)
    frames = list_frames(input_dir)
    return {
        "frames": [frame.name for frame in frames],
        "moved": moved,
        "fixed": fixed_names(input_dir),
        "damaged": damaged_names(input_dir),
        "order": sequence_names(input_dir),
        "message": f"{len(moved)} oude frames staan terug bij de filmframes.",
    }
