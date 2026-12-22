"""Vervang wit en zwart in de uitsnede door het beeld er vlak naast.

De gebruiker tekent een rechthoek over de perforatie of de zwarte rand die
in het beeld valt. Die rechthoek wordt gevuld met een spiegeling van de
strook beeld die eraan grenst, aan de kant van het filmbeeld.
"""

from __future__ import annotations

import numpy as np


def _clean_rect(raw, prefix: str = "") -> dict | None:
    if not isinstance(raw, dict):
        return None
    try:
        left = int(raw[prefix + "left"])
        right = int(raw[prefix + "right"])
        top = int(raw[prefix + "top"])
        bottom = int(raw[prefix + "bottom"])
    except (KeyError, TypeError, ValueError):
        return None
    if right < left:
        left, right = right, left
    if bottom < top:
        top, bottom = bottom, top
    if right - left < 2 or bottom - top < 2:
        return None
    return {
        prefix + "left": left,
        prefix + "right": right,
        prefix + "top": top,
        prefix + "bottom": bottom,
    }


def _spot_range(raw) -> tuple[int, int]:
    try:
        start = int(raw.get("spot_from", 1) or 1)
        end = int(raw.get("spot_to", start) or start)
    except (TypeError, ValueError, AttributeError):
        start, end = 1, 1
    start = max(1, start)
    end = max(1, end)
    if end < start:
        start, end = end, start
    return start, end


def _clean_spots(raw) -> list[dict]:
    if not isinstance(raw, list):
        return []
    spots = []
    for item in raw:
        if len(spots) >= 8:
            break
        rect = _clean_rect(item)
        if rect is not None:
            spots.append(rect)
    return spots


def _feather(raw) -> int:
    try:
        feather = int(raw.get("feather", 0) or 0)
    except (TypeError, ValueError, AttributeError):
        feather = 0
    return max(0, min(400, feather))


def clean_repair(raw) -> dict | None:
    """Houd bruikbare herstelvlakken over, in afstanden tot de ankerhoek."""

    if not isinstance(raw, dict):
        return None
    feather = _feather(raw)
    patches_raw = raw.get("patches")
    if isinstance(patches_raw, list):
        patches = []
        for item in patches_raw:
            if len(patches) >= 4:
                break
            dest = _clean_rect(item)
            if dest is None:
                continue
            patch = dict(dest)
            source = _clean_rect(item, "source_")
            if source is not None:
                patch.update(source)
            patches.append(patch)
        spots = _clean_spots(raw.get("spots"))
        spot_feather = _feather({"feather": raw.get("spot_feather", 0)})
        spot_from, spot_to = _spot_range(raw)
        fill_on = bool(raw.get("fill_perforation", True))
        fills = _fill_sources(raw)
        if not patches and not spots and feather <= 0 and fill_on and not fills:
            return None
        cleaned = {"feather": feather, "patches": patches, "fill_perforation": fill_on}
        if spots:
            cleaned["spots"] = spots
            cleaned["spot_feather"] = spot_feather
            cleaned["spot_from"] = spot_from
            cleaned["spot_to"] = spot_to
        cleaned.update(fills)
        return cleaned
    rect = _clean_rect(raw)
    spots = _clean_spots(raw.get("spots"))
    fill_on = bool(raw.get("fill_perforation", True))
    fills = _fill_sources(raw)
    if rect is None and not spots and fill_on and not fills:
        return None
    if rect is None:
        rect = {"feather": feather, "patches": [], "fill_perforation": fill_on}
        rect.update(fills)
        if spots:
            spot_from, spot_to = _spot_range(raw)
            rect["spots"] = spots
            rect["spot_feather"] = _feather({"feather": raw.get("spot_feather", 0)})
            rect["spot_from"] = spot_from
            rect["spot_to"] = spot_to
        return rect
    if rect is None:
        rect = {"feather": feather, "patches": []}
    else:
        rect["feather"] = feather
    if spots:
        spot_from, spot_to = _spot_range(raw)
        rect["spots"] = spots
        rect["spot_feather"] = _feather({"feather": raw.get("spot_feather", 0)})
        rect["spot_from"] = spot_from
        rect["spot_to"] = spot_to
    rect["fill_perforation"] = fill_on
    rect.update(fills)
    return rect


def _fill_sources(raw) -> dict:
    fills = {}
    if not isinstance(raw, dict):
        return fills
    for side in (
        "left",
        "right",
        "top",
        "bottom",
        "left_top",
        "left_bottom",
        "right_top",
        "right_bottom",
    ):
        rect = _clean_rect(raw.get(f"fill_{side}"))
        if rect is not None:
            fills[f"fill_{side}"] = rect
    return fills


