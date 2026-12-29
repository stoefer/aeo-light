"""Zoek een perforatie in een doorzichtige, gekleurde filmrand.

De rand is niet zwart. Het filmblad laat het scannerlicht gekleurd door,
en het gat laat meer licht door. Het gat is daardoor helderder dan de
rand eromheen, in de kleuren die de rand tegenhoudt. De uitsnede hangt
daarna aan dezelfde ankerhoek als bij een gat in een zwarte rand.
"""

from __future__ import annotations

import cv2
import numpy as np

from .detect import (
    DEFAULT_BAND,
    DEFAULT_SENSITIVITY,
    MAX_EDGE,
    SIDES,
    Perforation,
    _Hit,
    _TARGET_ASPECT,
    _as_rgb8,
    _band_rect,
    _edge_distances,
    _luminance,
    _matches_perf_shape,
    _perforation,
    _pitch_pairs,
    auto_side_key,
    cover_perforation_rim,
)


def clear_threshold(sensitivity: float) -> float:
    """Hoeveel het gat helderder moet zijn dan de filmrand.

    50 is de beginwaarde voor een duidelijk cyaan of wit gat in een
    gekleurde rand. Hoger vindt een zwakker gat, lager eist een sterker gat.
    """

    shift = float(np.clip(sensitivity, 0, 100)) - DEFAULT_SENSITIVITY
    return float(np.clip(46.0 - shift * 0.55, 16.0, 88.0))


def find_clear_perforations(
    rgb: np.ndarray,
    side: str = "auto",
    band_fraction: float = DEFAULT_BAND,
    sensitivity: float = DEFAULT_SENSITIVITY,
) -> list[Perforation]:
    """Gaten die helderder zijn dan de doorzichtige rand."""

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

    found = _detect(work, side, fraction, sensitivity)
    if not found:
        return []
    gray = _luminance(image)
    holes: list[Perforation] = []
    for hit in found:
        x, y, w, h = hit.x, hit.y, hit.w, hit.h
        if (reduced_w, reduced_h) != (width, height):
            x = int(round(x * width / reduced_w))
            y = int(round(y * height / reduced_h))
            w = max(1, int(round(w * width / reduced_w)))
            h = max(1, int(round(h * height / reduced_h)))
            x = min(x, width - 1)
            y = min(y, height - 1)
            w = min(w, width - x)
            h = min(h, height - y)
        x, y, w, h = cover_perforation_rim(gray, x, y, w, h, hit.side)
        holes.append(_perforation(x, y, w, h, hit.side, hit.confidence))
    holes = _prefer_complete_anchor(holes, width, height)
    anchor = holes[0]
    rest = holes[1:]
    rest.sort(key=lambda hole: hole.y if anchor.side in ("left", "right") else hole.x)
    return [anchor, *rest]


def _touches_scan_edge(hole: Perforation, width: int, height: int) -> bool:
    """Een gat dat de scanrand raakt, is bovenaan of opzij afgesneden."""

    return (
        hole.x <= 1
        or hole.y <= 1
        or hole.x + hole.w >= width - 1
        or hole.y + hole.h >= height - 1
    )


def _prefer_complete_anchor(
    holes: list[Perforation], width: int, height: int
) -> list[Perforation]:
    """Kies een heel gat als anker als het eerste gat tegen de scanrand ligt.

    De ontbrekende rand van een afgesneden gat ligt op de scanrand. Het
    kader zou dan meeschuiven. Een heel gat op dezelfde kant houdt de hoek vast.
    """

    if len(holes) < 2 or not _touches_scan_edge(holes[0], width, height):
        return holes
    for index, hole in enumerate(holes[1:], start=1):
        if hole.side == holes[0].side and not _touches_scan_edge(hole, width, height):
            chosen = holes[index]
            rest = [item for item in holes if item is not chosen]
            return [chosen, *rest]
    return holes


def _detect(
    rgb: np.ndarray, side: str, fraction: float, sensitivity: float
) -> list[_Hit]:
    sides = SIDES if side == "auto" else (side,)
    measured: list[_Hit] = []
    for candidate in sides:
        measured.extend(_hits_on_side(rgb, candidate, fraction, sensitivity))
    if not measured:
        return []
    if side != "auto":
        measured.sort(key=lambda hit: hit.score, reverse=True)
        return measured
    best_key: tuple[int, int, float] | None = None
    chosen_side = measured[0].side
    height, width = rgb.shape[:2]
    for candidate in SIDES:
        hits = [hit for hit in measured if hit.side == candidate]
        if not hits:
            continue
        side_key = auto_side_key(hits, width, height, fraction)
        if best_key is None or side_key > best_key:
            best_key = side_key
            chosen_side = candidate
    chosen = [hit for hit in measured if hit.side == chosen_side]
    chosen.sort(key=lambda hit: hit.score, reverse=True)
    return chosen


