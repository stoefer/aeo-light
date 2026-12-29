"""Zoek een lichte perforatie in een donkere rand.

Dit eerste model is bewust eng: een helder, bijna rechthoekig gat in een
zwarte rand langs de beeldrand. Een gat in een doorzichtige, gekleurde
filmrand gaat via edge="clear".
"""

from __future__ import annotations

from dataclasses import dataclass

import cv2
import numpy as np

from .film_format import expected_pitch

SIDES = ("left", "right", "top", "bottom")
MAX_EDGE = 1600
_TARGET_ASPECT = 1.829 / 1.270
DEFAULT_SENSITIVITY = 50
DEFAULT_BAND = 0.36
# De filmrand zelf. Een bredere zoekzone neemt het beeld mee, en dat beeld
# mag de donkere rand niet als te licht laten afkeuren.
_EDGE_FRACTION = 0.16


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


def band_background(rgb: np.ndarray, side: str, band_fraction: float = DEFAULT_BAND) -> float:
    """Helderheid van de zoekstrook, dezelfde maat als de donkere-randgrens."""

    image = _as_rgb8(rgb)
    gray = _luminance(image)
    fraction = float(np.clip(band_fraction, 0.08, 0.5))
    return _edge_background(gray, side, fraction)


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


def _edge_background(gray: np.ndarray, side: str, fraction: float) -> float:
    """Helderheid van de filmrand, los van het beeld in een brede zoekzone."""

    height, width = gray.shape[:2]
    edge = min(float(np.clip(fraction, 0.08, 0.5)), _EDGE_FRACTION)
    bx, by, bw, bh = _band_rect(width, height, side, edge)
    band = gray[by : by + bh, bx : bx + bw]
    if band.size == 0:
        return 255.0
    return float(np.percentile(band, 20))


def _wider_bands(fraction: float) -> list[float]:
    """Bredere zoekzones als het gat breder is dan de gekozen zone."""

    wider = float(np.clip(fraction, 0.08, 0.5))
    bands: list[float] = []
    while wider < DEFAULT_BAND - 0.001:
        wider = min(DEFAULT_BAND, round(wider + 0.08, 4))
        bands.append(wider)
    return bands


def _fallback_bands(fraction: float) -> list[float]:
    """Andere zones als de gekozen zone niets vindt.

    Een te smalle zone snijdt het gat af. Een zone boven de gewone breedte
    kan het gat missen terwijl de gewone zone het wel ziet.
    """

    fraction = float(np.clip(fraction, 0.08, 0.5))
    bands = _wider_bands(fraction)
    if fraction > DEFAULT_BAND + 0.001:
        bands.append(DEFAULT_BAND)
    return bands


def find_perforations(
    rgb: np.ndarray,
    side: str = "auto",
    band_fraction: float = DEFAULT_BAND,
    sensitivity: float = DEFAULT_SENSITIVITY,
    edge: str = "dark",
) -> list[Perforation]:
    """Alle gaten aan de gekozen kant.

    Het eerste gat is het anker: het gat dat het dichtst bij het midden zit
    en het best in de rand ligt. De rest staat op volgorde langs de film.
    edge="dark" zoekt een licht gat in een zwarte rand.
    edge="clear" zoekt een gat dat helderder is dan een doorzichtige filmrand.
    edge="auto" kiest per beeld de rand die de perforatie vindt.
    """

    if edge == "auto":
        edge = resolve_edge(
            rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity
        )
    if edge == "clear":
        from .clear_edge import find_clear_perforations

        holes = find_clear_perforations(
            rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity
        )
        if len(holes) >= 2:
            return holes
        fallback = holes
        for wider in _fallback_bands(band_fraction):
            holes = find_clear_perforations(
                rgb, side=side, band_fraction=wider, sensitivity=sensitivity
            )
            if len(holes) >= 2:
                return holes
            if holes and not fallback:
                fallback = holes
        return fallback
    if edge != "dark":
        raise ValueError(f"Onbekende rand: {edge}")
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
    # Een los vlekje in een te smalle zone mag de echte gatenrij niet
    # tegenhouden. Een paar op de steek wint van dat ene vlekje.
    if not _pitch_pairs(found):
        fallback = found
        for wider in _fallback_bands(fraction):
            wider_hits = _detect_hits(work, side, wider, sensitivity)
            if _pitch_pairs(wider_hits):
                found = wider_hits
                break
            if wider_hits and not fallback:
                fallback = wider_hits
        if not _pitch_pairs(found):
            found = fallback
    if not found:
        return []
    gray = _luminance(image)
    holes: list[Perforation] = []
    for hit in found:
        x, y, w, h = hit.x, hit.y, hit.w, hit.h
        if (reduced_w, reduced_h) != (width, height):
            x, w = _scale_span(x, w, reduced_w, width)
            y, h = _scale_span(y, h, reduced_h, height)
            x, y, w, h = measure_edges(gray, x, y, w, h)
        x, y, w, h = cover_perforation_rim(gray, x, y, w, h, hit.side)
        holes.append(_perforation(x, y, w, h, hit.side, hit.confidence))
    anchor = holes[0]
    rest = holes[1:]
    rest.sort(key=lambda hole: hole.y if anchor.side in ("left", "right") else hole.x)
    return [anchor, *rest]