def fill_from_neighbor(
    image: np.ndarray,
    box: tuple[int, int, int, int],
    center: tuple[float, float],
    feather: int = 0,
) -> np.ndarray:
    """Vervang de rechthoek door de strook beeld aan de kant van het midden.

    De strook houdt dezelfde stand. Links blijft links, boven blijft boven.
    box is links, boven, rechts, onder. Rechts en onder zijn exclusief.
    center is het midden van de uitsnede, in dezelfde pixels.
    """

    if image.size == 0:
        return image
    height, width = image.shape[:2]
    left, top, right, bottom = (int(value) for value in box)
    left = max(0, min(width, left))
    right = max(0, min(width, right))
    top = max(0, min(height, top))
    bottom = max(0, min(height, bottom))
    if right - left < 2 or bottom - top < 2:
        return image
    out = image.copy()
    span_x = right - left
    span_y = bottom - top
    mid_x = (left + right) / 2.0
    mid_y = (top + bottom) / 2.0
    toward_x = center[0] - mid_x
    toward_y = center[1] - mid_y
    if abs(toward_x) >= abs(toward_y):
        if toward_x >= 0:
            for offset in range(span_x):
                source = min(width - 1, right + offset)
                out[top:bottom, left + offset] = image[top:bottom, source]
        else:
            for offset in range(span_x):
                source = max(0, left - span_x + offset)
                out[top:bottom, left + offset] = image[top:bottom, source]
    elif toward_y >= 0:
        for offset in range(span_y):
            source = min(height - 1, bottom + offset)
            out[top + offset, left:right] = image[source, left:right]
    else:
        for offset in range(span_y):
            source = max(0, top - span_y + offset)
            out[top + offset, left:right] = image[source, left:right]
    return _soften_edges(image, out, left, top, right, bottom, int(feather))


def fill_from_source(
    image: np.ndarray,
    dest: tuple[int, int, int, int],
    source: tuple[int, int, int, int],
    feather: int = 0,
) -> np.ndarray:
    """Vul het herstelvlak met de gekozen uitsnede, geschaald naar dat vlak."""

    if image.size == 0:
        return image
    height, width = image.shape[:2]
    left, top, right, bottom = (int(value) for value in dest)
    src_left, src_top, src_right, src_bottom = (int(value) for value in source)
    left = max(0, min(width, left))
    right = max(0, min(width, right))
    top = max(0, min(height, top))
    bottom = max(0, min(height, bottom))
    src_left = max(0, min(width, src_left))
    src_right = max(0, min(width, src_right))
    src_top = max(0, min(height, src_top))
    src_bottom = max(0, min(height, src_bottom))
    if right - left < 2 or bottom - top < 2 or src_right - src_left < 1 or src_bottom - src_top < 1:
        return image
    out = image.copy()
    dest_h = bottom - top
    dest_w = right - left
    src_h = src_bottom - src_top
    src_w = src_right - src_left
    rows = src_top + (np.arange(dest_h) * src_h) // dest_h
    cols = src_left + (np.arange(dest_w) * src_w) // dest_w
    rows = np.clip(rows, 0, height - 1)
    cols = np.clip(cols, 0, width - 1)
    out[top:bottom, left:right] = image[rows][:, cols]
    return _soften_edges(image, out, left, top, right, bottom, int(feather))


def _soften_edges(
    original: np.ndarray,
    filled: np.ndarray,
    left: int,
    top: int,
    right: int,
    bottom: int,
    feather: int,
) -> np.ndarray:
    """Laat de rand van het herstel in het oorspronkelijke beeld vervagen."""

    if feather <= 0 or filled.size == 0:
        return filled
    height, width = filled.shape[:2]
    left = max(0, min(width, left))
    right = max(0, min(width, right))
    top = max(0, min(height, top))
    bottom = max(0, min(height, bottom))
    if right - left < 2 or bottom - top < 2:
        return filled
    ys = np.arange(top, bottom)
    xs = np.arange(left, right)
    dist_y = np.minimum(ys - top, bottom - 1 - ys)
    dist_x = np.minimum(xs - left, right - 1 - xs)
    dist = np.minimum(dist_y[:, None], dist_x[None, :])
    amount = np.clip((dist.astype(np.float32) + 0.5) / float(feather), 0.0, 1.0)
    weight = amount * amount * (3.0 - 2.0 * amount)
    if filled.ndim == 3:
        weight = weight[..., None]
    old = original[top:bottom, left:right].astype(np.float32)
    new = filled[top:bottom, left:right].astype(np.float32)
    mixed = np.rint(new * weight + old * (1.0 - weight))
    out = filled.copy()
    out[top:bottom, left:right] = np.clip(mixed, 0, 255).astype(filled.dtype)
    return out


