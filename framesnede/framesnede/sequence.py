"""Haal een frame uit de bronmap, of voeg er een tussen twee buren."""

from __future__ import annotations

import shutil
import string
from pathlib import Path

from .images import IMAGE_EXTENSIONS, entry_kind, list_frames, natural_key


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


def renumber_frames(
    folder: Path,
    prefix: str,
    start: int,
    end: int,
    fault_names: list[str] | None = None,
) -> list[str]:
    """Hernoem alle beelden in de map tot een gesloten reeks met dezelfde voortekst."""

    folder = folder.resolve()
    prefix = _renumber_prefix(prefix)
    if start < 0 or end < start:
        raise ValueError("Van en Tot moeten oplopen, en Van is minstens 0.")
    if end > 999999:
        raise ValueError("Tot is te groot.")
    frames = list_frames(folder)
    if not frames:
        raise ValueError("De map heeft geen frames.")
    still = []
    present = {path.name for path in frames}
    for name in fault_names or []:
        if isinstance(name, str) and name in present and name not in still:
            still.append(name)
    if still:
        raise ValueError("Haal eerst de foute frames uit de map.")
    expected = end - start + 1
    if len(frames) != expected:
        raise ValueError(
            f"De map heeft {len(frames)} frames. Van {start} tot {end} zijn dat {expected} nummers."
        )
    width = len(str(end))
    planned: list[tuple[Path, str]] = []
    targets: set[str] = set()
    for offset, path in enumerate(frames):
        number = start + offset
        new_name = f"{prefix}{number:0{width}d}{path.suffix}"
        key = new_name.lower()
        if key in targets:
            raise ValueError("Twee frames zouden dezelfde naam krijgen.")
        targets.add(key)
        planned.append((path, new_name))
    occupied = {path.name.lower() for path in frames}
    for _path, new_name in planned:
        target = folder / new_name
        if target.exists() and new_name.lower() not in occupied:
            raise ValueError(f"De naam {new_name} is al in gebruik.")
    temporary: list[tuple[Path, Path, Path]] = []
    try:
        for index, (path, new_name) in enumerate(planned):
            temp = folder / f".aeo-renumber-{index}{path.suffix}"
            if temp.exists():
                raise ValueError("Hernummeren is niet gelukt.")
            path.rename(temp)
            temporary.append((path, temp, folder / new_name))
        written: list[str] = []
        for _original, temp, target in temporary:
            if target.exists():
                raise ValueError(f"De naam {target.name} is al in gebruik.")
            temp.rename(target)
            written.append(target.name)
    except Exception as error:
        for original, temp, target in temporary:
            if original.exists():
                continue
            if target.exists() and target != original:
                target.rename(original)
            elif temp.exists():
                temp.rename(original)
        if isinstance(error, ValueError):
            raise
        raise ValueError("Hernummeren is niet gelukt.") from error
    return written


def _renumber_prefix(raw: str) -> str:
    prefix = str(raw or "").strip()
    if not prefix or len(prefix) > 12:
        raise ValueError("De voortekst heeft 1 tot 12 tekens.")
    allowed = set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")
    if any(char not in allowed for char in prefix):
        raise ValueError("De voortekst mag letters, cijfers, een streepje of een laag streepje hebben.")
    return prefix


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
