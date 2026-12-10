"""Tekst op de uitsnede. Hoogstens negen teksten tegelijk."""

from __future__ import annotations

import re
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

PLACES = (
    "top-left",
    "top-center",
    "top-right",
    "middle-left",
    "middle-center",
    "middle-right",
    "bottom-left",
    "bottom-center",
    "bottom-right",
)

_ANCHOR = {
    "top-left": "lt",
    "top-center": "mt",
    "top-right": "rt",
    "middle-left": "lm",
    "middle-center": "mm",
    "middle-right": "rm",
    "bottom-left": "lb",
    "bottom-center": "mb",
    "bottom-right": "rb",
}

# Horizontaal, verticaal. Het ankerpunt van de tekst valt op die plek.
_AXIS = {
    "top-left": ("left", "top"),
    "top-center": ("center", "top"),
    "top-right": ("right", "top"),
    "middle-left": ("left", "middle"),
    "middle-center": ("center", "middle"),
    "middle-right": ("right", "middle"),
    "bottom-left": ("left", "bottom"),
    "bottom-center": ("center", "bottom"),
    "bottom-right": ("right", "bottom"),
}

_MARGIN = 12
_COLOR = re.compile(r"^#([0-9a-f]{6})$")
_SHORT_COLOR = re.compile(r"^#([0-9a-f]{3})$")
_FONT_CANDIDATES = (
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "C:/Windows/Fonts/arial.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
)


def clean_imprints(raw) -> list[dict]:
    """Houd hoogstens negen ingevulde teksten over, met geldige waarden."""

    if not isinstance(raw, list):
        return []
    cleaned: list[dict] = []
    for item in raw:
        if not isinstance(item, dict) or len(cleaned) == 9:
            if len(cleaned) == 9:
                break
            continue
        text = str(item.get("text") or "").replace("\r", " ").replace("\n", " ").strip()
        if not text:
            continue
        place = str(item.get("place") or "bottom-center")
        if place not in _ANCHOR:
            place = "bottom-center"
        start = _clamp(item.get("start"), 1, 1_000_000, 1)
        end = _clamp(item.get("end"), 1, 1_000_000, 1_000_000)
        if end < start:
            start, end = end, start
        cleaned.append(
            {
                "text": text[:80],
                "place": place,
                "shift": _clamp(item.get("shift"), -4000, 4000, 0),
                "start": start,
                "end": end,
                "transparency": _clamp(item.get("transparency"), 0, 100, 0),
                "color": _color(item.get("color")),
                "size": _clamp(item.get("size"), 8, 400, 36),
            }
        )
    return cleaned


def apply_imprints(image: Image.Image, imprints: list[dict], frame_number: int) -> Image.Image:
    """Brand de teksten in dit frame. Buiten het bereik blijft het beeld gelijk."""

    active = [
        item
        for item in imprints
        if item["start"] <= frame_number <= item["end"] and item["transparency"] < 100
    ]
    if not active:
        return image
    layer = Image.new("RGBA", image.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    width, height = image.size
    for item in active:
        font = _font(item["size"])
        alpha = round((100 - item["transparency"]) * 255 / 100)
        red, green, blue = _rgb(item["color"])
        draw.text(
            _point(width, height, item["place"], item["shift"]),
            item["text"],
            font=font,
            fill=(red, green, blue, alpha),
            anchor=_ANCHOR[item["place"]],
        )
    merged = Image.alpha_composite(image.convert("RGBA"), layer)
    if image.mode == "RGBA":
        return merged
    return merged.convert("RGB")


def _point(width: int, height: int, place: str, shift: int) -> tuple[int, int]:
    horizontal, vertical = _AXIS[place]
    if horizontal == "left":
        x = _MARGIN
    elif horizontal == "right":
        x = width - _MARGIN
    else:
        x = width // 2
    if vertical == "top":
        y = _MARGIN + shift
    elif vertical == "bottom":
        y = height - _MARGIN + shift
    else:
        y = height // 2 + shift
    return x, y


def _clamp(value, low: int, high: int, default: int) -> int:
    try:
        number = int(value)
    except (TypeError, ValueError):
        return default
    return max(low, min(high, number))


def _color(value) -> str:
    text = str(value or "").strip().lower()
    match = _COLOR.fullmatch(text)
    if match:
        return text
    short = _SHORT_COLOR.fullmatch(text)
    if short:
        return "#" + "".join(character * 2 for character in short.group(1))
    return "#ffffff"


def _rgb(color: str) -> tuple[int, int, int]:
    return int(color[1:3], 16), int(color[3:5], 16), int(color[5:7], 16)


@lru_cache(maxsize=1)
def _font_file() -> str:
    for candidate in _FONT_CANDIDATES:
        if Path(candidate).is_file():
            return candidate
    return ""


@lru_cache(maxsize=32)
def _font(size: int):
    path = _font_file()
    if path:
        return ImageFont.truetype(path, size)
    return ImageFont.load_default(size)
