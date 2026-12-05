"""Maak scans na, zodat de registratie exact te controleren is.

Het filmbeeld wordt met dezelfde formule geplaatst als het eerste lijnvoorstel.
Daardoor vallen de beginlijnen op een schoon voorbeeld precies op het kader.
"""

from __future__ import annotations

from pathlib import Path

import numpy as np
from PIL import Image

from .crop import CropBox, nominal_picture_box, nominal_soundtrack_box, offsets_from_box
from .detect import Perforation, _perforation

DEMO_SHIFTS = ((0, 0), (18, -12), (-9, 14), (7, 22), (-16, -6), (11, 4))


def make_scan(
    *,
    width: int = 1400,
    height: int = 960,
    side: str = "left",
    shift: tuple[int, int] = (0, 0),
    noise: float = 0.0,
    border: int = 12,
    hole: int | None = 246,
    rounded: bool = False,
    specks: bool = False,
    edge_mark: bool = False,
    decoy: bool = False,
    soundtrack: bool = False,
    seed: int = 1,
) -> tuple[np.ndarray, dict]:
    across, along = 150, 104
    if side in ("left", "right"):
        perf_w, perf_h = across, along
    elif side in ("top", "bottom"):
        perf_w, perf_h = along, across
    else:
        raise ValueError(side)

    if side == "left":
        origin = (48, (height - perf_h) // 2)
    elif side == "right":
        origin = (width - 48 - perf_w, (height - perf_h) // 2)
    elif side == "top":
        origin = ((width - perf_w) // 2, 36)
    else:
        origin = ((width - perf_w) // 2, height - 36 - perf_h)

    # Het beeld zit vast aan de ankerhoek. Zo blijft de afstand tot de
    # perforatierand bij een verschuiving exact gelijk, ook als het
    # startvoorstel door afronding een pixel zou verspringen.
    base = _perforation(origin[0], origin[1], perf_w, perf_h, side, 1.0)
    base_offsets = offsets_from_box(base, nominal_picture_box(base))
    x = origin[0] + shift[0]
    y = origin[1] + shift[1]
    perf = _perforation(x, y, perf_w, perf_h, side, 1.0)
    picture = CropBox(
        perf.anchor_x + base_offsets.left,
        perf.anchor_y + base_offsets.top,
        perf.anchor_x + base_offsets.right,
        perf.anchor_y + base_offsets.bottom,
    )
    if hole is not None:
        _require_inside(width, height, x, y, perf_w, perf_h, "perforatie")
    _require_inside(width, height, picture.left, picture.top, picture.width, picture.height, "beeld")

    image = np.full((height, width, 3), border, dtype=np.uint8)
    _paint_picture(image, picture)
    if decoy and side == "left":
        # Helder venster in het donkere beeld, binnen de zoekzone, geen perforatie.
        image[picture.top + 40 : picture.top + 150, picture.left + 20 : picture.left + 160] = 235
    if hole is not None:
        _paint_hole(image, x, y, perf_w, perf_h, hole, rounded)
    sound = None
    sound_offsets = None
    if soundtrack:
        base_sound = nominal_soundtrack_box(base, width, height)
        if side in ("left", "right"):
            sound_offsets = (
                base_sound.left - base.anchor_x,
                base_sound.right - base.anchor_x,
            )
            sound_left = perf.anchor_x + sound_offsets[0]
            sound_right = perf.anchor_x + sound_offsets[1]
            _require_inside(width, height, sound_left, 0, sound_right - sound_left, height, "geluid")
            _paint_track(image, sound_left, sound_right, vertical=True, origin=perf.anchor_y)
            # Korte randcode, geen volle geluidsstrook.
            mark_x = max(0, sound_left - 40)
            image[24:78, mark_x : mark_x + 16] = (220, 96, 24)
            sound = (sound_left, sound_right)
        else:
            sound_offsets = (
                base_sound.top - base.anchor_y,
                base_sound.bottom - base.anchor_y,
            )
            sound_top = perf.anchor_y + sound_offsets[0]
            sound_bottom = perf.anchor_y + sound_offsets[1]
            _require_inside(width, height, 0, sound_top, width, sound_bottom - sound_top, "geluid")
            _paint_track(image, sound_top, sound_bottom, vertical=False, origin=perf.anchor_x)
            sound = (sound_top, sound_bottom)
    if edge_mark and hole is not None and y > 40:
        mark_h = max(18, perf_h // 4)
        mark_w = max(12, perf_w // 6)
        image[y - mark_h - 14 : y - 14, x : x + mark_w] = hole
    if specks:
        generator = np.random.default_rng(seed)
        for _ in range(40):
            sx = int(generator.integers(0, width - 2))
            sy = int(generator.integers(0, height - 2))
            # Stof mag de gemeten rand van de perforatie niet raken.
            if x - 6 <= sx <= x + perf_w + 6 and y - 6 <= sy <= y + perf_h + 6:
                continue
            image[sy : sy + 2, sx : sx + 2] = 250
    if noise:
        generator = np.random.default_rng(seed)
        jitter = generator.normal(0.0, noise, image.shape)
        image = np.clip(image.astype(np.float32) + jitter, 0, 255).astype(np.uint8)

    truth = {
        "perf": (x, y, perf_w, perf_h),
        "picture": (picture.left, picture.top, picture.right, picture.bottom),
        "side": side,
        "anchor": (perf.anchor_x, perf.anchor_y),
        "sound": sound,
        "sound_offsets": sound_offsets,
    }
    return image, truth


def write_demo(dest: Path) -> list[Path]:
    dest.mkdir(parents=True, exist_ok=True)
    for old in dest.glob("frame_*.png"):
        old.unlink()
    written: list[Path] = []
    for index, shift in enumerate(DEMO_SHIFTS, start=1):
        image, _ = make_scan(shift=shift, seed=index, specks=True)
        path = dest / f"frame_{index:04d}.png"
        Image.fromarray(image, mode="RGB").save(path)
        written.append(path)
    return written


def _paint_track(
    image: np.ndarray, start: int, end: int, *, vertical: bool, origin: int
) -> None:
    """Gele variabele-oppervlakte-strook, vast aan de ankerpositie."""

    if vertical:
        image[:, start:end] = (196, 150, 28)
        phase = np.arange(image.shape[0]) - origin
        span = 6 + ((end - start) * 0.35 * (0.5 + 0.5 * np.sin(phase / 7.0))).astype(np.int32)
        columns = np.arange(start, end)
        dark = columns[None, :] < start + span[:, None]
        image[:, start:end][dark] = (48, 28, 10)
        return
    image[start:end, :] = (196, 150, 28)
    phase = np.arange(image.shape[1]) - origin
    span = 6 + ((end - start) * 0.35 * (0.5 + 0.5 * np.sin(phase / 7.0))).astype(np.int32)
    rows = np.arange(start, end)
    dark = rows[:, None] < start + span[None, :]
    image[start:end, :][dark] = (48, 28, 10)


def _paint_picture(image: np.ndarray, box) -> None:
    height = box.height
    width = box.width
    grid_y, grid_x = np.mgrid[0:height, 0:width]
    picture = np.zeros((height, width, 3), dtype=np.uint8)
    picture[:, :, 0] = (50 + (grid_x * 3) % 170).astype(np.uint8)
    picture[:, :, 1] = (40 + (grid_y * 5) % 150).astype(np.uint8)
    picture[:, :, 2] = (60 + ((grid_x + grid_y) * 2) % 120).astype(np.uint8)
    picture[:2, :] = 235
    picture[-2:, :] = 235
    picture[:, :2] = 235
    picture[:, -2:] = 235
    picture[10:34, 10:34] = (200, 36, 42)
    image[box.top : box.bottom, box.left : box.right] = picture


def _paint_hole(
    image: np.ndarray, x: int, y: int, w: int, h: int, value: int, rounded: bool
) -> None:
    if not rounded:
        image[y : y + h, x : x + w] = value
        return
    mask = np.zeros((h, w), dtype=np.uint8)
    radius = max(3, int(round(min(w, h) * 0.18)))
    mask[radius : h - radius, :] = 1
    mask[:, radius : w - radius] = 1
    yy, xx = np.ogrid[:h, :w]
    corners = (
        (radius, radius),
        (radius, w - radius - 1),
        (h - radius - 1, radius),
        (h - radius - 1, w - radius - 1),
    )
    for cy, cx in corners:
        mask[(yy - cy) ** 2 + (xx - cx) ** 2 <= radius ** 2] = 1
    image[y : y + h, x : x + w][mask > 0] = value


def _require_inside(
    width: int, height: int, x: int, y: int, w: int, h: int, label: str
) -> None:
    if x < 0 or y < 0 or x + w > width or y + h > height:
        raise ValueError(f"{label} valt buiten het beeld: {(x, y, w, h)} in {width}x{height}")


def perforation_from_truth(truth: dict) -> Perforation:
    x, y, w, h = truth["perf"]
    return _perforation(x, y, w, h, truth["side"], 1.0)
