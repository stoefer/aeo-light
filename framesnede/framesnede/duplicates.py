"""Zoek een tweede opname van hetzelfde filmbeeld.

De perforatie staat dan een stuk hoger of lager dan bij de andere frames.
Alleen opeenvolgende bestanden worden vergeleken.
"""

from __future__ import annotations

from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

import numpy as np

from .detect import _luminance, find_perforations
from .images import list_frames, load_frame, to_rgb8

ProgressFn = Callable[[int, int, str], None]
CancelFn = Callable[[], bool]

_SAMPLES = 160
_MATCH = 0.90
_MIN_FRACTION = 0.045
_MAX_FRACTION = 0.45


@dataclass(frozen=True)
class Duplicate:
    name: str
    match: str
    pixels: int
    vertical: bool

    def direction(self) -> str:
        if self.vertical:
            return "lager" if self.pixels > 0 else "hoger"
        return "meer naar rechts" if self.pixels > 0 else "meer naar links"

    def message(self) -> str:
        return (
            f"{self.name}: hetzelfde beeld als {self.match}, "
            f"perforatie {abs(self.pixels)} px {self.direction()} dan de andere frames"
        )

    def to_dict(self) -> dict:
        return {
            "name": self.name,
            "match": self.match,
            "pixels": self.pixels,
            "direction": self.direction(),
            "message": self.message(),
        }


@dataclass(frozen=True)
class DuplicateScan:
    total: int
    cancelled: bool
    duplicates: list[Duplicate]
    positions: tuple = ()

    def to_dict(self) -> dict:
        return {
            "total": self.total,
            "cancelled": self.cancelled,
            "duplicates": [item.to_dict() for item in self.duplicates],
        }


def find_duplicate_frames(
    folder: Path,
    *,
    side: str,
    band_fraction: float = 0.36,
    sensitivity: float = 50,
    edge: str = "dark",
    shift_pixels: int | None = None,
    on_progress: ProgressFn | None = None,
    should_cancel: CancelFn | None = None,
    start_positions: list[int | None] | None = None,
) -> DuplicateScan:
    """Afwijkende tweede opnames, op volgorde van de bestandsnaam.

    shift_pixels is de verschuiving die de gebruiker invult. Leeg zoekt
    elke duidelijke verschuiving. Een getal zoekt ongeveer die afstand.
    """

    frames = list_frames(folder)
    total = len(frames)
    if total < 2:
        return DuplicateScan(total, False, [])
    vertical = side in ("left", "right")
    positions: list[int | None] = list(start_positions or [])
    if len(positions) > total:
        positions = positions[:total]
    span = 0
    if len(positions) >= total:
        image = to_rgb8(load_frame(frames[0]))
        span = int(image.shape[0] if vertical else image.shape[1])
    previous: int | None = None
    for value in reversed(positions):
        if value is not None:
            previous = value
            break
    for index, path in enumerate(frames[len(positions):], start=len(positions) + 1):
        if should_cancel and should_cancel():
            return DuplicateScan(total, True, [], tuple(positions))
        if on_progress:
            on_progress(index, total, path.name)
        image = to_rgb8(load_frame(path))
        height, width = image.shape[:2]
        span = height if vertical else width
        centers = _centers(
            find_perforations(
                image,
                side=side,
                band_fraction=band_fraction,
                sensitivity=sensitivity,
                edge=edge,
            ),
            vertical,
        )
        current = _track(centers, previous, span)
        positions.append(current)
        if current is not None:
            previous = current

    known = [value for value in positions if value is not None]
    if len(known) < 2 or span <= 0:
        return DuplicateScan(total, False, [])
    minimum, maximum = _shift_window(span, shift_pixels)
    median = float(np.median(np.asarray(known, dtype=np.float32)))
    pairs: list[tuple[int, int]] = []
    for index in range(total - 1):
        if should_cancel and should_cancel():
            return DuplicateScan(total, True, [], tuple(positions))
        left = positions[index]
        right = positions[index + 1]
        if left is None or right is None:
            continue
        delta = left - right
        if abs(delta) < minimum or abs(delta) > maximum:
            continue
        first = to_rgb8(load_frame(frames[index]))
        second = to_rgb8(load_frame(frames[index + 1]))
        if _same_picture(first, second, delta, vertical, minimum, maximum):
            pairs.append((index, index + 1))

    chosen = _outliers(pairs, positions, median, minimum)
    duplicates = [
        Duplicate(
            name=frames[index].name,
            match=frames[keeper].name,
            pixels=int(round(positions[index] - median)),
            vertical=vertical,
        )
        for index, keeper in chosen
    ]
    return DuplicateScan(total, False, duplicates)


def move_duplicates(folder: Path, names: list[str]) -> tuple[list[str], Path]:
    """Verhuis de gekozen bestanden naar de map dubbel in de bronmap."""

    folder = folder.resolve()
    destination = folder / "dubbel"
    if destination.exists() and not destination.is_dir():
        raise ValueError("Er staat al een bestand met de naam dubbel in de bronmap.")
    destination.mkdir(exist_ok=True)
    moved: list[str] = []
    for name in names:
        source = _source_file(folder, name)
        if source is None:
            continue
        target = _free_target(destination, source.name)
        source.rename(target)
        moved.append(name)
    return moved, destination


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


