"""Zoek een lichte perforatie in een donkere rand.

Dit eerste model is bewust eng: een helder, bijna rechthoekig gat in een
zwarte rand langs de beeldrand. Andere kleuren en transparante randen horen
hier niet bij; die vragen een eigen meting.
"""

from __future__ import annotations

from dataclasses import dataclass

import cv2
import numpy as np

SIDES = ("left", "right", "top", "bottom")
MAX_EDGE = 1600
_TARGET_ASPECT = 1.829 / 1.270
DEFAULT_SENSITIVITY = 50
DEFAULT_BAND = 0.36


@dataclass(frozen=True)
class Perforation:
    x: int
    y: int
    w: int
    h: int
    side: str
    confidence: float
    anchor_x: int
    anchor_y: int
    anchor: str

    def to_dict(self) -> dict:
        return {
            "x": self.x,
            "y": self.y,
            "width": self.w,
            "height": self.h,
            "side": self.side,
            "confidence": round(float(self.confidence), 3),
            "anchor_x": self.anchor_x,
            "anchor_y": self.anchor_y,
            "anchor": self.anchor,
        }


@dataclass
class _Hit:
    x: int
    y: int
    w: int
    h: int
    side: str
    score: float
    confidence: float


def dark_limits(sensitivity: float) -> tuple[float, float]:
    """Hoe helder de rand nog mag zijn om als zwart te tellen.

    De beginwaarde 50 houdt de huidige grenzen: 58 voor de zoekzone en 78
    rond het gat. Lager eist een donkerdere rand, hoger laat een lichtere
    rand nog toe.
    """

    shift = float(np.clip(sensitivity, 0, 100)) - DEFAULT_SENSITIVITY
    return 58.0 + shift * 0.8, 78.0 + shift * 0.8


def find_perforation(
    rgb: np.ndarray,
    side: str = "auto",
    band_fraction: float = DEFAULT_BAND,
    sensitivity: float = DEFAULT_SENSITIVITY,
) -> Perforation | None:
    """Geef de perforatie terug die als anker dient, of None."""

    holes = find_perforations(
        rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity
    )
    return holes[0] if holes else None


def find_perforations(
    rgb: np.ndarray,
    side: str = "auto",
    band_fraction: float = DEFAULT_BAND,
    sensitivity: float = DEFAULT_SENSITIVITY,
) -> list[Perforation]:
    """Alle gaten aan de gekozen kant.

    Het eerste gat is het anker: het gat dat het dichtst bij het midden zit
    en het best in de zwarte rand ligt. De rest staat op volgorde langs de film.
    """

    image = _as_rgb8(rgb)
    height, width = image.shape[:2]
    if side not in ("auto",) + SIDES:
        raise ValueError(f"Onbekende kant: {side}")
    fraction = float(np.clip(band_fraction, 0.08, 0.5))
    sensitivity = float(np.clip(sensitivity, 0, 100))

    work = image
    reduced_w, reduced_h = width, height
    if max(width, height) > MAX_EDGE:
        factor = MAX_EDGE / max(width, height)
        reduced_w = max(1, int(round(width * factor)))
        reduced_h = max(1, int(round(height * factor)))
        work = cv2.resize(image, (reduced_w, reduced_h), interpolation=cv2.INTER_AREA)

    found = _detect_hits(work, side, fraction, sensitivity)
    if not found:
        return []
    gray = _luminance(image) if (reduced_w, reduced_h) != (width, height) else None
    holes: list[Perforation] = []
    for hit in found:
        x, y, w, h = hit.x, hit.y, hit.w, hit.h
        if gray is not None:
            x, w = _scale_span(x, w, reduced_w, width)
            y, h = _scale_span(y, h, reduced_h, height)
            x, y, w, h = measure_edges(gray, x, y, w, h)
        holes.append(_perforation(x, y, w, h, hit.side, hit.confidence))
    anchor = holes[0]
    rest = holes[1:]
    rest.sort(key=lambda hole: hole.y if anchor.side in ("left", "right") else hole.x)
    return [anchor, *rest]


