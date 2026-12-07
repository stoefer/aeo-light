"""Beelden lezen en schrijven zonder het bronformaat onnodig te verlagen."""

from __future__ import annotations

import re
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".tif", ".tiff", ".bmp", ".webp"}
_NATURAL = re.compile(r"(\d+)")


def natural_key(name: str) -> list[tuple]:
    key: list[tuple] = []
    for part in _NATURAL.split(name):
        if part.isdigit():
            key.append((0, int(part)))
        else:
            key.append((1, part.lower()))
    return key


def entry_kind(path: Path) -> str:
    """Map, beeld, of overslaan als Windows de toegang weigert."""

    try:
        if path.name.startswith("."):
            return "skip"
        if path.is_dir():
            return "dir"
        if path.is_file() and path.suffix.lower() in IMAGE_EXTENSIONS:
            return "image"
    except OSError:
        return "skip"
    return "skip"


def list_frames(folder: Path) -> list[Path]:
    try:
        entries = list(folder.iterdir())
    except OSError as error:
        raise ValueError("Geen toegang tot die map.") from error
    frames = [path for path in entries if entry_kind(path) == "image"]
    frames.sort(key=lambda path: natural_key(path.name))
    return frames


def load_frame(path: Path) -> Image.Image:
    with Image.open(path) as image:
        image.load()
        return ImageOps.exif_transpose(image)


def to_rgb8(image: Image.Image) -> np.ndarray:
    """8-bit RGB, alleen voor de meting. Het opgeslagen kader blijft het origineel."""

    if image.mode == "I;16":
        values = np.asarray(image, dtype=np.uint16)
        gray = (values >> 8).astype(np.uint8)
        return np.ascontiguousarray(np.stack([gray, gray, gray], axis=-1))
    if image.mode == "I;16B":
        values = np.asarray(image, dtype=np.uint16)
        gray = (values >> 8).astype(np.uint8)
        return np.ascontiguousarray(np.stack([gray, gray, gray], axis=-1))

    converted = image.convert("RGB")
    array = np.asarray(converted)
    if array.dtype == np.uint16:
        array = (array >> 8).astype(np.uint8)
    elif array.dtype != np.uint8:
        maximum = float(array.max()) if array.size else 1.0
        if maximum <= 1.0:
            array = np.clip(array * 255.0, 0, 255).astype(np.uint8)
        else:
            array = np.clip(array, 0, 255).astype(np.uint8)
    return np.ascontiguousarray(array[:, :, :3])


def save_frame(image: Image.Image, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    suffix = path.suffix.lower()
    if suffix in {".jpg", ".jpeg"}:
        prepared = image
        if prepared.mode not in ("RGB", "L"):
            prepared = prepared.convert("RGB")
        prepared.save(path, quality=95, subsampling=0)
        return
    if suffix == ".png":
        image.save(path, compress_level=3)
        return
    if suffix in {".tif", ".tiff"}:
        image.save(path, compression="tiff_lzw")
        return
    image.save(path)
