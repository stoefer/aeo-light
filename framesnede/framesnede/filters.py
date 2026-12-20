"""Filters op de uitgesneden frames, in de volgorde van de lijst."""

from __future__ import annotations

from PIL import Image, ImageEnhance, ImageFilter, ImageOps

FILTER_IDS = (
    "crop",
    "resize",
    "rotate",
    "flip_h",
    "flip_v",
    "greyscale",
    "brightness",
    "contrast",
    "gamma",
    "saturation",
    "sharpen",
    "blur",
    "denoise",
    "invert",
)


def _number(raw, default: float, low: float, high: float) -> float:
    try:
        value = float(raw)
    except (TypeError, ValueError):
        value = default
    return max(low, min(high, value))


def _whole(raw, default: int, low: int, high: int) -> int:
    return int(round(_number(raw, default, low, high)))


def clean_filters(raw) -> list[dict]:
    """Houd bekende filters over, met begrensde waarden."""

    if not isinstance(raw, list):
        return []
    cleaned: list[dict] = []
    for item in raw:
        if not isinstance(item, dict):
            continue
        kind = str(item.get("id") or "")
        if kind not in FILTER_IDS:
            continue
        entry: dict = {"id": kind}
        if kind == "crop":
            entry["left"] = _whole(item.get("left"), 0, 0, 4000)
            entry["right"] = _whole(item.get("right"), 0, 0, 4000)
            entry["top"] = _whole(item.get("top"), 0, 0, 4000)
            entry["bottom"] = _whole(item.get("bottom"), 0, 0, 4000)
        elif kind == "resize":
            entry["width"] = _whole(item.get("width"), 0, 0, 8000)
            entry["height"] = _whole(item.get("height"), 0, 0, 8000)
        elif kind == "rotate":
            turn = _whole(item.get("value"), 90, 0, 270)
            entry["value"] = turn if turn in (90, 180, 270) else 90
        elif kind in ("brightness", "contrast", "saturation"):
            entry["value"] = _whole(item.get("value"), 0, -100, 100)
        elif kind == "gamma":
            entry["value"] = round(_number(item.get("value"), 1.0, 0.2, 3.0), 2)
        elif kind == "sharpen":
            entry["value"] = round(_number(item.get("value"), 1.0, 0.1, 5.0), 2)
        elif kind == "blur":
            entry["value"] = round(_number(item.get("value"), 1.0, 0.1, 8.0), 2)
        elif kind == "denoise":
            size = _whole(item.get("value"), 3, 3, 7)
            entry["value"] = size if size in (3, 5, 7) else 3
        cleaned.append(entry)
        if len(cleaned) >= 16:
            break
    return cleaned


def _enhance(image: Image.Image, factor: float, kind: str) -> Image.Image:
    if kind == "brightness":
        return ImageEnhance.Brightness(image).enhance(factor)
    if kind == "contrast":
        return ImageEnhance.Contrast(image).enhance(factor)
    return ImageEnhance.Color(image).enhance(factor)


def apply_filters(image: Image.Image, filters: list[dict] | None) -> Image.Image:
    """Pas de filterlijst toe op één uitgesneden frame."""

    if not filters:
        return image
    current = image.convert("RGB")
    for item in filters:
        kind = item.get("id")
        if kind == "crop":
            left = int(item.get("left") or 0)
            right = int(item.get("right") or 0)
            top = int(item.get("top") or 0)
            bottom = int(item.get("bottom") or 0)
            width, height = current.size
            box = (
                min(left, max(0, width - 2)),
                min(top, max(0, height - 2)),
                max(min(left, width - 2) + 2, width - right),
                max(min(top, height - 2) + 2, height - bottom),
            )
            if box[2] > box[0] and box[3] > box[1]:
                current = current.crop(box)
        elif kind == "resize":
            width, height = current.size
            want_w = int(item.get("width") or 0)
            want_h = int(item.get("height") or 0)
            if want_w <= 0 and want_h <= 0:
                continue
            if want_w <= 0:
                want_w = max(2, round(width * want_h / max(1, height)))
            if want_h <= 0:
                want_h = max(2, round(height * want_w / max(1, width)))
            current = current.resize((want_w, want_h), Image.Resampling.LANCZOS)
        elif kind == "rotate":
            turn = int(item.get("value") or 90)
            current = current.rotate(-turn, expand=True)
        elif kind == "flip_h":
            current = ImageOps.mirror(current)
        elif kind == "flip_v":
            current = ImageOps.flip(current)
        elif kind == "greyscale":
            current = ImageOps.grayscale(current).convert("RGB")
        elif kind == "brightness":
            current = _enhance(current, 1.0 + int(item.get("value") or 0) / 100.0, "brightness")
        elif kind == "contrast":
            current = _enhance(current, 1.0 + int(item.get("value") or 0) / 100.0, "contrast")
        elif kind == "saturation":
            current = _enhance(current, 1.0 + int(item.get("value") or 0) / 100.0, "saturation")
        elif kind == "gamma":
            gamma = float(item.get("value") or 1.0)
            if abs(gamma - 1.0) > 0.001:
                table = [max(0, min(255, round((index / 255.0) ** (1.0 / gamma) * 255.0))) for index in range(256)]
                current = current.point(table * 3)
        elif kind == "sharpen":
            amount = float(item.get("value") or 1.0)
            current = current.filter(ImageFilter.UnsharpMask(radius=2, percent=int(amount * 80), threshold=2))
        elif kind == "blur":
            current = current.filter(ImageFilter.GaussianBlur(radius=float(item.get("value") or 1.0)))
        elif kind == "denoise":
            current = current.filter(ImageFilter.MedianFilter(size=int(item.get("value") or 3)))
        elif kind == "invert":
            current = ImageOps.invert(current)
    return current
