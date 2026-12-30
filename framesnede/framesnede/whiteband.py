"""Zoek uitgesneden frames met een witte verticale band links."""

from __future__ import annotations

from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

import numpy as np

from .images import list_frames, load_frame, to_rgb8

ProgressFn = Callable[[int, int, str], None]
CancelFn = Callable[[], bool]

FOLDER_NAME = "witte band"
_MIN_LEVEL = 200.0
_MAX_STD = 12.0
_MIN_DROP = 30.0
_MIN_COVER = 0.85
_MIN_FRACTION = 0.02
_MAX_FRACTION = 0.22
_RIM_FRACTION = 0.015


@dataclass(frozen=True)
class WhiteBand:
    name: str
    width: int

    def message(self) -> str:
        return f"{self.name}: witte band links, {self.width} px breed"

    def to_dict(self) -> dict:
        return {"name": self.name, "width": self.width, "message": self.message()}


@dataclass(frozen=True)
class WhiteBandScan:
    total: int
    cancelled: bool
    frames: list[WhiteBand]

    def to_dict(self) -> dict:
        return {
            "total": self.total,
            "cancelled": self.cancelled,
            "frames": [item.to_dict() for item in self.frames],
        }


def _gray(image: np.ndarray) -> np.ndarray:
    if image.ndim == 2:
        return image.astype(np.float32)
    rgb = image.astype(np.float32)
    return 0.299 * rgb[:, :, 0] + 0.587 * rgb[:, :, 1] + 0.114 * rgb[:, :, 2]


def white_left_band(image: np.ndarray) -> int:
    """Breedte van de witte band links, of 0 als die band er niet is."""

    gray = _gray(image)
    height, width = gray.shape
    if width < 40 or height < 40:
        return 0
    columns = gray.mean(axis=0)
    rim = max(1, int(width * _RIM_FRACTION))
    start = 0
    while start < rim and columns[start] < _MIN_LEVEL:
        start += 1
    if start >= rim or columns[start] < _MIN_LEVEL:
        return 0
    level = float(np.median(columns[start : start + max(3, width // 80)]))
    end = start
    for index in range(start, width):
        if columns[index] < _MIN_LEVEL or abs(float(columns[index]) - level) > 22:
            break
        end = index + 1
    band_width = end - start
    if band_width < max(8, int(width * _MIN_FRACTION)) or band_width > int(width * _MAX_FRACTION):
        return 0
    band = gray[:, start:end]
    if float(band.std()) > _MAX_STD:
        return 0
    after = columns[end : min(width, end + max(4, band_width // 4))]
    if after.size == 0 or level - float(after.mean()) < _MIN_DROP:
        return 0
    if float((band.mean(axis=1) >= 185).mean()) < _MIN_COVER:
        return 0
    return band_width


def find_white_bands(
    folder: Path,
    *,
    on_progress: ProgressFn | None = None,
    should_cancel: CancelFn | None = None,
) -> WhiteBandScan:
    frames = list_frames(folder)
    found: list[WhiteBand] = []
    total = len(frames)
    for index, path in enumerate(frames, start=1):
        if should_cancel and should_cancel():
            return WhiteBandScan(total, True, found)
        if on_progress:
            on_progress(index, total, path.name)
        try:
            image = to_rgb8(load_frame(path))
        except (OSError, ValueError):
            continue
        width = white_left_band(image)
        if width:
            found.append(WhiteBand(path.name, width))
    return WhiteBandScan(total, False, found)


def move_white_bands(folder: Path, names: list[str]) -> tuple[list[str], Path]:
    """Verhuis de gekozen frames naar de map witte band in de doelmap."""

    folder = folder.resolve()
    destination = folder / FOLDER_NAME
    if destination.exists() and not destination.is_dir():
        raise ValueError("Er staat al een bestand met de naam witte band in de doelmap.")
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


def _free_target(folder: Path, name: str) -> Path:
    target = folder / name
    if not target.exists():
        return target
    stem = Path(name).stem
    suffix = Path(name).suffix
    number = 2
    while True:
        candidate = folder / f"{stem}-{number}{suffix}"
        if not candidate.exists():
            return candidate
        number += 1
