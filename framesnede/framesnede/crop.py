"""Uitsnede die vastzit aan één hoek van de perforatie.

De vier lijnen worden bewaard als afstanden tot die ankerhoek. Verschuift de
perforatie op het volgende frame, dan schuiven de lijnen evenveel mee. De
afstand tot de rand, en dus ook de grootte van het kader, blijft gelijk.
"""

from __future__ import annotations

from collections.abc import Sequence
from dataclasses import dataclass

import numpy as np

from .detect import Perforation, band_background, dark_limits, find_perforations
from .pair import pitch_partner

# Benadering van standaard 16mm, alleen om het eerste kader neer te zetten.
# De gebruiker zet de lijnen daarna zelf; die afstanden worden gezekerd.
_PERF_ALONG_MM = 1.270
_PERF_ACROSS_MM = 1.829
_FRAME_ALONG_MM = 7.490
_FRAME_ACROSS_MM = 10.260
_GAP_ACROSS_MM = 0.820

FRAME_ALONG_PER_PERF = _FRAME_ALONG_MM / _PERF_ALONG_MM
FRAME_ACROSS_PER_PERF = _FRAME_ACROSS_MM / _PERF_ACROSS_MM
GAP_PER_PERF = _GAP_ACROSS_MM / _PERF_ACROSS_MM

# Breedte van een optische 16mm-geluidstrack, als beginpunt naast de perforatie.
TRACK_WIDTH_PER_PERF = 1.35
TRACK_MARGIN_PER_PERF = 0.16

SIDE_NL = {
    "left": "links",
    "right": "rechts",
    "top": "boven",
    "bottom": "onder",
}

ANCHOR_TEXT = {
    "left": "Afstanden tot de binnenrand (rechts van de perforatie) en de bovenrand.",
    "right": "Afstanden tot de binnenrand (links van de perforatie) en de bovenrand.",
    "top": "Afstanden tot de linkerrand en de binnenrand (onder de perforatie).",
    "bottom": "Afstanden tot de linkerrand en de binnenrand (boven de perforatie).",
}


@dataclass(frozen=True)
class CropOffsets:
    """Afstanden in pixels van de ankerhoek naar elke lijn.

    Positief wijst naar rechts of naar onder. Een negatieve waarde ligt aan de
    andere kant van de ankerhoek.
    """

    left: int
    right: int
    top: int
    bottom: int
    # Afstanden van de ankerhoek naar de twee geluidslijnen.
    # Links of rechts: horizontale positie. Boven of onder: verticale positie.
    # Beide None betekent: geen geluidstrack uitsnijden.
    sound_left: int | None = None
    sound_right: int | None = None

    def to_dict(self) -> dict:
        data = {
            "left": self.left,
            "right": self.right,
            "top": self.top,
            "bottom": self.bottom,
        }
        if self.sound_left is not None or self.sound_right is not None:
            data["sound_left"] = self.sound_left
            data["sound_right"] = self.sound_right
        return data

    @classmethod
    def from_dict(cls, data: dict) -> "CropOffsets":
        return cls(
            left=int(data["left"]),
            right=int(data["right"]),
            top=int(data["top"]),
            bottom=int(data["bottom"]),
            sound_left=_optional_int(data, "sound_left"),
            sound_right=_optional_int(data, "sound_right"),
        )

    def normalized(self) -> "CropOffsets":
        left, right = sorted((self.left, self.right))
        top, bottom = sorted((self.top, self.bottom))
        sound_left, sound_right = self.sound_left, self.sound_right
        if sound_left is not None and sound_right is not None:
            sound_left, sound_right = sorted((sound_left, sound_right))
        return CropOffsets(left, right, top, bottom, sound_left, sound_right)

    @property
    def has_soundtrack(self) -> bool:
        return self.sound_left is not None or self.sound_right is not None


