"""Watermerk op de uitsnede: tekst, een logo, of allebei."""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw

from .imprint import PLACES, _ANCHOR, _AXIS, _MARGIN, _clamp, _color, _font, _point, _rgb

_LOGO_MAX = 0.45


def clean_watermark(raw) -> dict | None:
    """Houd een bruikbaar watermerk over. Leeg betekent geen watermerk."""

    if not isinstance(raw, dict):
        return None
    text = str(raw.get("text") or "").replace("\r", " ").replace("\n", " ").strip()[:80]
    logo = str(raw.get("logo") or "").strip()
    if logo and not Path(logo).is_file():
        logo = ""
    if not text and not logo:
        return None
    place = str(raw.get("place") or "bottom-right")
    if place not in PLACES:
        place = "bottom-right"
    return {
        "text": text,
        "logo": logo,
        "place": place,
        "shift": _clamp(raw.get("shift"), -4000, 4000, 0),
        "transparency": _clamp(raw.get("transparency"), 0, 100, 40),
        "color": _color(raw.get("color") or "#ffffff"),
        "size": _clamp(raw.get("size"), 8, 400, 28),
        "logo_size": _clamp(raw.get("logo_size"), 8, 800, 80),
    }


def apply_watermark(image: Image.Image, watermark: dict | None) -> Image.Image:
    """Zet het watermerk op dit uitgesneden frame."""

    mark = clean_watermark(watermark) if not _ready(watermark) else watermark
    if mark is None or mark["transparency"] >= 100:
        return image
    layer = Image.new("RGBA", image.size, (0, 0, 0, 0))
    width, height = image.size
    alpha = round((100 - mark["transparency"]) * 255 / 100)
    if mark["logo"]:
        _paste_logo(layer, mark, width, height, alpha)
    if mark["text"]:
        draw = ImageDraw.Draw(layer)
        red, green, blue = _rgb(mark["color"])
        draw.text(
            _point(width, height, mark["place"], mark["shift"]),
            mark["text"],
            font=_font(mark["size"]),
            fill=(red, green, blue, alpha),
            anchor=_ANCHOR[mark["place"]],
        )
    merged = Image.alpha_composite(image.convert("RGBA"), layer)
    if image.mode == "RGBA":
        return merged
    return merged.convert("RGB")


def _ready(watermark) -> bool:
    return isinstance(watermark, dict) and "place" in watermark and "transparency" in watermark


def _paste_logo(layer: Image.Image, mark: dict, width: int, height: int, alpha: int) -> None:
    try:
        logo = Image.open(mark["logo"]).convert("RGBA")
    except OSError:
        return
    limit = max(8, min(mark["logo_size"], int(min(width, height) * _LOGO_MAX) or mark["logo_size"]))
    logo.thumbnail((limit, limit), Image.Resampling.LANCZOS)
    if logo.width < 1 or logo.height < 1:
        return
    faded = logo.copy()
    faded.putalpha(faded.getchannel("A").point(lambda value: value * alpha // 255))
    x, y = _logo_origin(width, height, mark["place"], mark["shift"], faded.width, faded.height)
    layer.alpha_composite(faded, (x, y))


def _logo_origin(width: int, height: int, place: str, shift: int, logo_w: int, logo_h: int) -> tuple[int, int]:
    horizontal, vertical = _AXIS[place]
    if horizontal == "left":
        x = _MARGIN
    elif horizontal == "right":
        x = width - _MARGIN - logo_w
    else:
        x = (width - logo_w) // 2
    if vertical == "top":
        y = _MARGIN + shift
    elif vertical == "bottom":
        y = height - _MARGIN - logo_h + shift
    else:
        y = (height - logo_h) // 2 + shift
    return max(0, x), max(0, y)