def _hits_on_side(
    rgb: np.ndarray, side: str, fraction: float, sensitivity: float
) -> list[_Hit]:
    height, width = rgb.shape[:2]
    bx, by, bw, bh = _band_rect(width, height, side, fraction)
    band = rgb[by : by + bh, bx : bx + bw].astype(np.float32)
    if band.size == 0:
        return []
    base = _film_color(band, side)
    rise = np.maximum(band - base, 0.0).sum(axis=2)
    hits = _hits_for_pair(rise, bx, by, bw, bh, side, height, width, sensitivity)
    if len(hits) >= 2:
        paired = {id(hit) for pair in _pitch_pairs(hits) for hit in pair}
        if paired:
            for hit in hits:
                if id(hit) in paired:
                    hit.score += 1.0
    hits.sort(key=lambda hit: hit.score, reverse=True)
    return hits


def _weak_floor(sensitivity: float) -> float:
    """Laagste drempel waarbij een zwak gat nog van de filmrand gescheiden blijft.

    50 mag tot ongeveer 20 zakken, zodat een zwakker tweede gat op de
    perforatiesteek nog gevonden wordt. 100 mag tot 12. Een lage
    gevoeligheid blijft strenger, zodat een lichte rand geen gat wordt.
    """

    return float(np.clip(20.0 - (float(sensitivity) - DEFAULT_SENSITIVITY) * 0.24, 12.0, 40.0))


def _overlap_area(left: _Hit, right: _Hit) -> int:
    x0 = max(left.x, right.x)
    y0 = max(left.y, right.y)
    x1 = min(left.x + left.w, right.x + right.w)
    y1 = min(left.y + left.h, right.y + right.h)
    if x1 <= x0 or y1 <= y0:
        return 0
    return (x1 - x0) * (y1 - y0)


def _grow_partial_hits(previous: list[_Hit], found: list[_Hit]) -> list[_Hit]:
    """Neem het grotere vlak over als het dezelfde perforatie is.

    De strenge drempel ziet soms alleen de kern. Die kern is smal en hoog,
    en de randmeting kan hem niet tot het hele gat uitrekken. Een lagere
    drempel die het gat wel heel ziet, hoort het anker op de binnenrand
    te zetten.
    """

    if not previous:
        return list(found)
    if not found:
        return previous
    grown: list[_Hit] = []
    claimed: set[int] = set()
    for hit in previous:
        best = hit
        best_index = -1
        for index, other in enumerate(found):
            if index in claimed or _overlap_area(hit, other) <= 0:
                continue
            if other.w * other.h > best.w * best.h:
                best = other
                best_index = index
        if best_index >= 0:
            claimed.add(best_index)
        grown.append(best)
    return grown


def _pair_area(hits: list[_Hit]) -> int:
    paired = [hit for pair in _pitch_pairs(hits) for hit in pair]
    if not paired:
        return 0
    return min(hit.w * hit.h for hit in paired)


def _hits_for_pair(
    rise: np.ndarray,
    bx: int,
    by: int,
    bw: int,
    bh: int,
    side: str,
    height: int,
    width: int,
    sensitivity: float,
) -> list[_Hit]:
    """Zoek het paar gaten, ook als één drempel maar één gat overhoudt.

    Een hoge gevoeligheid laat een lichte rand soms aan het gat vastplakken.
    Een lage drempel mist een zwakker gat. Daarom de drempels ertussen
    nalopen en het paar houden waarvan het kleinste gat het grootst is.
    Zonder paar blijft de eerste vlek vaak alleen de heldere kern. Een
    lagere drempel die hetzelfde gat groter ziet, neemt die kern over.
    Anders springt het anker naar het midden van het gat en schuift de
    uitsnede mee, terwijl het frame geen foutmelding krijgt.
    """

    start = clear_threshold(sensitivity)
    floor = min(start, _weak_floor(sensitivity))
    ceiling = max(start, clear_threshold(DEFAULT_SENSITIVITY))
    best_pair: list[_Hit] = []
    best_area = 0
    fallback: list[_Hit] = []
    threshold = ceiling
    while threshold >= floor - 0.1:
        found = _hits_at_threshold(rise, bx, by, bw, bh, side, height, width, threshold)
        if abs(threshold - start) < 0.1:
            fallback = found
        elif not fallback and found:
            fallback = found
        elif found:
            fallback = _grow_partial_hits(fallback, found)
        area = _pair_area(found)
        if area > best_area:
            best_area = area
            best_pair = found
        threshold -= 2.0
    if best_pair:
        return best_pair
    if fallback:
        return fallback
    return _hits_at_threshold(rise, bx, by, bw, bh, side, height, width, start)


