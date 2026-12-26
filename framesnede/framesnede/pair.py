"""Tweede perforatie als vast referentiepunt.

De uitsnede blijft aan het eerste anker hangen. Lukt dat gat niet, of is de
meting zwakker dan de wisselgevoeligheid, dan geldt het andere gat. Het
anker wordt dan teruggerekend met de vastgelegde afstand, zodat het kader
niet een perforatiestap verspringt.
"""

from __future__ import annotations

from .detect import SIDES, Perforation, find_perforations
from .film_format import expected_pitch


def clean_pair(raw) -> dict | None:
    """Alleen een aangezette, bruikbare koppeling. Anders None."""

    if not isinstance(raw, dict) or not raw.get("enabled"):
        return None
    side = str(raw.get("side") or "")
    if side not in SIDES:
        return None
    try:
        dx = int(round(float(raw.get("dx"))))
        dy = int(round(float(raw.get("dy"))))
        primary_w = int(round(float(raw.get("primary_w"))))
        primary_h = int(round(float(raw.get("primary_h"))))
        primary_x = float(raw.get("primary_x"))
        primary_y = float(raw.get("primary_y"))
        sensitivity = float(raw.get("sensitivity", 40))
    except (TypeError, ValueError):
        return None
    if primary_w < 4 or primary_h < 4:
        return None
    if abs(dx) < 4 and abs(dy) < 4:
        return None
    return {
        "enabled": True,
        "sensitivity": float(min(100.0, max(0.0, sensitivity))),
        "dx": dx,
        "dy": dy,
        "primary_x": float(min(1.5, max(-0.5, primary_x))),
        "primary_y": float(min(1.5, max(-0.5, primary_y))),
        "primary_w": primary_w,
        "primary_h": primary_h,
        "side": side,
    }


def side_of_hole(x: int, y: int, w: int, h: int, width: int, height: int) -> str:
    """De rand waar dit geplaatste vlak het dichtst bij ligt."""

    center_x = x + w / 2.0
    center_y = y + h / 2.0
    distances = {
        "left": center_x,
        "right": max(0.0, width - center_x),
        "top": center_y,
        "bottom": max(0.0, height - center_y),
    }
    return min(distances, key=distances.get)


def hole_from_rect(x: int, y: int, w: int, h: int, side: str) -> Perforation:
    if side == "left":
        anchor_x, anchor_y, name = x + w, y, "inner-top"
    elif side == "right":
        anchor_x, anchor_y, name = x, y, "inner-top"
    elif side == "top":
        anchor_x, anchor_y, name = x, y + h, "inner-left"
    else:
        anchor_x, anchor_y, name = x, y, "inner-left"
    return Perforation(int(x), int(y), int(w), int(h), side, 1.0, int(anchor_x), int(anchor_y), name)


def pitch_partner(primary: Perforation, holes: list[Perforation]) -> Perforation | None:
    """Het andere gat van hetzelfde filmbeeld, bij voorkeur het gat erboven."""

    vertical = primary.side in ("left", "right")
    best: tuple[tuple[float, int], Perforation] | None = None
    for hole in holes:
        if hole is primary or hole.side != primary.side:
            continue
        if vertical:
            delta = primary.anchor_y - hole.anchor_y
            along = (primary.h + hole.h) / 2.0
            across = (primary.w + hole.w) / 2.0
        else:
            delta = primary.anchor_x - hole.anchor_x
            along = (primary.w + hole.w) / 2.0
            across = (primary.h + hole.h) / 2.0
        if along < 8:
            continue
        expected = expected_pitch(along, across)
        error = abs(abs(delta) - expected) / expected
        if error > 0.45:
            continue
        rank = (error, 0 if delta > 0 else 1)
        if best is None or rank < best[0]:
            best = (rank, hole)
    if best is not None:
        return best[1]
    others = [hole for hole in holes if hole is not primary and hole.side == primary.side]
    if len(others) != 1:
        return None
    hole = others[0]
    if vertical:
        gap = abs(primary.anchor_y - hole.anchor_y)
        along = max(primary.h, hole.h)
    else:
        gap = abs(primary.anchor_x - hole.anchor_x)
        along = max(primary.w, hole.w)
    if gap < along * 1.5:
        return None
    return hole