def _shift_window(span: int, shift_pixels: int | None) -> tuple[int, int]:
    """Minimale en maximale perforatieverschuiving, in pixels.

    Zonder ingevulde afstand telt elke verschuiving van een klein stuk tot
    minder dan een volgend filmbeeld. Met een getal telt een marge van een
    kwart, minstens 16 pixels. Een gewoon volgend frame blijft erbuiten.
    """

    floor = max(28, int(round(span * _MIN_FRACTION)))
    ceiling = max(floor + 1, int(round(span * _MAX_FRACTION)))
    if shift_pixels is None or int(shift_pixels) <= 0:
        return floor, ceiling
    target = int(shift_pixels)
    tolerance = max(16, int(round(target * 0.25)))
    minimum = max(8, target - tolerance)
    maximum = min(target + tolerance, ceiling)
    if minimum >= maximum:
        return ceiling + 1, ceiling
    return minimum, maximum


def _centers(holes, vertical: bool) -> list[int]:
    if vertical:
        return sorted(hole.y + hole.h // 2 for hole in holes)
    return sorted(hole.x + hole.w // 2 for hole in holes)


def _track(centers: list[int], previous: int | None, span: int) -> int | None:
    if not centers:
        return None
    if previous is None:
        return min(centers, key=lambda value: abs(value - span / 2))
    return min(centers, key=lambda value: abs(value - previous))


def _same_picture(
    first: np.ndarray,
    second: np.ndarray,
    expected_shift: int,
    vertical: bool,
    minimum: int,
    maximum: int,
) -> bool:
    left, step = _signature(first, vertical)
    right, _ = _signature(second, vertical)
    if left.shape != right.shape:
        return False
    correlation, shift = _best_shift(left, right, step, minimum, maximum)
    if correlation < _MATCH:
        return False
    tolerance = max(16, int(round(abs(expected_shift) * 0.25)))
    return abs(expected_shift - shift) <= tolerance


def _signature(rgb: np.ndarray, vertical: bool) -> tuple[np.ndarray, int]:
    gray = _luminance(rgb)
    height, width = gray.shape
    if vertical:
        crop = gray[:, int(width * 0.28) : int(width * 0.72)]
        step = max(1, crop.shape[0] // _SAMPLES)
        across = max(1, crop.shape[1] // 32)
        small = crop[::step, ::across]
    else:
        crop = gray[int(height * 0.28) : int(height * 0.72), :]
        step = max(1, crop.shape[1] // _SAMPLES)
        across = max(1, crop.shape[0] // 32)
        small = crop[::across, ::step].T
    return small.astype(np.float32), step


def _best_shift(
    first: np.ndarray,
    second: np.ndarray,
    step: int,
    minimum: int,
    maximum: int,
) -> tuple[float, int]:
    """Verschuiving van het tweede beeld tegenover het eerste.

    Positief betekent dat de inhoud van het tweede beeld hoger of meer
    naar links zit.
    """

    lower = max(1, int(np.ceil(minimum / step)))
    upper = max(lower, int(maximum / step))
    best = -1.0
    found = 0
    length = first.shape[0]
    for offset in range(-upper, upper + 1):
        if abs(offset) < lower:
            continue
        if offset > 0:
            left = first[offset:]
            right = second[: length - offset]
        else:
            left = first[: length + offset]
            right = second[-offset:]
        if left.shape[0] < length * 0.55:
            continue
        left = left - float(left.mean())
        right = right - float(right.mean())
        denom = float(np.sqrt((left * left).sum() * (right * right).sum()))
        if denom < 1e-6:
            continue
        correlation = float((left * right).sum() / denom)
        if correlation > best:
            best = correlation
            found = offset * step
    return best, found


def _outliers(
    pairs: list[tuple[int, int]],
    positions: list[int | None],
    median: float,
    minimum: int,
) -> list[tuple[int, int]]:
    """Van elke groep blijft de opname die het dichtst bij de rest zit."""

    if not pairs:
        return []
    parent = {index: index for pair in pairs for index in pair}

    def find(index: int) -> int:
        while parent[index] != index:
            parent[index] = parent[parent[index]]
            index = parent[index]
        return index

    for left, right in pairs:
        parent[find(right)] = find(left)
    groups: dict[int, list[int]] = {}
    for index in parent:
        groups.setdefault(find(index), []).append(index)

    chosen: list[tuple[int, int]] = []
    for members in groups.values():
        ranked = sorted(members, key=lambda index: (abs(positions[index] - median), index))
        keeper = ranked[0]
        keeper_distance = abs(positions[keeper] - median)
        for index in ranked[1:]:
            distance = abs(positions[index] - median)
            if distance < minimum or distance - keeper_distance < minimum * 0.5:
                continue
            chosen.append((index, keeper))
    chosen.sort()
    return chosen