@dataclass(frozen=True)
class CropBox:
    """Rechthoek in beeldpixels. Rechter- en onderrand zijn exclusief."""

    left: int
    top: int
    right: int
    bottom: int

    @property
    def width(self) -> int:
        return self.right - self.left

    @property
    def height(self) -> int:
        return self.bottom - self.top

    def to_dict(self) -> dict:
        return {
            "left": self.left,
            "top": self.top,
            "right": self.right,
            "bottom": self.bottom,
            "width": self.width,
            "height": self.height,
        }


def offsets_from_box(perf: Perforation, box: CropBox) -> CropOffsets:
    return CropOffsets(
        left=int(box.left - perf.anchor_x),
        right=int(box.right - perf.anchor_x),
        top=int(box.top - perf.anchor_y),
        bottom=int(box.bottom - perf.anchor_y),
    )


_OPPOSITE = {"left": "right", "right": "left", "top": "bottom", "bottom": "top"}


def _aligned_opposite(
    perf: Perforation, opposite: Sequence[Perforation]
) -> Perforation | None:
    """Het gat aan de overkant dat op dezelfde beeldlijn ligt."""

    wanted = _OPPOSITE[perf.side]
    candidates = [hole for hole in opposite if hole.side == wanted]
    if not candidates:
        return None
    vertical = perf.side in ("left", "right")
    center = perf.y + perf.h / 2.0 if vertical else perf.x + perf.w / 2.0
    along = perf.h if vertical else perf.w

    def distance(hole: Perforation) -> float:
        other = hole.y + hole.h / 2.0 if vertical else hole.x + hole.w / 2.0
        return abs(other - center)

    best = min(candidates, key=distance)
    if distance(best) > max(along, best.h if vertical else best.w) * 1.5:
        return None
    return best


def _gate_limits(
    perf: Perforation, opposite: Sequence[Perforation]
) -> tuple[int, int] | None:
    """Binnenranden van de twee perforatierijen, van ankerkant naar overkant."""

    other = _aligned_opposite(perf, opposite)
    if other is None:
        return None
    if perf.side == "left":
        start, end = perf.anchor_x, other.anchor_x
    elif perf.side == "right":
        start, end = other.anchor_x, perf.anchor_x
    elif perf.side == "top":
        start, end = perf.anchor_y, other.anchor_y
    else:
        start, end = other.anchor_y, perf.anchor_y
    if end - start < 8:
        return None
    return start, end


def _fit_interval(start: int, end: int, low: int, high: int) -> tuple[int, int]:
    """Schuif het kader tussen de perforaties. Wat erover steekt, valt weg."""

    length = end - start
    room = high - low
    if room < 8 or length < 8:
        return start, end
    if start >= low and end <= high:
        return start, end
    if end > high:
        end = high
        start = end - length
    if start < low:
        start = low
        end = min(high, start + length)
    if end > high:
        end = high
    return start, end


def opposite_holes(
    rgb,
    perf: Perforation,
    *,
    band_fraction: float,
    sensitivity: float,
    edge: str = "dark",
) -> list[Perforation]:
    """Zoek de perforatie aan de overkant, ook als die rand iets lichter is.

    De gewone gevoeligheid blijft eerst gelden. Levert die geen gat op
    dezelfde beeldlijn, dan zoekt de overkant verder met een hogere
    gevoeligheid. Het anker zelf blijft op de gekozen gevoeligheid.
    """

    side = _OPPOSITE[perf.side]
    if edge == "auto":
        from .detect import resolve_edge

        edge = resolve_edge(
            rgb, side=perf.side, band_fraction=band_fraction, sensitivity=sensitivity
        )
    holes = find_perforations(
        rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity, edge=edge
    )
    if _aligned_opposite(perf, holes) is not None or edge != "dark":
        return holes
    band_limit, _border = dark_limits(sensitivity)
    if band_background(rgb, side, band_fraction) <= band_limit:
        return holes
    start = int(round(float(sensitivity)))
    for raised in range(start + 5, 101, 5):
        holes = find_perforations(
            rgb, side=side, band_fraction=band_fraction, sensitivity=raised, edge=edge
        )
        other = _aligned_opposite(perf, holes)
        if other is not None and other.w >= perf.w * 0.45 and other.h >= perf.h * 0.45:
            return holes
    return []


