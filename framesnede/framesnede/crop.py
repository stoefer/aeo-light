"""Uitsnede die vastzit aan één hoek van de perforatie.

De vier lijnen worden bewaard als afstanden tot die ankerhoek. Verschuift de
perforatie op het volgende frame, dan schuiven de lijnen evenveel mee. De
afstand tot de rand, en dus ook de grootte van het kader, blijft gelijk.
"""

from __future__ import annotations

from dataclasses import dataclass

from .detect import Perforation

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

    def to_dict(self) -> dict:
        return {
            "left": self.left,
            "right": self.right,
            "top": self.top,
            "bottom": self.bottom,
        }

    @classmethod
    def from_dict(cls, data: dict) -> "CropOffsets":
        return cls(
            left=int(data["left"]),
            right=int(data["right"]),
            top=int(data["top"]),
            bottom=int(data["bottom"]),
        )

    def normalized(self) -> "CropOffsets":
        left, right = sorted((self.left, self.right))
        top, bottom = sorted((self.top, self.bottom))
        return CropOffsets(left, right, top, bottom)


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


def nominal_picture_box(perf: Perforation) -> CropBox:
    """Eerste voorstel voor het filmkader, gecentreerd op de perforatie."""

    if perf.side in ("left", "right"):
        along = perf.h
        across = perf.w
    else:
        along = perf.w
        across = perf.h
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