def measure_edges(
    gray: np.ndarray, x: int, y: int, w: int, h: int
) -> tuple[int, int, int, int]:
    """Trek de rechte zijden van het gat strak, los van afgeronde hoeken.

    Het ruwe vlak mag een paar pixels afwijken. De meting volgt de plek waar
    de helderheid halverwege zwart en het gat zit, en alleen de aaneengesloten
    vlek die het ruwe vlak overlapt. Het filmbeeld ernaast telt daardoor niet mee.
    """

    height, width = gray.shape[:2]
    x = int(np.clip(x, 0, max(0, width - 1)))
    y = int(np.clip(y, 0, max(0, height - 1)))
    w = int(np.clip(w, 1, width - x))
    h = int(np.clip(h, 1, height - y))
    margin = max(6, int(round(0.45 * max(w, h))))
    x0 = max(0, x - margin)
    y0 = max(0, y - margin)
    x1 = min(width, x + w + margin)
    y1 = min(height, y + h + margin)
    roi = gray[y0:y1, x0:x1]
    if roi.size == 0:
        return x, y, w, h

    rx, ry = x - x0, y - y0
    border = np.concatenate([roi[0, :], roi[-1, :], roi[:, 0], roi[:, -1]])
    bg = float(np.percentile(border, 30))

    horizontal = _bright_run(
        roi,
        axis=1,
        core_start=ry + h // 4,
        core_end=ry + (3 * h) // 4,
        prefer=(rx, rx + w - 1),
        background=bg,
    )
    if horizontal is None:
        return x, y, w, h
    left, right = horizontal
    vertical = _bright_run(
        roi,
        axis=0,
        core_start=left + max(0, (right - left) // 4),
        core_end=left + max(1, (3 * (right - left)) // 4),
        prefer=(ry, ry + h - 1),
        background=bg,
    )
    if vertical is None:
        return x, y, w, h
    top, bottom = vertical
    nx = x0 + left
    ny = y0 + top
    nw = right - left + 1
    nh = bottom - top + 1
    if nw < 4 or nh < 4:
        return x, y, w, h
    area = nw * nh
    rough = w * h
    if area > rough * 2.4 or area < rough * 0.35:
        return x, y, w, h
    return nx, ny, nw, nh


def _detect_hits(
    rgb: np.ndarray, side: str, fraction: float, sensitivity: float
) -> list[_Hit]:
    gray = _luminance(rgb)
    minimum = rgb.min(axis=2).astype(np.float32)
    sides = SIDES if side == "auto" else (side,)
    chosen: list[_Hit] = []
    best_score = -1.0
    for candidate_side in sides:
        hits = _hits_in_band(gray, minimum, candidate_side, fraction, sensitivity)
        if not hits:
            continue
        if hits[0].score > best_score:
            best_score = hits[0].score
            chosen = hits
    refined: list[_Hit] = []
    for hit in chosen:
        x, y, w, h = measure_edges(gray, hit.x, hit.y, hit.w, hit.h)
        refined.append(_Hit(x, y, w, h, hit.side, hit.score, hit.confidence))
    return refined


def _hits_in_band(
    gray: np.ndarray,
    minimum: np.ndarray,
    side: str,
    fraction: float,
    sensitivity: float = DEFAULT_SENSITIVITY,
) -> list[_Hit]:
    height, width = gray.shape[:2]
    bx, by, bw, bh = _band_rect(width, height, side, fraction)
    band_gray = gray[by : by + bh, bx : bx + bw]
    band_min = minimum[by : by + bh, bx : bx + bw]
    if band_gray.size == 0:
        return []
    background = float(np.percentile(band_gray, 20))
    band_limit, border_limit = dark_limits(sensitivity)
    if background > band_limit:
        return []

    threshold = float(np.clip(background + 70.0, 96.0, 210.0))
    mask = (band_gray >= threshold) & (band_min >= threshold - 28.0)
    mask_u8 = np.ascontiguousarray(mask.astype(np.uint8))
    count, _, stats, _ = cv2.connectedComponentsWithStats(mask_u8, connectivity=8)
    band_area = bw * bh
    min_area = max(36, int(band_area * 0.0015))
    max_area = int(band_area * 0.28)
    thickness = bw if side in ("left", "right") else bh
    length = bh if side in ("left", "right") else bw

    raw: list[dict] = []
    for index in range(1, count):
        x, y, w, h, area = (int(v) for v in stats[index])
        if area < min_area or w < 4 or h < 4:
            continue
        aspect = max(w, h) / max(1, min(w, h))
        fill = area / float(w * h)
        _, inner_gap = _edge_distances(x, y, w, h, bw, bh, side)
        across_size = w if side in ("left", "right") else h
        # Een echt gat is soms bijna vierkant zolang de rand nog niet strak is.
        # Loopt het vast aan het beeld, dan wordt de vlek breder, ijler, of
        # raakt ze de binnenkant van de zoekstrook. Een te grote vlek kan
        # dat gat nog bevatten.
        joined = (
            aspect > 1.9
            or fill < 0.62
            or inner_gap < 2
            or across_size > 150
            or area > max_area
        )
        if joined:
            core = _outer_bright_core(band_gray, x, y, w, h, side)
            if core is None:
                continue
            x, y, w, h = core
            area = int(mask_u8[y : y + h, x : x + w].sum())
            aspect = max(w, h) / max(1, min(w, h))
            if area < min_area or aspect > 2.7:
                continue
            fill = area / float(w * h)
        if fill < 0.62:
            continue
        outer_dist, inner_gap = _edge_distances(x, y, w, h, bw, bh, side)
        if inner_gap < 2:
            continue
        if not _border_is_dark(gray, bx + x, by + y, w, h, side, border_limit):
            continue
        peak = float(band_gray[y : y + h, x : x + w].mean())
        contrast = (peak - background) / 255.0
        if contrast < 0.28:
            continue
        if side in ("left", "right"):
            center = (by + y + h / 2.0) / height
        else:
            center = (bx + x + w / 2.0) / width
        center_score = 1.0 - min(abs(center - 0.5) * 2.0, 1.0)
        outer_score = 1.0 - min(outer_dist / max(1, thickness), 1.0)
        aspect_score = max(0.0, 1.0 - abs(aspect - _TARGET_ASPECT) / 0.95)
        score = (
            0.10 * aspect_score
            + 0.10 * fill
            + 0.08 * min(area / 2500.0, 1.0)
            + 0.36 * center_score
            + 0.36 * outer_score
        )
        confidence = float(np.clip(0.6 * contrast + 0.25 * fill + 0.15 * aspect_score, 0, 1))
        raw.append(
            {
                "x": bx + x,
                "y": by + y,
                "w": w,
                "h": h,
                "area": area,
                "score": score,
                "confidence": confidence,
                "center_score": center_score,
                "length": length,
            }
        )
    if not raw:
        return []
    largest = max(item["area"] for item in raw)
    raw = [item for item in raw if item["area"] >= largest * 0.4]
    raw.sort(key=lambda item: item["score"], reverse=True)
    return [
        _Hit(
            item["x"],
            item["y"],
            item["w"],
            item["h"],
            side,
            float(item["score"]),
            float(item["confidence"]),
        )
        for item in raw
    ]


def _band_rect(width: int, height: int, side: str, fraction: float) -> tuple[int, int, int, int]:
    if side == "left":
        thick = max(8, int(round(width * fraction)))
        return 0, 0, min(width, thick), height
    if side == "right":
        thick = max(8, int(round(width * fraction)))
        thick = min(width, thick)
        return width - thick, 0, thick, height
    if side == "top":
        thick = max(8, int(round(height * fraction)))
        return 0, 0, width, min(height, thick)
    if side == "bottom":
        thick = max(8, int(round(height * fraction)))
        thick = min(height, thick)
        return 0, height - thick, width, thick
    raise ValueError(side)


def _outer_bright_core(
    band_gray: np.ndarray,
    x: int,
    y: int,
    w: int,
    h: int,
    side: str,
) -> tuple[int, int, int, int] | None:
    """Het heldere gat aan de buitenkant, los van het filmbeeld waar het aan vastzit."""

    if w < 8 or h < 8:
        return None
    roi = band_gray[y : y + h, x : x + w]
    across = side in ("left", "right")
    # Een hoog percentiel, geen gemiddelde. Het gat is soms maar een klein
    # deel van een hoge vlek als het beeld erboven en eronder ook meedoet.
    profile = np.percentile(roi, 94, axis=0 if across else 1)
    if side in ("right", "bottom"):
        profile = profile[::-1]
    peak = float(profile.max())
    if peak < 150.0:
        return None
    level = max(peak * 0.62, 160.0)
    span = _first_hot_run(profile >= level)
    if span is None:
        return None
    start, end = span
    length = end - start + 1
    if across:
        if side == "left":
            nx, nw = x + start, length
        else:
            nx, nw = x + w - (end + 1), length
        ny, nh = y, h
        along = np.percentile(band_gray[ny : ny + nh, nx : nx + nw], 80, axis=1)
    else:
        if side == "top":
            ny, nh = y + start, length
        else:
            ny, nh = y + h - (end + 1), length
        nx, nw = x, w
        along = np.percentile(band_gray[ny : ny + nh, nx : nx + nw], 80, axis=0)
    trimmed = _longest_hot_run(along >= level)
    if trimmed is None:
        return None
    a, b = trimmed
    if across:
        ny, nh = ny + a, b - a + 1
    else:
        nx, nw = nx + a, b - a + 1
    if nw < 8 or nh < 8:
        return None
    # De hoge drempel snijdt de zachte rand van het gat af. Zonder die rand
    # valt de donkere-randtest in het gat zelf.
    return _include_outer_shoulder(band_gray, nx, ny, nw, nh, side)


def _include_outer_shoulder(
    band_gray: np.ndarray,
    x: int,
    y: int,
    w: int,
    h: int,
    side: str,
) -> tuple[int, int, int, int]:
    """Schuif de buitenkant op tot de helderheid echt daalt."""

    height, width = band_gray.shape[:2]
    steps = max(8, min(w, h) // 5)
    level = 120.0
    for _ in range(steps):
        if side == "left" and x > 0:
            sample = band_gray[y : y + h, x - 1]
            edge = x - 1
        elif side == "right" and x + w < width:
            sample = band_gray[y : y + h, x + w]
            edge = x + w
        elif side == "top" and y > 0:
            sample = band_gray[y - 1, x : x + w]
            edge = y - 1
        elif side == "bottom" and y + h < height:
            sample = band_gray[y + h, x : x + w]
            edge = y + h
        else:
            break
        if float(sample.mean()) < level:
            break
        if side == "left":
            x, w = edge, w + 1
        elif side == "right":
            w += 1
        elif side == "top":
            y, h = edge, h + 1
        else:
            h += 1
    return x, y, w, h


def _first_hot_run(hot: np.ndarray) -> tuple[int, int] | None:
    start = None
    end = None
    gap = 0
    for index, on in enumerate(hot):
        if on:
            if start is None:
                start = index
            gap = 0
            end = index
        elif start is not None:
            gap += 1
            if gap > 3:
                break
    if start is None or end is None or end - start < 8:
        return None
    return start, end


def _longest_hot_run(hot: np.ndarray) -> tuple[int, int] | None:
    best: tuple[int, int] | None = None
    best_length = 0
    index = 0
    total = len(hot)
    while index < total:
        if not hot[index]:
            index += 1
            continue
        end = index
        while end + 1 < total and hot[end + 1]:
            end += 1
        length = end - index + 1
        if length > best_length:
            best_length = length
            best = (index, end)
        index = end + 1
    if best is None or best_length < 8:
        return None
    return best


def _edge_distances(
    x: int, y: int, w: int, h: int, band_w: int, band_h: int, side: str
) -> tuple[int, int]:
    if side == "left":
        return x, band_w - (x + w)
    if side == "right":
        return band_w - (x + w), x
    if side == "top":
        return y, band_h - (y + h)
    return band_h - (y + h), y


def _border_is_dark(
    gray: np.ndarray,
    x: int,
    y: int,
    w: int,
    h: int,
    side: str,
    limit: float = 78.0,
) -> bool:
    """De drie zijden in de zwarte rand moeten donker zijn.

    De zijde naar het filmbeeld toe wordt niet geëist: daar mag het kader
    dicht tegen de perforatie zitten. Een oranje randletter mag een deel van
    de rand bedekken; de donkere rest telt nog mee.
    """

    height, width = gray.shape[:2]
    pad = max(3, int(round(0.16 * min(w, h))))

    def dark_level(x0: int, y0: int, x1: int, y1: int) -> float | None:
        x0, x1 = max(0, x0), min(width, x1)
        y0, y1 = max(0, y0), min(height, y1)
        if x1 - x0 < 1 or y1 - y0 < 1:
            return None
        return float(np.percentile(gray[y0:y1, x0:x1], 30))

    def rebate(near: float | None, far: float | None) -> float | None:
        # De zachte gloed van het gat zelf telt niet als rand. Een stukje
        # verderop ligt de echte filmrand; de donkerste van de twee telt.
        samples = [sample for sample in (near, far) if sample is not None]
        if not samples:
            return None
        return min(samples)

    # Alleen de helft aan de buitenkant. De binnenhelft raakt het filmbeeld
    # zodra het gat op de beeldlijn zit, en dat beeld is niet de zwarte rand.
    if side == "left":
        above = rebate(
            dark_level(x, y - pad, x + w // 2, y),
            dark_level(x, y - 2 * pad, x + w // 2, y - pad),
        )
        below = rebate(
            dark_level(x, y + h, x + w // 2, y + h + pad),
            dark_level(x, y + h + pad, x + w // 2, y + h + 2 * pad),
        )
        outer = rebate(
            dark_level(x - pad, y, x, y + h),
            dark_level(x - 2 * pad, y, x - pad, y + h),
        )
    elif side == "right":
        above = rebate(
            dark_level(x + w // 2, y - pad, x + w, y),
            dark_level(x + w // 2, y - 2 * pad, x + w, y - pad),
        )
        below = rebate(
            dark_level(x + w // 2, y + h, x + w, y + h + pad),
            dark_level(x + w // 2, y + h + pad, x + w, y + h + 2 * pad),
        )
        outer = rebate(
            dark_level(x + w, y, x + w + pad, y + h),
            dark_level(x + w + pad, y, x + w + 2 * pad, y + h),
        )
    elif side == "top":
        left = rebate(
            dark_level(x - pad, y, x, y + h // 2),
            dark_level(x - 2 * pad, y, x - pad, y + h // 2),
        )
        right = rebate(
            dark_level(x + w, y, x + w + pad, y + h // 2),
            dark_level(x + w + pad, y, x + w + 2 * pad, y + h // 2),
        )
        outer = rebate(
            dark_level(x, y - pad, x + w, y),
            dark_level(x, y - 2 * pad, x + w, y - pad),
        )
    else:
        left = rebate(
            dark_level(x - pad, y + h // 2, x, y + h),
            dark_level(x - 2 * pad, y + h // 2, x - pad, y + h),
        )
        right = rebate(
            dark_level(x + w, y + h // 2, x + w + pad, y + h),
            dark_level(x + w + pad, y + h // 2, x + w + 2 * pad, y + h),
        )
        outer = rebate(
            dark_level(x, y + h, x + w, y + h + pad),
            dark_level(x, y + h + pad, x + w, y + h + 2 * pad),
        )
    if side in ("left", "right"):
        samples = (above, below, outer)
    else:
        samples = (left, right, outer)
    present = [sample for sample in samples if sample is not None]
    if len(present) < 2:
        return False
    return all(sample < limit for sample in present)


def _bright_run(
    roi: np.ndarray,
    axis: int,
    core_start: int,
    core_end: int,
    prefer: tuple[int, int],
    background: float,
) -> tuple[int, int] | None:
    if axis == 1:
        limit = roi.shape[0]
        core_start = min(max(0, core_start), limit)
        core_end = min(max(core_start + 1, core_end), limit)
        profile = roi[core_start:core_end, :].mean(axis=0)
    else:
        limit = roi.shape[1]
        core_start = min(max(0, core_start), limit)
        core_end = min(max(core_start + 1, core_end), limit)
        profile = roi[:, core_start:core_end].mean(axis=1)
    if profile.size == 0:
        return None
    prefer_start = int(np.clip(prefer[0], 0, len(profile) - 1))
    prefer_end = int(np.clip(prefer[1], prefer_start, len(profile) - 1))
    peak = float(profile[prefer_start : prefer_end + 1].max())
    if peak < background + 25.0:
        return None
    level = background + 0.5 * (peak - background)
    hot = profile >= level
    best: tuple[int, int] | None = None
    best_overlap = 0
    index = 0
    total = len(hot)
    while index < total:
        if not hot[index]:
            index += 1
            continue
        end = index
        while end + 1 < total and hot[end + 1]:
            end += 1
        overlap = min(end, prefer_end) - max(index, prefer_start) + 1
        if overlap > best_overlap:
            best_overlap = overlap
            best = (index, end)
        index = end + 1
    if best is None or best_overlap <= 0:
        return None
    return best


def _perforation(
    x: int, y: int, w: int, h: int, side: str, confidence: float
) -> Perforation:
    if side == "left":
        anchor_x, anchor_y, name = x + w, y, "inner-top"
    elif side == "right":
        anchor_x, anchor_y, name = x, y, "inner-top"
    elif side == "top":
        anchor_x, anchor_y, name = x, y + h, "inner-left"
    elif side == "bottom":
        anchor_x, anchor_y, name = x, y, "inner-left"
    else:
        raise ValueError(side)
    return Perforation(x, y, w, h, side, confidence, anchor_x, anchor_y, name)


def _scale_span(start: int, length: int, source: int, target: int) -> tuple[int, int]:
    begin = int(round(start * target / source))
    end = int(round((start + length) * target / source))
    if end <= begin:
        end = begin + 1
    return begin, end - begin


def _luminance(rgb: np.ndarray) -> np.ndarray:
    channels = rgb.astype(np.float32)
    return 0.2126 * channels[:, :, 0] + 0.7152 * channels[:, :, 1] + 0.0722 * channels[:, :, 2]


def _as_rgb8(rgb: np.ndarray) -> np.ndarray:
    if rgb.ndim == 2:
        rgb = np.stack([rgb, rgb, rgb], axis=-1)
    if rgb.ndim != 3 or rgb.shape[2] < 3:
        raise ValueError("Verwacht een RGB-beeld.")
    image = np.ascontiguousarray(rgb[:, :, :3])
    if image.dtype != np.uint8:
        raise TypeError("Detectie verwacht 8-bit RGB.")
    return image