def second_hole(
    rgb,
    perf: Perforation,
    side: str,
    *,
    band_fraction: float,
    sensitivity: float,
    edge: str = "dark",
) -> Perforation | None:
    """Het gat voor het tweede perforatievlak, op de gekozen kant."""

    if side not in ("left", "right", "top", "bottom"):
        return None
    if side == perf.side:
        holes = find_perforations(
            rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity, edge=edge
        )
        return pitch_partner(perf, holes)
    if side == _OPPOSITE[perf.side]:
        holes = opposite_holes(
            rgb, perf, band_fraction=band_fraction, sensitivity=sensitivity, edge=edge
        )
        return _aligned_opposite(perf, holes)
    holes = find_perforations(
        rgb, side=side, band_fraction=band_fraction, sensitivity=sensitivity, edge=edge
    )
    if not holes:
        return None
    if perf.side in ("left", "right"):
        center = perf.x + perf.w / 2.0
        return min(holes, key=lambda hole: abs((hole.x + hole.w / 2.0) - center))
    center = perf.y + perf.h / 2.0
    return min(holes, key=lambda hole: abs((hole.y + hole.h / 2.0) - center))


def side_inners(
    perf: Perforation, opposite: Sequence[Perforation] | None = None
) -> tuple[int | None, int | None]:
    """Binnenrand links en rechts, als de perforatie aan een zijkant zit."""

    if perf.side not in ("left", "right"):
        return None, None
    other = _aligned_opposite(perf, opposite or ())
    if perf.side == "left":
        return perf.anchor_x, None if other is None else other.anchor_x
    return None if other is None else other.anchor_x, perf.anchor_x