def cover_side_strips(
    image: np.ndarray,
    left_width: int,
    right_width: int,
    feather: int = 0,
) -> np.ndarray:
    """Vul de strook over de perforatie met het beeld er vlak naast."""

    if image.size == 0:
        return image
    height, width = image.shape[:2]
    out = image
    if left_width >= 2 and left_width <= width - 2:
        out = fill_from_neighbor(
            out, (0, 0, int(left_width), height), (width / 2.0, height / 2.0), feather=feather
        )
    if right_width >= 2 and right_width <= width - 2:
        start = width - int(right_width)
        if start >= 2:
            out = fill_from_neighbor(
                out, (start, 0, width, height), (width / 2.0, height / 2.0), feather=feather
            )
    return out


def _hole_box(hole) -> tuple[int, int, int, int, str] | None:
    if not isinstance(hole, dict):
        return None
    side = str(hole.get("side") or "")
    if side not in ("left", "right", "top", "bottom"):
        return None
    try:
        left = int(hole.get("x"))
        top = int(hole.get("y"))
        width = int(hole.get("width"))
        height = int(hole.get("height"))
    except (TypeError, ValueError):
        return None
    if width < 2 or height < 2:
        return None
    return left, top, left + width, top + height, side


def _hole_corner(
    side: str,
    left: int,
    top: int,
    right: int,
    bottom: int,
    mid_x: float,
    mid_y: float,
) -> str:
    """Wijs een gat toe aan links-boven, links-onder, rechts-boven of rechts-onder."""

    center_x = (left + right) / 2.0
    center_y = (top + bottom) / 2.0
    if side in ("left", "right"):
        vertical = "top" if center_y < mid_y else "bottom"
        return f"{side}-{vertical}"
    horizontal = "left" if center_x < mid_x else "right"
    return f"{horizontal}-{side}"


def _same_size_source(
    dest: tuple[int, int, int, int],
    side: str,
    width: int,
    height: int,
) -> tuple[int, int, int, int]:
    left, top, right, bottom = dest
    span_x = right - left
    span_y = bottom - top
    src_left = left
    src_right = left + span_x
    src_top = top
    src_bottom = top + span_y
    if side == "left":
        src_left = right
        src_right = src_left + span_x
    elif side == "right":
        src_right = left
        src_left = src_right - span_x
    elif side == "top":
        src_top = bottom
        src_bottom = src_top + span_y
    else:
        src_bottom = top
        src_top = src_bottom - span_y
    if src_left < 0:
        src_right -= src_left
        src_left = 0
    if src_right > width:
        src_left -= src_right - width
        src_right = width
    if src_top < 0:
        src_bottom -= src_top
        src_top = 0
    if src_bottom > height:
        src_top -= src_bottom - height
        src_bottom = height
    src_left = max(0, src_left)
    src_top = max(0, src_top)
    src_right = min(width, max(src_left + 1, src_right))
    src_bottom = min(height, max(src_top + 1, src_bottom))
    return src_left, src_top, src_right, src_bottom


