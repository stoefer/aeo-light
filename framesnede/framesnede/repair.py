"""Vervang wit en zwart in de uitsnede door het beeld er vlak naast.

De gebruiker tekent een rechthoek over de perforatie of de zwarte rand die
in het beeld valt. Die rechthoek wordt gevuld met een spiegeling van de
strook beeld die eraan grenst, aan de kant van het filmbeeld.
"""

from __future__ import annotations

import numpy as np


def clean_repair(raw) -> dict | None:
    """Houd een bruikbare rechthoek over, in afstanden tot de ankerhoek."""

    if not isinstance(raw, dict):
        return None
    try:
        left = int(raw["left"])
        right = int(raw["right"])
        top = int(raw["top"])
        bottom = int(raw["bottom"])
    except (KeyError, TypeError, ValueError):
        return None
    if right < left:
        left, right = right, left
    if bottom < top:
        top, bottom = bottom, top
    if right - left < 2 or bottom - top < 2:
        return None
    return {"left": left, "right": right, "top": top, "bottom": bottom}


def fill_from_neighbor(
    image: np.ndarray,
    box: tuple[int, int, int, int],
    center: tuple[float, float],
) -> np.ndarray:
    """Vervang de rechthoek door de strook beeld aan de kant van het midden.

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
                out[top:bottom, right - 1 - offset] = image[top:bottom, source]
        else:
            for offset in range(span_x):
                source = max(0, left - 1 - offset)
                out[top:bottom, left + offset] = image[top:bottom, source]
    elif toward_y >= 0:
        for offset in range(span_y):
            source = min(height - 1, bottom + offset)
            out[bottom - 1 - offset, left:right] = image[source, left:right]
    else:
        for offset in range(span_y):
            source = max(0, top - 1 - offset)
            out[top + offset, left:right] = image[source, left:right]
    return out


def repair_crop(
    image: np.ndarray,
    repair: dict,
    *,
    anchor_x: int,
    anchor_y: int,
    origin_x: int,
    origin_y: int,
) -> np.ndarray:
    """Pas het herstelvak toe op een uitsnede.

    repair staat in afstanden tot de ankerhoek van de perforatie.
    origin is de linkerbovenhoek van deze uitsnede in de oorspronkelijke scan.
    """

    height, width = image.shape[:2]
    left = anchor_x + int(repair["left"]) - origin_x
    right = anchor_x + int(repair["right"]) - origin_x
    top = anchor_y + int(repair["top"]) - origin_y
    bottom = anchor_y + int(repair["bottom"]) - origin_y
    center = (width / 2.0, height / 2.0)
    return fill_from_neighbor(image, (left, top, right, bottom), center)