def _wider_strip(width: int, room: int) -> int:
    """Maak de vulstrook een beetje breder, het beeld in."""

    if width < 2 or room < 2:
        return 0
    extra = max(4, (width + 7) // 8)
    return min(width + extra, room)


def strip_widths(
    box: CropBox, left_inner: int | None, right_inner: int | None
) -> tuple[int, int]:
    """Hoeveel van de uitsnede links en rechts over de binnenrand valt."""

    left_width = 0
    right_width = 0
    if left_inner is not None and box.left < left_inner:
        left_width = min(box.right, left_inner) - box.left
    if right_inner is not None and box.right > right_inner:
        right_width = box.right - max(box.left, right_inner)
    if left_width < 2:
        left_width = 0
    if right_width < 2:
        right_width = 0
    room = box.width - 2
    left_width = _wider_strip(left_width, room - right_width)
    right_width = _wider_strip(right_width, room - left_width)
    if left_width + right_width > box.width - 2:
        return 0, 0
    return left_width, right_width


def contain_in_perforations(
    box: CropBox, perf: Perforation, opposite: Sequence[Perforation]
) -> CropBox:
    """Houd het beeld tussen de perforaties als er aan beide kanten gaten zijn.

    De maat blijft gelijk zolang het kader tussen de binnenranden past. Alleen
    een kader dat de overkant inloopt, schuift terug of verliest dat overlappende
    stuk. Zo komt de zwarte rand niet in de plaats van het filmbeeld.
    """

    limits = _gate_limits(perf, opposite)
    if limits is None:
        return box
    low, high = limits
    if perf.side in ("left", "right"):
        left, right = _fit_interval(box.left, box.right, low, high)
        return CropBox(left, box.top, right, box.bottom)
    top, bottom = _fit_interval(box.top, box.bottom, low, high)
    return CropBox(box.left, top, box.right, bottom)


def nominal_picture_box(
    perf: Perforation,
    holes: Sequence[Perforation] | None = None,
    opposite: Sequence[Perforation] | None = None,
) -> CropBox:
    """Eerste voorstel voor één filmbeeld.

    Op echte 16mm zit de perforatie op de beeldlijn, niet midden in het beeld.
    Staan er twee gaten op de scan, dan komt het kader ertussen. Met één gat
    blijft het voorstel gecentreerd op dat gat; dat is alleen een beginpunt.
    """

    between = _picture_between_holes(perf, holes or ())
    box = between if between is not None else _centered_picture_box(perf)
    limits = _gate_limits(perf, opposite or ())
    if limits is None:
        return box
    low, high = limits
    if perf.side in ("left", "right"):
        return CropBox(low, box.top, high, box.bottom)
    return CropBox(box.left, low, box.right, high)


def _centered_picture_box(perf: Perforation) -> CropBox:
    if perf.side in ("left", "right"):
        along = perf.h
        across = perf.w
    else:
        along = perf.w
        across = perf.h
    # Een smal hoog gat volgt de steek in de lengte, maar niet de breedte
    # van een gewoon 16mm-gat. Het eerste kader wordt dan uit de lengte afgeleid.
    if along > across * 1.8:
        across = along * (_PERF_ACROSS_MM / _PERF_ALONG_MM)
    frame_along = max(1, int(round(along * FRAME_ALONG_PER_PERF)))
    frame_across = max(1, int(round(across * FRAME_ACROSS_PER_PERF)))
    gap = int(round(across * GAP_PER_PERF))

    if perf.side in ("left", "right"):
        center = perf.y + perf.h / 2.0
        top = int(round(center - frame_along / 2.0))
        bottom = top + frame_along
        if perf.side == "left":
            left = perf.x + perf.w + gap
            right = left + frame_across
        else:
            right = perf.x - gap
            left = right - frame_across
    else:
        center = perf.x + perf.w / 2.0
        left = int(round(center - frame_along / 2.0))
        right = left + frame_along
        if perf.side == "top":
            top = perf.y + perf.h + gap
            bottom = top + frame_across
        else:
            bottom = perf.y - gap
            top = bottom - frame_across
    return CropBox(left, top, right, bottom)


def _picture_between_holes(
    perf: Perforation,
    holes: Sequence[Perforation],
) -> CropBox | None:
    """Kader tussen twee perforaties, als de stap één filmbeeld is.

    Een vlek tussen de gaten verbreekt dat paar niet. De twee gaten zijn
    ongeveer even groot.
    """

    same = [hole for hole in holes if hole.side == perf.side]
    if len(same) < 2:
        return None
    vertical = perf.side in ("left", "right")
    along = max(1, perf.h if vertical else perf.w)
    expected = along * FRAME_ALONG_PER_PERF
    best: tuple[float, float, int, int] | None = None
    for index, first in enumerate(same):
        for second in same[index + 1 :]:
            if vertical:
                upper, lower = (first, second) if first.y <= second.y else (second, first)
                size_a, size_b = upper.h, lower.h
                pitch = (lower.y + lower.h / 2.0) - (upper.y + upper.h / 2.0)
                start = upper.y + upper.h
                end = lower.y
            else:
                upper, lower = (first, second) if first.x <= second.x else (second, first)
                size_a, size_b = upper.w, lower.w
                pitch = (lower.x + lower.w / 2.0) - (upper.x + upper.w / 2.0)
                start = upper.x + upper.w
                end = lower.x
            if min(size_a, size_b) < 8 or max(size_a, size_b) / min(size_a, size_b) > 1.4:
                continue
            if pitch <= 0 or end - start < along * 2:
                continue
            error = abs(pitch - expected) / expected
            if error > 0.35:
                continue
            anchor = perf.anchor_y if vertical else perf.anchor_x
            mid = (start + end) / 2.0
            rank = (error, abs(mid - anchor))
            if best is None or rank < best[:2]:
                best = (rank[0], rank[1], start, end)
    if best is None:
        return None
    start = best[2]
    end = best[3]
    inset = max(1, int(round(along * 0.06)))
    start += inset
    end -= inset
    if end - start < 8:
        return None
    across = _centered_picture_box(perf)
    if vertical:
        return CropBox(across.left, start, across.right, end)
    return CropBox(start, across.top, end, across.bottom)


def clamp_box(box: CropBox, width: int, height: int) -> CropBox:
    left = min(max(0, box.left), max(0, width - 1))
    top = min(max(0, box.top), max(0, height - 1))
    right = min(max(left + 1, box.right), width)
    bottom = min(max(top + 1, box.bottom), height)
    return CropBox(left, top, right, bottom)


def resolve_crop(
    perf: Perforation,
    offsets: CropOffsets,
    width: int,
    height: int,
    opposite: Sequence[Perforation] | None = None,
) -> tuple[CropBox, str | None]:
    """Zet de gezekerde afstanden om naar een kader op dit frame.

    Een kader dat deels buiten beeld valt wordt geweigerd: liever een
    overgeslagen frame dan een afgesneden beeld dat niet meer klopt.
    """

    locked = offsets.normalized()
    left = perf.anchor_x + locked.left
    top = perf.anchor_y + locked.top
    right = perf.anchor_x + locked.right
    bottom = perf.anchor_y + locked.bottom
    raw_w = right - left
    raw_h = bottom - top
    if raw_w < 8 or raw_h < 8:
        return CropBox(0, 0, 0, 0), "De uitsnede is te klein."

    clamped = CropBox(
        left=max(0, left),
        top=max(0, top),
        right=min(width, right),
        bottom=min(height, bottom),
    )
    slack_x = max(4, int(round(raw_w * 0.01)))
    slack_y = max(4, int(round(raw_h * 0.01)))
    if clamped.width < raw_w - slack_x or clamped.height < raw_h - slack_y:
        return clamped, "De uitsnede valt deels buiten het beeld."
    if clamped.width < 8 or clamped.height < 8:
        return clamped, "De uitsnede valt buiten het beeld."
    return clamped, None


def soundtrack_is_vertical(side: str) -> bool:
    """Een perforatie aan de zijkant hoort bij een verticale geluidsstrook."""

    return side in ("left", "right")


def nominal_soundtrack_box(perf: Perforation, width: int, height: int) -> CropBox:
    """Smalle strook aan de rand tegenover de perforatie.

    Dit is alleen een beginpunt. De lijnen die de gebruiker zet, blijven vast.
    """

    picture = nominal_picture_box(perf)
    if soundtrack_is_vertical(perf.side):
        across = max(1, perf.w)
        track = max(8, int(round(across * TRACK_WIDTH_PER_PERF)))
        margin = max(2, int(round(across * TRACK_MARGIN_PER_PERF)))
        if perf.side == "left":
            right = width - margin
            left = right - track
        else:
            left = margin
            right = left + track
        left, right = _fit_span(left, right, width)
        return CropBox(left, picture.top, right, picture.bottom)
    across = max(1, perf.h)
    track = max(8, int(round(across * TRACK_WIDTH_PER_PERF)))
    margin = max(2, int(round(across * TRACK_MARGIN_PER_PERF)))
    if perf.side == "top":
        bottom = height - margin
        top = bottom - track
    else:
        top = margin
        bottom = top + track
    top, bottom = _fit_span(top, bottom, height)
    return CropBox(picture.left, top, picture.right, bottom)


def suggest_soundtrack_box(rgb: np.ndarray, perf: Perforation) -> CropBox:
    """Zoek de gele of oranje optische strook, anders het geometrische beginpunt."""

    height, width = rgb.shape[:2]
    nominal = nominal_soundtrack_box(perf, width, height)
    measured = _measure_warm_track(rgb, perf)
    if measured is None:
        return nominal
    if soundtrack_is_vertical(perf.side):
        left, right = _fit_span(measured[0], measured[1], width)
        return CropBox(left, nominal.top, right, nominal.bottom)
    top, bottom = _fit_span(measured[0], measured[1], height)
    return CropBox(nominal.left, top, nominal.right, bottom)


def attach_picture_to_soundtrack(
    picture: CropBox, track: CropBox, perf: Perforation
) -> CropBox:
    """Laat het beeld doorlopen tot de buitenkant van het optische spoor.

    Er is dan één uitsnede, zonder aparte geluidsstrook.
    """

    if soundtrack_is_vertical(perf.side):
        if perf.side == "left":
            return CropBox(picture.left, picture.top, max(picture.right, track.right), picture.bottom)
        return CropBox(min(picture.left, track.left), picture.top, picture.right, picture.bottom)
    if perf.side == "top":
        return CropBox(picture.left, picture.top, picture.right, max(picture.bottom, track.bottom))
    return CropBox(picture.left, min(picture.top, track.top), picture.right, picture.bottom)


def separate_picture_from_soundtrack(
    picture: CropBox, track: CropBox, perf: Perforation
) -> CropBox:
    """Houd het beginvoorstel van het beeld uit de geluidstrack.

    De lijnen die de gebruiker daarna zet, blijven de maat.
    """

    across = perf.w if soundtrack_is_vertical(perf.side) else perf.h
    gap = max(4, int(round(across * GAP_PER_PERF * 0.35)))
    if soundtrack_is_vertical(perf.side):
        if perf.side == "left" and picture.right > track.left - gap and track.left - gap > picture.left + 8:
            return CropBox(picture.left, picture.top, track.left - gap, picture.bottom)
        if perf.side == "right" and picture.left < track.right + gap and track.right + gap < picture.right - 8:
            return CropBox(track.right + gap, picture.top, picture.right, picture.bottom)
        return picture
    if perf.side == "top" and picture.bottom > track.top - gap and track.top - gap > picture.top + 8:
        return CropBox(picture.left, picture.top, picture.right, track.top - gap)
    if perf.side == "bottom" and picture.top < track.bottom + gap and track.bottom + gap < picture.bottom - 8:
        return CropBox(picture.left, track.bottom + gap, picture.right, picture.bottom)
    return picture


def sound_offsets_from_box(perf: Perforation, box: CropBox) -> tuple[int, int]:
    """De twee geluidsafstanden, in de richting dwars op de film."""

    if soundtrack_is_vertical(perf.side):
        return int(box.left - perf.anchor_x), int(box.right - perf.anchor_x)
    return int(box.top - perf.anchor_y), int(box.bottom - perf.anchor_y)


def resolve_soundtrack(
    perf: Perforation,
    offsets: CropOffsets,
    picture: CropBox,
    width: int,
    height: int,
) -> tuple[CropBox | None, str | None]:
    """Geluidstrook met dezelfde hoogte of breedte als het filmbeeld.

    De strook schuift mee met de perforatie. Bovenaan en onderaan (of links en
    rechts) valt ze samen met het beeld, zodat de stroken later op elkaar aansluiten.
    """

    if offsets.sound_left is None and offsets.sound_right is None:
        return None, None
    if offsets.sound_left is None or offsets.sound_right is None:
        return CropBox(0, 0, 0, 0), "Zet beide lijnen van de geluidstrack."
    start, end = sorted((offsets.sound_left, offsets.sound_right))
    if soundtrack_is_vertical(perf.side):
        left = perf.anchor_x + start
        right = perf.anchor_x + end
        top = picture.top
        bottom = picture.bottom
    else:
        left = picture.left
        right = picture.right
        top = perf.anchor_y + start
        bottom = perf.anchor_y + end
    raw_w = right - left
    raw_h = bottom - top
    if raw_w < 4 or raw_h < 4:
        return CropBox(0, 0, 0, 0), "De geluidstrack is te smal."
    clamped = CropBox(
        left=max(0, left),
        top=max(0, top),
        right=min(width, right),
        bottom=min(height, bottom),
    )
    slack_x = max(2, int(round(raw_w * 0.01)))
    slack_y = max(2, int(round(raw_h * 0.01)))
    if clamped.width < raw_w - slack_x or clamped.height < raw_h - slack_y:
        return clamped, "De geluidstrack valt deels buiten het beeld."
    if clamped.width < 4 or clamped.height < 4:
        return clamped, "De geluidstrack valt buiten het beeld."
    return clamped, None


def _optional_int(data: dict, key: str) -> int | None:
    if key not in data or data[key] is None or data[key] == "":
        return None
    return int(data[key])


def _fit_span(start: int, end: int, limit: int) -> tuple[int, int]:
    start = max(0, min(start, max(0, limit - 4)))
    end = max(start + 4, min(end, limit))
    if end > limit:
        end = limit
        start = max(0, end - 4)
    return start, end


def _measure_warm_track(rgb: np.ndarray, perf: Perforation) -> tuple[int, int] | None:
    """Gele of oranje optische strook aan de kant tegenover de perforatie.

    Een variabele-oppervlakte-track heeft een donker dal tussen twee gele randen.
    Dat dal wordt overbrugd. Randcodes zijn maar een paar rijen hoog en vallen
    af. Het filmbeeld zelf valt af omdat er aan de binnenkant geen zwarte
    tussenrand zit.
    """

    red = rgb[:, :, 0].astype(np.int16)
    green = rgb[:, :, 1].astype(np.int16)
    blue = rgb[:, :, 2].astype(np.int16)
    warm = (red > 48) & (red > blue + 22) & (green > blue + 6) & (blue < 90)
    vertical = soundtrack_is_vertical(perf.side)
    across = perf.w if vertical else perf.h
    length = warm.shape[1] if vertical else warm.shape[0]
    fraction = warm.mean(axis=0) if vertical else warm.mean(axis=1)
    red_mean = red.mean(axis=0) if vertical else red.mean(axis=1)
    blue_mean = blue.mean(axis=0) if vertical else blue.mean(axis=1)
    min_width = max(6, int(round(across * 0.22)))
    gap = max(8, int(round(across * 0.55)))
    reach = max(int(round(across * 3.2)), int(round(length * 0.22)))
    if perf.side in ("left", "top"):
        zone_start = max(0, length - reach)
        zone_end = length
        inner_is_low = True
    else:
        zone_start = 0
        zone_end = min(length, reach)
        inner_is_low = False

    chosen: tuple[int, int] | None = None
    chosen_score = -1.0
    for start, end in _warm_runs(fraction, min_width, gap):
        center = (start + end) / 2.0
        if center < zone_start or center >= zone_end:
            continue
        if end - start > int(round(across * 2.8)):
            continue
        if inner_is_low:
            rebate = fraction[max(0, start - gap) : start]
        else:
            rebate = fraction[end : min(length, end + gap)]
        if rebate.size < 6 or float(np.median(rebate)) > 0.12:
            continue
        score = float(fraction[start:end].sum())
        if score > chosen_score:
            chosen = (start, end)
            chosen_score = score
    if chosen is None:
        return None
    start, end = _grow_dye_shoulders(chosen, red_mean, blue_mean)
    pad = max(2, int(round((end - start) * 0.06)))
    return max(0, start - pad), min(length, end + pad)


def _warm_runs(fraction: np.ndarray, min_width: int, gap: int) -> list[tuple[int, int]]:
    if fraction.size == 0 or float(fraction.max()) < 0.35:
        return []
    active = fraction > 0.28
    runs: list[tuple[int, int]] = []
    index = 0
    count = int(active.size)
    while index < count:
        if not active[index]:
            index += 1
            continue
        start = index
        last = index
        index += 1
        while index < count:
            if active[index]:
                last = index
                index += 1
                continue
            probe = index
            while probe < count and not active[probe] and probe - last <= gap:
                probe += 1
            if probe < count and active[probe] and probe - last <= gap:
                index = probe
                continue
            break
        end = last + 1
        core = fraction[start:end]
        warm = np.flatnonzero(core > 0.18)
        if warm.size and int(warm[-1]) - int(warm[0]) + 1 >= min_width:
            runs.append((start + int(warm[0]), start + int(warm[-1]) + 1))
        if index <= last:
            index = last + 1
    return runs


def _grow_dye_shoulders(
    span: tuple[int, int], red_mean: np.ndarray, blue_mean: np.ndarray
) -> tuple[int, int]:
    """Neem de donkere rand van de kleurstof mee, niet de zwarte filmrand."""

    start, end = span
    limit = int(red_mean.shape[0])

    def dye(index: int) -> bool:
        red = float(red_mean[index])
        blue = float(blue_mean[index])
        return blue < 55 and 14 <= red <= 190 and red > blue + 10

    while start > 0 and dye(start - 1):
        start -= 1
    while end < limit and dye(end):
        end += 1
    return start, end