def resolve_edge(
    rgb: np.ndarray,
    side: str = "auto",
    band_fraction: float = DEFAULT_BAND,
    sensitivity: float = DEFAULT_SENSITIVITY,
) -> str:
    """Kies de donkere of de doorzichtige rand voor dit ene beeld.

    Een gemonteerde film kan beide randen hebben. De rand die een gat vindt
    wint. Vinden beide een gat, dan wint het paar op de juiste afstand, en
    daarna de hogere zekerheid.
    """

    dark = find_perforations(
        rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity, edge="dark"
    )
    clear = find_perforations(
        rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity, edge="clear"
    )
    if dark and not clear:
        return "dark"
    if clear and not dark:
        return "clear"
    if not dark and not clear:
        return "dark"
    dark_pair = len(dark) >= 2
    clear_pair = len(clear) >= 2
    if dark_pair != clear_pair:
        return "dark" if dark_pair else "clear"
    if clear[0].confidence > dark[0].confidence + 0.05:
        return "clear"
    return "dark"


def measure_edges(
    gray: np.ndarray, x: int, y: int, w: int, h: int
) -> tuple[int, int, int, int]:
    """Trek de rechte zijden van het gat strak, los van afgeronde hoeken.

    Het ruwe vlak mag een paar pixels afwijken. De meting volgt de plek waar
    de helderheid dicht bij het gat zit, en alleen de aaneengesloten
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
    # Een beschadigd gat (een haar, een schaduw) laat de meting anders
    # inkrimpen tot een hoek van het gat. Dan blijft het ruwe vlak gelden.
    if area > rough * 2.4 or area < rough * 0.62:
        return x, y, w, h
    return nx, ny, nw, nh


def cover_perforation_rim(
    gray: np.ndarray, x: int, y: int, w: int, h: int, side: str
) -> tuple[int, int, int, int]:
    """Trek het vlak tot de rand van de perforatie, niet alleen tot de kern.

    De kern is helderder dan de rand van het gat. Elke zijde schuift mee
    zolang de strook nog bij het gat hoort. De film of het beeld ernaast
    blijft buiten het vlak. Een harde overgang schuift niet.
    """

    height, width = gray.shape[:2]
    x = int(np.clip(x, 0, max(0, width - 1)))
    y = int(np.clip(y, 0, max(0, height - 1)))
    w = int(np.clip(w, 1, width - x))
    h = int(np.clip(h, 1, height - y))
    if w < 8 or h < 8:
        return x, y, w, h
    original = min(w, h)
    cap = max(6, int(round(0.6 * original)))
    grown = {"left": 0, "right": 0, "top": 0, "bottom": 0}
    for _ in range(3):
        core = gray[y + h // 4 : y + (3 * h) // 4, x + w // 4 : x + (3 * w) // 4]
        if core.size == 0:
            break
        hole_level = float(np.percentile(core, 60))
        moved = False
        for edge in ("left", "right", "top", "bottom"):
            if grown[edge] >= cap:
                continue
            step = _rim_step(
                gray, x, y, w, h, edge, hole_level, cap - grown[edge], side
            )
            if step <= 0:
                continue
            grown[edge] += step
            moved = True
            if edge == "left":
                x -= step
                w += step
            elif edge == "right":
                w += step
            elif edge == "top":
                y -= step
                h += step
            else:
                h += step
        if not moved:
            break
    return x, y, w, h


def _rim_step(
    gray: np.ndarray,
    x: int,
    y: int,
    w: int,
    h: int,
    edge: str,
    hole_level: float,
    room: int,
    side: str = "",
) -> int:
    reach = min(room, max(8, int(round(0.45 * min(w, h)))))
    samples: list[float] = []
    for step in range(1, reach + 1):
        if edge == "left":
            value = _edge_strip(gray, x - step, y, h, vertical=True)
        elif edge == "right":
            value = _edge_strip(gray, x + w + step - 1, y, h, vertical=True)
        elif edge == "top":
            value = _edge_strip(gray, y - step, x, w, vertical=False)
        else:
            value = _edge_strip(gray, y + h + step - 1, x, w, vertical=False)
        if value is None:
            break
        samples.append(value)
    if len(samples) < 3:
        return 0
    inner = {"left": "right", "right": "left", "top": "bottom", "bottom": "top"}.get(side)
    # Buiten de beeldkant is de filmrand vaak maar een paar tinten donkerder
    # dan het gat. Die vlakke strook is de film, niet het gat. De donkere
    # scanrand verderop mag die film niet als gat laten doorgroeien.
    if edge != inner:
        near = samples[:4]
        plateau = float(np.median(near))
        span = float(np.max(near) - np.min(near))
        if hole_level - plateau >= 4.5 and span <= 8.0:
            return 0
    # Nog in het gat: de hele strook blijft dicht bij de kern.
    if float(np.min(samples)) >= hole_level - 14.0:
        return len(samples)
    leave = hole_level - 16.0
    left_core = next((index for index, value in enumerate(samples) if value < leave), None)
    if left_core is None:
        return 0
    # De film is het plateau net voorbij de kern. Een plotse val naar het
    # beeld of de scanner telt niet mee, anders slokt het vlak de tussenrand op.
    film_samples: list[float] = []
    previous = samples[left_core]
    for value in samples[left_core:]:
        if film_samples and previous - value > 26.0:
            break
        film_samples.append(value)
        previous = value
        if len(film_samples) >= 14:
            break
    film = float(np.percentile(film_samples, 35))
    if hole_level < film + 12.0:
        return 0
    threshold = film + 0.42 * (hole_level - film)
    grown = 0
    for value in samples:
        if value < threshold:
            break
        grown += 1
    return grown


def _edge_strip(
    gray: np.ndarray, index: int, start: int, length: int, *, vertical: bool
) -> float | None:
    height, width = gray.shape[:2]
    if length < 8:
        return None
    cut0 = start + length // 6
    cut1 = start + (5 * length) // 6
    if vertical:
        if index < 0 or index >= width or cut1 - cut0 < 4:
            return None
        cut0 = max(0, cut0)
        cut1 = min(height, cut1)
        return float(gray[cut0:cut1, index].mean())
    if index < 0 or index >= height or cut1 - cut0 < 4:
        return None
    cut0 = max(0, cut0)
    cut1 = min(width, cut1)
    return float(gray[index, cut0:cut1].mean())


def _detect_hits(
    rgb: np.ndarray, side: str, fraction: float, sensitivity: float
) -> list[_Hit]:
    gray = _luminance(rgb)
    minimum = rgb.min(axis=2).astype(np.float32)
    sides = SIDES if side == "auto" else (side,)
    measured: list[_Hit] = []
    for candidate_side in sides:
        for hit in _hits_in_band(gray, minimum, candidate_side, fraction, sensitivity):
            x, y, w, h = measure_edges(gray, hit.x, hit.y, hit.w, hit.h)
            # Een beschadigd gat of een kaderlijntje trekt de meting soms
            # scheef. Dan blijft het vlak dat al als perforatie gold.
            if not _matches_perf_shape(w, h, candidate_side):
                x, y, w, h = hit.x, hit.y, hit.w, hit.h
            if not _matches_perf_shape(w, h, candidate_side):
                continue
            measured.append(_Hit(x, y, w, h, candidate_side, hit.score, hit.confidence))
    if not measured:
        return []
    # Een klein licht vlekje mag de echte perforatie aan dezelfde kant niet
    # verslaan. De maat wordt genomen aan de buitenrand: een breder vlekje
    # verder in het beeld mag een smalle perforatierij daar niet wissen.
    height, width = rgb.shape[:2]
    kept: list[_Hit] = []
    paired_ids: set[int] = set()
    for candidate_side in SIDES:
        hits = [hit for hit in measured if hit.side == candidate_side]
        if not hits:
            continue
        paired = {id(hit) for pair in _pitch_pairs(hits) for hit in pair}
        nearest = min(_outer_distance(hit, width, height) for hit in hits)
        row = [
            hit
            for hit in hits
            if _outer_distance(hit, width, height) <= nearest + max(40, _across_size(hit))
        ]
        basis = row or hits
        largest = max(_across_size(hit) for hit in basis)
        floor = largest * 0.55
        for hit in hits:
            if id(hit) in paired or _across_size(hit) >= floor:
                kept.append(hit)
                if id(hit) in paired:
                    paired_ids.add(id(hit))
    measured = kept

    def rank(hit: _Hit) -> tuple[int, float]:
        # Twee gaten op de steek zijn de perforatierij, ook als een vlek
        # in het beeld een hogere losse score heeft.
        return (1 if id(hit) in paired_ids else 0, hit.score)

    if side != "auto":
        measured.sort(key=rank, reverse=True)
        return measured
    # Twee gaten op de juiste steek zijn een perforatierij. Eén licht vlekje
    # aan een andere rand, hoe hoog zijn score ook, is dat niet.
    best_key: tuple[int, int, float] | None = None
    chosen_side = measured[0].side
    for candidate_side in SIDES:
        hits = [hit for hit in measured if hit.side == candidate_side]
        if not hits:
            continue
        side_key = auto_side_key(hits, width, height, fraction)
        if best_key is None or side_key > best_key:
            best_key = side_key
            chosen_side = candidate_side
    chosen = [hit for hit in measured if hit.side == chosen_side]
    chosen.sort(key=rank, reverse=True)
    return chosen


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
    background = _edge_background(gray, side, fraction)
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
        # dat gat nog bevatten. Een smal hoog gat is zelf al de perforatie
        # en wordt niet opengebroken; een brede vlek wel.
        along_size = h if side in ("left", "right") else w
        tall_hole = _matches_perf_shape(w, h, side) and along_size > across_size * 1.8
        joined = (
            fill < 0.62
            or inner_gap < 2
            or across_size > 150
            or area > max_area
            or (aspect > 1.9 and not tall_hole)
        )
        # De lichte filmrand plakt beide gaten soms aan elkaar tot één hoge
        # vlek. Elk gat daarin blijft een eigen anker; anders centreert het
        # kader op het enige overgebleven gat en valt het buiten het beeld.
        pieces: list[tuple[int, int, int, int, int]] = []
        if joined:
            for cx, cy, cw, ch in _outer_bright_cores(band_gray, x, y, w, h, side):
                piece_area = int(mask_u8[cy : cy + ch, cx : cx + cw].sum())
                piece_aspect = max(cw, ch) / max(1, min(cw, ch))
                if piece_area < min_area or piece_aspect > 2.7:
                    continue
                pieces.append((cx, cy, cw, ch, piece_area))
        else:
            pieces.append((x, y, w, h, area))
        for px, py, pw, ph, piece_area in pieces:
            fill = piece_area / float(pw * ph)
            if fill < 0.62:
                continue
            if not _matches_perf_shape(pw, ph, side):
                continue
            outer_dist, inner_gap = _edge_distances(px, py, pw, ph, bw, bh, side)
            if inner_gap < 2:
                continue
            if not _border_is_dark(gray, bx + px, by + py, pw, ph, side, border_limit):
                continue
            peak = float(band_gray[py : py + ph, px : px + pw].mean())
            contrast = (peak - background) / 255.0
            if contrast < 0.28:
                continue
            aspect = max(pw, ph) / max(1, min(pw, ph))
            if side in ("left", "right"):
                center = (by + py + ph / 2.0) / height
            else:
                center = (bx + px + pw / 2.0) / width
            center_score = 1.0 - min(abs(center - 0.5) * 2.0, 1.0)
            outer_score = 1.0 - min(outer_dist / max(1, thickness), 1.0)
            aspect_score = max(0.0, 1.0 - abs(aspect - _TARGET_ASPECT) / 0.95)
            score = (
                0.10 * aspect_score
                + 0.10 * fill
                + 0.08 * min(piece_area / 2500.0, 1.0)
                + 0.36 * center_score
                + 0.36 * outer_score
            )
            confidence = float(np.clip(0.6 * contrast + 0.25 * fill + 0.15 * aspect_score, 0, 1))
            raw.append(
                {
                    "x": bx + px,
                    "y": by + py,
                    "w": pw,
                    "h": ph,
                    "area": piece_area,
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
    """Het grootste heldere gat aan de buitenkant, los van het filmbeeld."""

    cores = _outer_bright_cores(band_gray, x, y, w, h, side)
    if not cores:
        return None
    return max(cores, key=lambda box: box[2] * box[3])


def _outer_bright_cores(
    band_gray: np.ndarray,
    x: int,
    y: int,
    w: int,
    h: int,
    side: str,
) -> list[tuple[int, int, int, int]]:
    """Alle perforatiegaten in een vlek die aan de filmrand vastzit.

    Eén gat dat aan het beeld kleeft blijft één kern. Twee gaten die via de
    lichte buitenrand één component vormen, blijven allebei staan.
    """

    if w < 8 or h < 8:
        return []
    roi = band_gray[y : y + h, x : x + w]
    across = side in ("left", "right")
    # Een hoog percentiel, geen gemiddelde. Het gat is soms maar een klein
    # deel van een hoge vlek als het beeld erboven en eronder ook meedoet.
    profile = np.percentile(roi, 94, axis=0 if across else 1)
    if side in ("right", "bottom"):
        profile = profile[::-1]
    peak = float(profile.max())
    # Een verschoten gat haalt soms maar 140. Lager dan dat is de filmrand
    # of het beeld, geen perforatie.
    if peak < 138.0:
        return []
    # Dicht bij de top van het gat. Een lagere drempel trekt de lichte
    # filmrand en het kaderlijntje mee, en dan verdwijnt het gat in die vlek.
    # Een dof gat (sneeuwfilm, gat rond 150) zakt anders onder een vaste
    # vloer van 150 en blijft alleen als een te smalle kern over.
    level = max(peak * 0.84, 128.0)
    span = _first_hot_run(profile >= level)
    if span is None:
        return []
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
    cores: list[tuple[int, int, int, int]] = []
    for a, b in _hot_runs(along >= level):
        if across:
            cy, ch = ny + a, b - a + 1
            cx, cw = nx, nw
        else:
            cx, cw = nx + a, b - a + 1
            cy, ch = ny, nh
        if cw < 8 or ch < 8:
            continue
        along_len = ch if across else cw
        across_len = cw if across else ch
        # Een randletter is kort, de doorlopende filmrand is veel langer dan
        # een gat. Alleen een stuk met de maat van een perforatie blijft.
        if along_len < across_len * 0.45 or along_len > across_len * 2.5:
            continue
        # De hoge drempel snijdt de zachte rand van het gat af. Zonder die rand
        # valt de donkere-randtest in het gat zelf.
        cores.append(_include_outer_shoulder(band_gray, cx, cy, cw, ch, side))
    return cores


def _pitch_pairs(hits: list[_Hit]) -> list[tuple[_Hit, _Hit]]:
    """Paren die één filmbeeld uit elkaar liggen.

    Een vlek tussen de twee gaten telt niet mee: de gaten van een paar zijn
    ongeveer even groot, en de stap klopt ook als er iets tussenin zit.
    """

    if len(hits) < 2:
        return []
    vertical = hits[0].side in ("left", "right")
    found: list[tuple[float, _Hit, _Hit]] = []
    for index, upper in enumerate(hits):
        for lower in hits[index + 1 :]:
            if vertical:
                first, second = (upper, lower) if upper.y <= lower.y else (lower, upper)
                along_a, along_b = first.h, second.h
                pitch = (second.y + second.h / 2.0) - (first.y + first.h / 2.0)
            else:
                first, second = (upper, lower) if upper.x <= lower.x else (lower, upper)
                along_a, along_b = first.w, second.w
                pitch = (second.x + second.w / 2.0) - (first.x + first.w / 2.0)
            if along_a < 8 or along_b < 8 or pitch <= 0:
                continue
            if max(along_a, along_b) / min(along_a, along_b) > 1.4:
                continue
            along = (along_a + along_b) / 2.0
            across = ((first.w + second.w) / 2.0) if vertical else ((first.h + second.h) / 2.0)
            expected = expected_pitch(along, across)
            error = abs(pitch - expected) / expected
            if error <= 0.35:
                found.append((error, first, second))
    if not found:
        return []
    best = min(item[0] for item in found)
    return [(first, second) for error, first, second in found if error <= best + 0.08]


def _across_size(hit: _Hit) -> int:
    return hit.w if hit.side in ("left", "right") else hit.h


def auto_side_key(
    hits: list[_Hit], width: int, height: int, fraction: float
) -> tuple[int, int, float]:
    """Kies de kant waar de gaten in de filmrand liggen.

    Een paar lichte vlekken in het beeld kan op de perforatiesteek liggen.
    Die vlekken staan verder van de scanrand dan een echt gat. Een paar
    telt daarom alleen als beide gaten bij de buitenrand horen.
    """

    side = hits[0].side
    span = width if side in ("left", "right") else height
    thickness = max(8, int(round(span * float(np.clip(fraction, 0.08, 0.5)))))
    limit = max(24, int(round(0.45 * thickness)))
    near = [hit for hit in hits if _outer_distance(hit, width, height) <= limit]
    pool = near or hits
    paired = 1 if len(near) >= 2 and _pitch_pairs(near) else 0
    return (paired, 1 if near else 0, max(hit.score for hit in pool))


def _outer_distance(hit: _Hit, width: int, height: int) -> int:
    if hit.side == "left":
        return hit.x
    if hit.side == "right":
        return max(0, width - (hit.x + hit.w))
    if hit.side == "top":
        return hit.y
    return max(0, height - (hit.y + hit.h))


def _matches_perf_shape(w: int, h: int, side: str) -> bool:
    """Het gat hoort bij de perforatierij, niet bij een streep of een vlek.

    Een gewoon 16mm-gat is breder dwars op de film dan erlangs, ongeveer
    1,4. Op een deel van de scans is het gat smal en hoog, ongeveer 0,35:
    de opening blijft een afgeronde rechthoek in de zwarte rand. Een
    haarlijn of een kaderstreep is nog smaller en valt erbuiten.
    """

    if side in ("left", "right"):
        across, along = w, h
    else:
        across, along = h, w
    if along < 8 or across < 8:
        return False
    ratio = across / float(along)
    # 0,85–2,6 is het gewone gat, breder dan hoog. 0,28–0,46 is het smalle
    # hoge gat op een deel van de scans, ongeveer drie keer zo hoog als breed.
    # Daartussen blijft een afgesneden rest van een gewoon gat buiten de meting,
    # en ook een korte heldere streep van het filmbeeld.
    return 0.85 <= ratio <= 2.6 or 0.28 <= ratio <= 0.46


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


def _hot_runs(hot: np.ndarray, minimum: int = 8) -> list[tuple[int, int]]:
    runs: list[tuple[int, int]] = []
    index = 0
    total = len(hot)
    while index < total:
        if not hot[index]:
            index += 1
            continue
        end = index
        while end + 1 < total and hot[end + 1]:
            end += 1
        if end - index + 1 >= minimum:
            runs.append((index, end))
        index = end + 1
    return runs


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

    def darkest(boxes: list[tuple[int, int, int, int]]) -> float | None:
        # Drie vakjes van het gat af. Een randletter of de gloed van het gat
        # bedekt de eerste, de donkere filmrand ligt vaak een vakje verder.
        levels = [level for box in boxes if (level := dark_level(*box)) is not None]
        if not levels:
            return None
        return min(levels)

    # Alleen de helft aan de buitenkant. De binnenhelft raakt het filmbeeld
    # zodra het gat op de beeldlijn zit, en dat beeld is niet de zwarte rand.
    # Een gat dat tegen de scanrand valt heeft aan die kant geen filmrand.
    if side == "left":
        above = (
            None
            if y <= pad
            else darkest(
                [
                    (x, y - pad, x + w // 2, y),
                    (x, y - 2 * pad, x + w // 2, y - pad),
                    (x, y - 3 * pad, x + w // 2, y - 2 * pad),
                ]
            )
        )
        below = (
            None
            if y + h >= height - pad
            else darkest(
                [
                    (x, y + h, x + w // 2, y + h + pad),
                    (x, y + h + pad, x + w // 2, y + h + 2 * pad),
                    (x, y + h + 2 * pad, x + w // 2, y + h + 3 * pad),
                ]
            )
        )
        outer = (
            None
            if x <= pad
            else darkest(
                [
                    (x - pad, y, x, y + h),
                    (x - 2 * pad, y, x - pad, y + h),
                    (x - 3 * pad, y, x - 2 * pad, y + h),
                ]
            )
        )
    elif side == "right":
        above = (
            None
            if y <= pad
            else darkest(
                [
                    (x + w // 2, y - pad, x + w, y),
                    (x + w // 2, y - 2 * pad, x + w, y - pad),
                    (x + w // 2, y - 3 * pad, x + w, y - 2 * pad),
                ]
            )
        )
        below = (
            None
            if y + h >= height - pad
            else darkest(
                [
                    (x + w // 2, y + h, x + w, y + h + pad),
                    (x + w // 2, y + h + pad, x + w, y + h + 2 * pad),
                    (x + w // 2, y + h + 2 * pad, x + w, y + h + 3 * pad),
                ]
            )
        )
        outer = (
            None
            if x + w >= width - pad
            else darkest(
                [
                    (x + w, y, x + w + pad, y + h),
                    (x + w + pad, y, x + w + 2 * pad, y + h),
                    (x + w + 2 * pad, y, x + w + 3 * pad, y + h),
                ]
            )
        )
    elif side == "top":
        left = (
            None
            if x <= pad
            else darkest(
                [
                    (x - pad, y, x, y + h // 2),
                    (x - 2 * pad, y, x - pad, y + h // 2),
                    (x - 3 * pad, y, x - 2 * pad, y + h // 2),
                ]
            )
        )
        right = (
            None
            if x + w >= width - pad
            else darkest(
                [
                    (x + w, y, x + w + pad, y + h // 2),
                    (x + w + pad, y, x + w + 2 * pad, y + h // 2),
                    (x + w + 2 * pad, y, x + w + 3 * pad, y + h // 2),
                ]
            )
        )
        outer = (
            None
            if y <= pad
            else darkest(
                [
                    (x, y - pad, x + w, y),
                    (x, y - 2 * pad, x + w, y - pad),
                    (x, y - 3 * pad, x + w, y - 2 * pad),
                ]
            )
        )
    else:
        left = (
            None
            if x <= pad
            else darkest(
                [
                    (x - pad, y + h // 2, x, y + h),
                    (x - 2 * pad, y + h // 2, x - pad, y + h),
                    (x - 3 * pad, y + h // 2, x - 2 * pad, y + h),
                ]
            )
        )
        right = (
            None
            if x + w >= width - pad
            else darkest(
                [
                    (x + w, y + h // 2, x + w + pad, y + h),
                    (x + w + pad, y + h // 2, x + w + 2 * pad, y + h),
                    (x + w + 2 * pad, y + h // 2, x + w + 3 * pad, y + h),
                ]
            )
        )
        outer = (
            None
            if y + h >= height - pad
            else darkest(
                [
                    (x, y + h, x + w, y + h + pad),
                    (x, y + h + pad, x + w, y + h + 2 * pad),
                    (x, y + h + 2 * pad, x + w, y + h + 3 * pad),
                ]
            )
        )
    if side in ("left", "right"):
        along = (above, below)
    else:
        along = (left, right)
    along_present = [sample for sample in along if sample is not None]
    if outer is not None and outer < limit:
        # Het gat ligt in de zwarte rand. Langs de film mag één kant licht
        # zijn: het kaderlijntje of het beeld komt daar tot tegen het gat.
        if not along_present:
            return True
        return any(sample < limit for sample in along_present)
    if outer is not None:
        return False
    if len(along_present) < 2:
        return False
    return all(sample < limit for sample in along_present)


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
    # Dicht bij het gat, niet halverwege zwart. Een sneeuwbeeld zit soms maar
    # net onder een dof gat; halverwege telt dat beeld dan als gat mee.
    level = background + 0.78 * (peak - background)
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


def pad_values(pad) -> tuple[int, int, int, int]:
    """Correctie links, boven, rechts, onder. Positief schuift die rand naar buiten."""

    if not pad:
        return (0, 0, 0, 0)
    if isinstance(pad, dict):
        raw = [pad.get("left", 0), pad.get("top", 0), pad.get("right", 0), pad.get("bottom", 0)]
    else:
        raw = list(pad)
    values: list[int] = []
    for item in raw[:4]:
        try:
            values.append(int(item))
        except (TypeError, ValueError):
            values.append(0)
    while len(values) < 4:
        values.append(0)
    # Het venster mag over het hele beeld, ook bij een grote scan.
    # 100000 dekt die scans; het resultaat blijft daarna binnen het beeld.
    return tuple(max(-PAD_LIMIT, min(PAD_LIMIT, value)) for value in values)


PAD_LIMIT = 100_000


def manual_perforation(width: int, height: int, side: str) -> Perforation:
    """Startvenster als het gat niet gemeten is.

    Het staat tegen de scanrand, ongeveer in het midden. De gebruiker schuift
    het naar het stuk van de perforatie dat nog in beeld staat.
    """

    chosen = side if side in SIDES else "left"
    short = max(1, min(int(width), int(height)))
    along = max(48, int(round(short * 0.08)))
    across = max(36, int(round(along * 1.45)))
    if chosen in ("left", "right"):
        box_w = min(across, int(width))
        box_h = min(along, int(height))
        y = max(0, (int(height) - box_h) // 2)
        x = 0 if chosen == "left" else int(width) - box_w
    else:
        box_w = min(along, int(width))
        box_h = min(across, int(height))
        x = max(0, (int(width) - box_w) // 2)
        y = 0 if chosen == "top" else int(height) - box_h
    return _perforation(int(x), int(y), int(box_w), int(box_h), chosen, 0.0)


def adjust_perforation(
    perf: Perforation,
    pad,
    width: int,
    height: int,
) -> Perforation:
    """Schuif het gemeten gat op met een vaste correctie, in volle pixels."""

    left, top, right, bottom = pad_values(pad)
    if left == 0 and top == 0 and right == 0 and bottom == 0:
        return perf
    x1 = perf.x - left
    y1 = perf.y - top
    x2 = perf.x + perf.w + right
    y2 = perf.y + perf.h + bottom
    limit_x = max(0, int(width) - 2)
    limit_y = max(0, int(height) - 2)
    x1 = min(max(0, x1), limit_x)
    y1 = min(max(0, y1), limit_y)
    x2 = min(max(x1 + 1, x2), max(1, int(width)))
    y2 = min(max(y1 + 1, y2), max(1, int(height)))
    if x2 - x1 < 4:
        x2 = min(max(1, int(width)), x1 + 4)
    if y2 - y1 < 4:
        y2 = min(max(1, int(height)), y1 + 4)
    return _perforation(int(x1), int(y1), int(x2 - x1), int(y2 - y1), perf.side, perf.confidence)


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