def _hits_at_threshold(
    rise: np.ndarray,
    bx: int,
    by: int,
    bw: int,
    bh: int,
    side: str,
    height: int,
    width: int,
    threshold: float,
) -> list[_Hit]:
    mask = (rise >= threshold).astype(np.uint8)
    kernel = np.ones((7, 7), np.uint8)
    mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, kernel)
    count, _, stats, _ = cv2.connectedComponentsWithStats(mask, connectivity=8)
    band_area = bw * bh
    min_area = max(36, int(band_area * 0.0015))
    max_area = int(band_area * 0.28)
    thickness = bw if side in ("left", "right") else bh
    hits: list[_Hit] = []
    for index in range(1, count):
        x, y, w, h, area = (int(value) for value in stats[index])
        if area < min_area or area > max_area or w < 8 or h < 8:
            continue
        fill = area / float(w * h)
        # Een afgerond gat in een lichte rand vult het vlak minder dan een strak blok.
        if fill < 0.60 or not _matches_perf_shape(w, h, side):
            continue
        outer_dist, inner_gap = _edge_distances(x, y, w, h, bw, bh, side)
        if inner_gap < 2:
            continue
        if not _outer_is_film(rise, x, y, w, h, side, threshold * 0.55):
            continue
        mean_rise = float(rise[y : y + h, x : x + w].mean())
        if mean_rise < threshold * 0.75:
            continue
        if side in ("left", "right"):
            center = (by + y + h / 2.0) / height
            across, along = w, h
        else:
            center = (bx + x + w / 2.0) / width
            across, along = h, w
        aspect = across / float(along)
        aspect_score = max(0.0, 1.0 - abs(aspect - _TARGET_ASPECT) / 0.95)
        center_score = 1.0 - min(abs(center - 0.5) * 2.0, 1.0)
        outer_score = 1.0 - min(outer_dist / max(1, thickness), 1.0)
        contrast = min(mean_rise / 80.0, 1.0)
        score = (
            0.15 * aspect_score
            + 0.10 * fill
            + 0.35 * center_score
            + 0.25 * outer_score
            + 0.15 * contrast
        )
        confidence = float(np.clip(0.55 * contrast + 0.25 * fill + 0.20 * aspect_score, 0, 1))
        hits.append(_Hit(bx + x, by + y, w, h, side, score, confidence))
    return hits


def _film_color(band: np.ndarray, side: str) -> np.ndarray:
    """De kleur van de rand, niet van het gat.

    Eerst de buitenste strook. Zit het gat daar zelf tegenaan, dan is die
    strook helderder dan de rest en geldt het donkerdere deel van de rand.
    """

    height, width = band.shape[:2]
    if side in ("left", "right"):
        outer_n = max(6, int(round(width * 0.22)))
        outer = band[:, :outer_n] if side == "left" else band[:, -outer_n:]
    else:
        outer_n = max(6, int(round(height * 0.22)))
        outer = band[:outer_n] if side == "top" else band[-outer_n:]
    flat = outer.reshape(-1, 3)
    lum = flat.mean(axis=1)
    # De scanrand is vaak donkerder dan de film. Die strook mag de kleur
    # van de filmrand niet omlaag trekken, anders lijkt de hele rand een gat.
    plateau = float(np.percentile(lum, 70))
    film = flat[lum >= plateau - 22.0]
    if len(film) < max(32, int(0.25 * len(flat))):
        film = flat
    base = np.median(film, axis=0)
    # Zit het gat zelf in de buitenste strook, dan is de mediaan het gat
    # en het donkerdere deel de filmrand.
    low = np.percentile(film, 20, axis=0)
    if float(np.mean(base)) > float(np.mean(low)) + 18.0:
        return low.astype(np.float32)
    return base.astype(np.float32)


def _outer_is_film(
    rise: np.ndarray, x: int, y: int, w: int, h: int, side: str, limit: float
) -> bool:
    """Naar de buitenrand toe moet de filmrand liggen, niet nog een gat."""

    pad = max(3, int(round(0.18 * min(w, h))))
    height, width = rise.shape[:2]
    if side == "left":
        x0, x1 = max(0, x - pad), x
        y0, y1 = y, y + h
    elif side == "right":
        x0, x1 = x + w, min(width, x + w + pad)
        y0, y1 = y, y + h
    elif side == "top":
        x0, x1 = x, x + w
        y0, y1 = max(0, y - pad), y
    else:
        x0, x1 = x, x + w
        y0, y1 = y + h, min(height, y + h + pad)
    if x1 - x0 < 1 or y1 - y0 < 1:
        return True
    return float(np.percentile(rise[y0:y1, x0:x1], 70)) < limit
