"""Kies per frame de rand, de gevoeligheid en de uitsnede."""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np

from .crop import (
    CropBox,
    CropOffsets,
    clamp_box,
    nominal_picture_box,
    opposite_holes,
    separate_picture_from_soundtrack,
    suggest_soundtrack_box,
)
from .detect import Perforation, find_perforations

_SENSITIVITIES = (50, 40, 60, 30, 70, 20, 80)


@dataclass(frozen=True)
class AutoChoice:
    edge: str
    sensitivity: float
    side: str
    holes: list[Perforation]
    box: CropBox
    offsets: CropOffsets
    replace_offsets: bool


def _gray(image: np.ndarray) -> np.ndarray:
    if image.ndim == 2:
        return image.astype(np.float32)
    rgb = image.astype(np.float32)
    return 0.299 * rgb[:, :, 0] + 0.587 * rgb[:, :, 1] + 0.114 * rgb[:, :, 2]


def pale_left_margin(image: np.ndarray) -> int:
    """Breedte van een vlakke lichte filmrand links in de uitsnede, of 0."""

    gray = _gray(image)
    height, width = gray.shape
    if width < 40 or height < 40:
        return 0
    columns = gray.mean(axis=0)
    rim = max(1, int(width * 0.015))
    start = 0
    while start < rim and columns[start] < 90:
        start += 1
    if start >= rim or columns[start] < 90:
        return 0
    level = float(np.median(columns[start : start + max(3, width // 80)]))
    end = start
    for index in range(start, width):
        if columns[index] < 90 or abs(float(columns[index]) - level) > 18:
            break
        end = index + 1
    band_width = end - start
    if band_width < max(8, int(width * 0.02)) or band_width > int(width * 0.22):
        return 0
    band = gray[:, start:end]
    if float(band.std()) > 16:
        return 0
    after = columns[end : min(width, end + max(4, band_width // 4))]
    if after.size == 0 or level - float(after.mean()) < 28:
        return 0
    if float((band.mean(axis=1) >= 80).mean()) < 0.85:
        return 0
    return band_width


def _settings(edge: str, sensitivity: float) -> list[tuple[str, float]]:
    found: list[tuple[str, float]] = []

    def add(name: str, value: float) -> None:
        item = (name, float(value))
        if item not in found:
            found.append(item)

    add(edge, sensitivity)
    add("auto", 50)
    add("auto", sensitivity)
    for value in _SENSITIVITIES:
        add("auto", value)
    return found


def _picture_box(rgb: np.ndarray, perforation: Perforation, holes: list[Perforation], band: float, sensitivity: float, edge: str) -> CropBox:
    height, width = rgb.shape[:2]
    opposite = opposite_holes(
        rgb, perforation, band_fraction=band, sensitivity=sensitivity, edge=edge
    )
    picture = nominal_picture_box(perforation, holes, opposite)
    track = suggest_soundtrack_box(rgb, perforation)
    if perforation.side in ("left", "right"):
        track = CropBox(track.left, picture.top, track.right, picture.bottom)
    else:
        track = CropBox(picture.left, track.top, picture.right, track.bottom)
    return clamp_box(separate_picture_from_soundtrack(picture, track, perforation), width, height)


def _offsets_for(box: CropBox, perforation: Perforation, base: CropOffsets | None) -> CropOffsets:
    return CropOffsets(
        box.left - perforation.anchor_x,
        box.right - perforation.anchor_x,
        box.top - perforation.anchor_y,
        box.bottom - perforation.anchor_y,
        None if base is None else base.sound_left,
        None if base is None else base.sound_right,
    )


def choose_frame(
    rgb: np.ndarray,
    *,
    side: str,
    band: float,
    sensitivity: float,
    edge: str,
    offsets: CropOffsets | None = None,
) -> AutoChoice | None:
    """Zoek de instelling die het gat vindt en de uitsnede zonder filmrand houdt."""

    height, width = rgb.shape[:2]
    best: AutoChoice | None = None
    best_score = -1
    for edge_name, sens in _settings(edge, sensitivity):
        holes = find_perforations(
            rgb, side=side, band_fraction=band, sensitivity=sens, edge=edge_name
        )
        if not holes:
            continue
        perforation = holes[0]
        used_edge = edge_name
        if used_edge == "auto":
            from .detect import resolve_edge

            used_edge = resolve_edge(
                rgb, side=side, band_fraction=band, sensitivity=sens
            )
        # Elk frame krijgt zijn eigen kader. Lijnen van een ander frame
        # kunnen binnen de gaten vallen en toch het verkeerde beeld houden.
        picture = _picture_box(rgb, perforation, holes, band, sens, used_edge)
        box = picture
        replace = True
        crop = rgb[box.top : box.bottom, box.left : box.right]
        margin = pale_left_margin(crop) if crop.size else 1
        score = (0 if margin else 100) + (40 if len(holes) >= 2 else 0)
        if edge_name == edge and abs(sens - sensitivity) < 0.1:
            score += 5
        choice = AutoChoice(
            edge=used_edge,
            sensitivity=sens,
            side=perforation.side,
            holes=holes,
            box=box,
            offsets=_offsets_for(box, perforation, offsets),
            replace_offsets=replace,
        )
        if score > best_score:
            best = choice
            best_score = score
        if len(holes) >= 2 and margin == 0:
            return choice
    return best