def cover_holes(
    image: np.ndarray,
    box,
    holes,
    *,
    anchor_x: int,
    anchor_y: int,
    sources: dict | None = None,
    feather: int = 0,
) -> np.ndarray:
    """Vul elk gat met een stuk beeld van ongeveer dezelfde grootte.

    box is de uitsnede in de scan. sources bevat per kant een rechthoek
    in afstanden tot de ankerhoek. Zonder die rechthoek komt het stuk
    vlak naast het gat, even groot als het gat.
    """

    if image.size == 0 or box is None:
        return image
    height, width = image.shape[:2]
    origin_x = int(box.left)
    origin_y = int(box.top)
    out = image
    seen: set[tuple[int, int, int, int, str]] = set()
    for hole in holes or ():
        packed = _hole_box(hole if isinstance(hole, dict) else getattr(hole, "to_dict", lambda: None)())
        if packed is None and hasattr(hole, "x"):
            packed = _hole_box(
                {
                    "x": hole.x,
                    "y": hole.y,
                    "width": hole.w,
                    "height": hole.h,
                    "side": hole.side,
                }
            )
        if packed is None or packed in seen:
            continue
        seen.add(packed)
        hole_left, hole_top, hole_right, hole_bottom, side = packed
        margin_x = max(2, (hole_right - hole_left + 7) // 8)
        margin_y = max(2, (hole_bottom - hole_top + 7) // 8)
        dest_left = max(int(box.left), hole_left - margin_x)
        dest_top = max(int(box.top), hole_top - margin_y)
        dest_right = min(int(box.right), hole_right + margin_x)
        dest_bottom = min(int(box.bottom), hole_bottom + margin_y)
        if dest_right - dest_left < 2 or dest_bottom - dest_top < 2:
            continue
        local_dest = (
            dest_left - origin_x,
            dest_top - origin_y,
            dest_right - origin_x,
            dest_bottom - origin_y,
        )
        manual = None
        if isinstance(sources, dict):
            corner = _hole_corner(
                side,
                hole_left,
                hole_top,
                hole_right,
                hole_bottom,
                (int(box.left) + int(box.right)) / 2.0,
                (int(box.top) + int(box.bottom)) / 2.0,
            )
            manual = sources.get(corner)
            if not isinstance(manual, dict):
                manual = sources.get(side)
        if isinstance(manual, dict):
            source = (
                anchor_x + int(manual["left"]) - origin_x,
                anchor_y + int(manual["top"]) - origin_y,
                anchor_x + int(manual["right"]) - origin_x,
                anchor_y + int(manual["bottom"]) - origin_y,
            )
        else:
            source = _same_size_source(local_dest, side, width, height)
        out = fill_from_source(out, local_dest, source, feather=feather)
    return out


def repair_crop(
    image: np.ndarray,
    repair: dict,
    *,
    anchor_x: int,
    anchor_y: int,
    origin_x: int,
    origin_y: int,
    frame_number: int = 1,
) -> np.ndarray:
    """Pas het herstelvak toe op een uitsnede.

    repair staat in afstanden tot de ankerhoek van de perforatie.
    origin is de linkerbovenhoek van deze uitsnede in de oorspronkelijke scan.
    """

    height, width = image.shape[:2]
    try:
        feather = int(repair.get("feather", 0) or 0)
    except (TypeError, ValueError):
        feather = 0
    feather = max(0, feather)
    patches = repair.get("patches")
    if isinstance(patches, list):
        out = image
        for patch in patches[:4]:
            if not isinstance(patch, dict):
                continue
            left = anchor_x + int(patch["left"]) - origin_x
            right = anchor_x + int(patch["right"]) - origin_x
            top = anchor_y + int(patch["top"]) - origin_y
            bottom = anchor_y + int(patch["bottom"]) - origin_y
            if "source_left" in patch:
                source = (
                    anchor_x + int(patch["source_left"]) - origin_x,
                    anchor_y + int(patch["source_top"]) - origin_y,
                    anchor_x + int(patch["source_right"]) - origin_x,
                    anchor_y + int(patch["source_bottom"]) - origin_y,
                )
                filled = fill_from_source(image, (left, top, right, bottom), source, feather=feather)
            else:
                filled = fill_from_neighbor(
                    image, (left, top, right, bottom), (width / 2.0, height / 2.0), feather=feather
                )
            out = out.copy()
            y0 = max(0, min(height, top))
            y1 = max(0, min(height, bottom))
            x0 = max(0, min(width, left))
            x1 = max(0, min(width, right))
            if y1 > y0 and x1 > x0:
                out[y0:y1, x0:x1] = filled[y0:y1, x0:x1]
        return _fill_spots(
            out,
            repair,
            anchor_x=anchor_x,
            anchor_y=anchor_y,
            origin_x=origin_x,
            origin_y=origin_y,
            frame_number=frame_number,
        )
    left = anchor_x + int(repair["left"]) - origin_x
    right = anchor_x + int(repair["right"]) - origin_x
    top = anchor_y + int(repair["top"]) - origin_y
    bottom = anchor_y + int(repair["bottom"]) - origin_y
    center = (width / 2.0, height / 2.0)
    filled = fill_from_neighbor(
        image, (left, top, right, bottom), center, feather=feather
    )
    return _fill_spots(
        filled,
        repair,
        anchor_x=anchor_x,
        anchor_y=anchor_y,
        origin_x=origin_x,
        origin_y=origin_y,
        frame_number=frame_number,
    )


def _fill_spots(
    image: np.ndarray,
    repair: dict,
    *,
    anchor_x: int,
    anchor_y: int,
    origin_x: int,
    origin_y: int,
    frame_number: int,
) -> np.ndarray:
    """Vul de vrij getekende vlakken, alleen binnen het gekozen framebereik."""

    spots = repair.get("spots")
    if not isinstance(spots, list) or not spots:
        return image
    start, end = _spot_range(repair)
    if frame_number < start or frame_number > end:
        return image
    try:
        feather = int(repair.get("spot_feather", 0) or 0)
    except (TypeError, ValueError):
        feather = 0
    feather = max(0, feather)
    height, width = image.shape[:2]
    out = image
    for spot in spots[:8]:
        if not isinstance(spot, dict):
            continue
        left = anchor_x + int(spot["left"]) - origin_x
        right = anchor_x + int(spot["right"]) - origin_x
        top = anchor_y + int(spot["top"]) - origin_y
        bottom = anchor_y + int(spot["bottom"]) - origin_y
        out = fill_from_neighbor(
            out, (left, top, right, bottom), (width / 2.0, height / 2.0), feather=feather
        )
    return out
