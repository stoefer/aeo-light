"""Haal een frame uit de bronmap, of voeg er een tussen twee buren."""

from __future__ import annotations

import shutil
import string
from pathlib import Path

from .images import IMAGE_EXTENSIONS, entry_kind, natural_key


def name_between(
    before: str | None,
    after: str | None,
    suffix: str,
    taken: set[str],
) -> str:
    """Een bestandsnaam die in de natuurlijke volgorde strikt tussen de buren valt."""

    suffix = suffix.lower()
    if suffix not in IMAGE_EXTENSIONS:
        suffix = ".png"
    blocked = {name.lower() for name in taken}
    for stem in _candidate_stems(before, after):
        candidate = f"{stem}{suffix}"
        if candidate.lower() in blocked:
            continue
        key = natural_key(candidate)
        if before is not None and not natural_key(before) < key:
            continue
        if after is not None and not key < natural_key(after):
            continue
        return candidate
    raise ValueError("Geen vrije naam tussen deze frames. Hernoem de buren en probeer opnieuw.")


def insertion_name(names: list[str], index: int, where: str, suffix: str) -> str:
    if where not in ("before", "after"):
        raise ValueError("Kies ervoor of erna.")
    if index < 0 or index >= len(names):
        raise ValueError("Er is geen frame in beeld.")
    if where == "before":
        before = names[index - 1] if index else None
        after = names[index]
    else:
        before = names[index]
        after = names[index + 1] if index + 1 < len(names) else None
    return name_between(before, after, suffix, set(names))


def remove_frame(folder: Path, name: str, destination_name: str = "verwijderd") -> Path:
    """Verhuis één beeld naar een map in de bronmap. Het bestand blijft staan."""

    folder = folder.resolve()
    source = _source_file(folder, name)
    if source is None:
        raise ValueError("Dat frame staat niet meer in de bronmap.")
    folder_name = _folder_name(destination_name)
    destination = folder / folder_name
    if destination.exists() and not destination.is_dir():
        raise ValueError(f"Er staat al een bestand met de naam {folder_name} in de bronmap.")
    destination.mkdir(exist_ok=True)
    target = _free_target(destination, source.name)
    source.rename(target)
    return target


def insert_frame(folder: Path, names: list[str], index: int, where: str, source: Path) -> str:
    """Kopieer een beeld tot vlak voor of na het frame op index. Het origineel blijft staan."""

    folder = folder.resolve()
    source = source.expanduser().resolve()
    if not source.is_file() or entry_kind(source) != "image":
        raise ValueError("Kies een beeld: JPG, PNG, TIFF, BMP of WebP.")
    new_name = insertion_name(names, index, where, source.suffix)
    target = folder / new_name
    if target.exists():
        raise ValueError("Die naam is intussen in gebruik.")
    try:
        if source.parent in {folder / "verwijderd", folder / "Foute frames", folder / "overgeslagen"}:
            source.rename(target)
        else:
            shutil.copy2(source, target)
    except OSError as error:
        raise ValueError("Het beeld kon niet in de bronmap gezet worden.") from error
    return new_name


def _candidate_stems(before: str | None, after: str | None) -> list[str]:
    stems: list[str] = []
    if before:
        stems.append(Path(before).stem)
    if after:
        stems.append(Path(after).stem)
    found: list[str] = []
    seen: set[str] = set()

    def add(stem: str) -> None:
        if stem and stem not in seen and not stem.startswith("."):
            seen.add(stem)
            found.append(stem)

    alphabet = string.ascii_lowercase
    for stem in stems:
        for length in range(1, 8):
            add(stem + ("a" * length))
            add(stem + ("z" * length))
        for letter in alphabet:
            add(stem + letter)
        for number in range(1, 40):
            add(f"{stem}-{number}")
            add(f"{stem}_{number}")
            add(f"{stem}~{number}")
            add(f"{stem}.{number}")
        for extra in (".", "-", "_", "~", "0"):
            for place in range(len(stem) + 1):
                add(stem[:place] + extra + stem[place:])
    if after and before is None:
        stem = Path(after).stem
        digits = _trailing_number(stem)
        if digits is not None:
            prefix, number, width = digits
            for value in range(number - 1, max(-1, number - 40), -1):
                add(f"{prefix}{value:0{width}d}")
        add("0" + stem)
        for number in range(0, 10):
            add(f"{number:04d}")
    if before and after is None:
        stem = Path(before).stem
        digits = _trailing_number(stem)
        if digits is not None:
            prefix, number, width = digits
            for value in range(number + 1, number + 40):
                add(f"{prefix}{value:0{width}d}")
    return found


def _trailing_number(stem: str) -> tuple[str, int, int] | None:
    end = len(stem)
    while end > 0 and stem[end - 1].isdigit():
        end -= 1
    if end == len(stem):
        return None
    raw = stem[end:]
    return stem[:end], int(raw), len(raw)


def _folder_name(raw: str) -> str:
    name = str(raw or "verwijderd").strip()
    if not name or name in {".", ".."} or any(mark in name for mark in "/\\") or name.startswith("."):
        raise ValueError("Die mapnaam kan niet.")
    return name


def _source_file(folder: Path, name: str) -> Path | None:
    if not name or Path(name).name != name:
        return None
    source = (folder / name).resolve()
    if source.parent != folder or not source.is_file():
        return None
    return source


def _free_target(destination: Path, name: str) -> Path:
    target = destination / name
    if not target.exists():
        return target
    path = Path(name)
    number = 2
    while True:
        candidate = destination / f"{path.stem}-{number}{path.suffix}"
        if not candidate.exists():
            return candidate
        number += 1
