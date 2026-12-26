"""Standaardmaten van de filmformaten, voor de afstand tussen twee gaten."""

from __future__ import annotations

from contextvars import ContextVar

FORMATS = ("8mm", "super8", "16mm", "16mm-double", "s16mm", "35mm", "70mm")

# Steek en gat langs de film, in millimeter. 35mm en 70mm kiezen KS of BH
# aan de gemeten verhouding van het gat.
_PITCH_MM = {
    "8mm": 3.810,
    "super8": 4.234,
    "16mm": 7.620,
    "16mm-double": 7.620,
    "s16mm": 7.620,
    "35mm": 4.750,
    "70mm": 4.750,
}
_HOLE_ALONG_MM = {
    "8mm": 1.270,
    "super8": 1.143,
    "16mm": 1.270,
    "16mm-double": 1.270,
    "s16mm": 1.270,
    "35mm": 1.981,
    "70mm": 1.981,
}
_HOLE_ACROSS_MM = {
    "8mm": 1.829,
    "super8": 0.914,
    "16mm": 1.829,
    "16mm-double": 1.829,
    "s16mm": 1.829,
    "35mm": 2.794,
    "70mm": 2.794,
}
_BH_ALONG_MM = 1.854

_current = ContextVar("film_format", default="16mm")


def clean_format(name) -> str:
    text = str(name or "16mm")
    return text if text in FORMATS else "16mm"


def set_film_format(name) -> None:
    _current.set(clean_format(name))


def current_format() -> str:
    return _current.get()


def hole_along_mm(along: float, across: float, name: str | None = None) -> float:
    fmt = clean_format(name if name is not None else current_format())
    hole = _HOLE_ALONG_MM[fmt]
    if fmt in ("35mm", "70mm") and across > 0:
        ratio = along / across
        ks = _HOLE_ALONG_MM[fmt] / _HOLE_ACROSS_MM[fmt]
        bh = _BH_ALONG_MM / _HOLE_ACROSS_MM[fmt]
        if abs(ratio - bh) < abs(ratio - ks):
            hole = _BH_ALONG_MM
    return hole


def expected_pitch(along: float, across: float, name: str | None = None) -> float:
    fmt = clean_format(name if name is not None else current_format())
    hole = hole_along_mm(along, across, fmt)
    if hole <= 0:
        return 0.0
    return along * _PITCH_MM[fmt] / hole