def partner_for_placed(
    rgb,
    placed: Perforation,
    holes: list[Perforation],
    *,
    band_fraction: float,
    sensitivity: float,
    edge: str,
) -> Perforation | None:
    """Zoek het andere gat vanaf het vlak dat de gebruiker heeft gezet."""

    found = pitch_partner(placed, holes)
    if found is not None:
        return found
    wider = find_perforations(
        rgb,
        side=placed.side,
        band_fraction=band_fraction,
        sensitivity=sensitivity,
        edge=edge,
    )
    return pitch_partner(placed, wider)


def choose_reference(
    holes: list[Perforation],
    pair,
    width: int,
    height: int,
) -> tuple[Perforation | None, str]:
    """Kies het anker waarop de uitsnede blijft hangen.

    De rol is "primary" als het vastgelegde gat zelf geldt, "second" als het
    andere gat is teruggerekend naar dat anker, en "off" zonder koppeling.
    """

    lock = clean_pair(pair)
    if lock is None:
        return (holes[0] if holes else None), "off"
    same = [hole for hole in holes if hole.side == lock["side"]]
    if not same:
        return None, "none"
    primary, second = _match_vector(same, lock["dx"], lock["dy"])
    if primary is None:
        primary, second = _match_fraction(same, lock, width, height)
    limit = lock["sensitivity"] / 100.0

    def poor(hole: Perforation | None) -> bool:
        return hole is None or hole.confidence < limit

    if not poor(primary):
        return primary, "primary"
    if second is not None and not poor(second):
        return _implied(second, lock), "second"
    if primary is not None and (second is None or primary.confidence >= second.confidence):
        return primary, "primary"
    if second is not None:
        return _implied(second, lock), "second"
    return None, "none"


def _match_vector(
    holes: list[Perforation], dx: int, dy: int
) -> tuple[Perforation | None, Perforation | None]:
    pitch = max(abs(dx), abs(dy), 1)
    tolerance = max(20, int(0.28 * pitch))
    best: tuple[int, Perforation, Perforation] | None = None
    for primary in holes:
        for second in holes:
            if second is primary:
                continue
            error = abs((second.anchor_x - primary.anchor_x) - dx) + abs(
                (second.anchor_y - primary.anchor_y) - dy
            )
            if error <= tolerance and (best is None or error < best[0]):
                best = (error, primary, second)
    if best is None:
        return None, None
    return best[1], best[2]


def _match_fraction(
    holes: list[Perforation],
    lock: dict,
    width: int,
    height: int,
) -> tuple[Perforation | None, Perforation | None]:
    vertical = lock["side"] in ("left", "right")
    scale = max(1, height if vertical else width)
    origin = lock["primary_y"] if vertical else lock["primary_x"]
    delta = lock["dy"] if vertical else lock["dx"]
    second_at = origin + delta / scale
    ranked: list[tuple[float, float, Perforation]] = []
    for hole in holes:
        pos = (hole.anchor_y if vertical else hole.anchor_x) / scale
        ranked.append((abs(pos - origin), abs(pos - second_at), hole))
    if not ranked:
        return None, None
    pool = [item for item in ranked if item[0] <= item[1] + 0.02]
    primary = min(pool, key=lambda item: item[0])[2] if pool else None
    rest = [item for item in ranked if primary is None or item[2] is not primary]
    second = None
    if rest:
        nearest = min(rest, key=lambda item: item[1])
        if nearest[1] <= 0.18 or nearest[1] < nearest[0]:
            second = nearest[2]
    return primary, second


def _implied(second: Perforation, lock: dict) -> Perforation:
    anchor_x = second.anchor_x - lock["dx"]
    anchor_y = second.anchor_y - lock["dy"]
    return _hole_at_anchor(
        anchor_x,
        anchor_y,
        lock["primary_w"],
        lock["primary_h"],
        lock["side"],
        second.confidence,
    )


def _hole_at_anchor(
    anchor_x: int,
    anchor_y: int,
    w: int,
    h: int,
    side: str,
    confidence: float,
) -> Perforation:
    anchor_x = int(anchor_x)
    anchor_y = int(anchor_y)
    w = int(w)
    h = int(h)
    if side == "left":
        x, y, name = anchor_x - w, anchor_y, "inner-top"
    elif side == "right":
        x, y, name = anchor_x, anchor_y, "inner-top"
    elif side == "top":
        x, y, name = anchor_x, anchor_y - h, "inner-left"
    else:
        x, y, name = anchor_x, anchor_y, "inner-left"
    return Perforation(x, y, w, h, side, float(confidence), anchor_x, anchor_y, name)
