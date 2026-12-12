"""Tekst op de uitsnede: plaats, kleur, transparantie en bereik."""

from __future__ import annotations

from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.batch import process_folder
from framesnede.crop import CropBox, offsets_from_box
from framesnede.detect import find_perforation
from framesnede.imprint import apply_imprints, clean_imprints
from framesnede.synthetic import make_scan


def _mark(text="TITEL", place="top-left", **extra) -> dict:
    item = {
        "text": text,
        "place": place,
        "shift": 0,
        "start": 1,
        "end": 3,
        "transparency": 0,
        "color": "#ff0000",
        "size": 48,
    }
    item.update(extra)
    return item


def _red(image: np.ndarray) -> np.ndarray:
    red = image[:, :, 0].astype(int)
    green = image[:, :, 1].astype(int)
    blue = image[:, :, 2].astype(int)
    return (red > 240) & (green < 30) & (blue < 30)


def _blue(image: np.ndarray) -> np.ndarray:
    red = image[:, :, 0].astype(int)
    green = image[:, :, 1].astype(int)
    blue = image[:, :, 2].astype(int)
    return (blue > 240) & (red < 30) & (green < 30)


def test_clean_imprints_keeps_nine_and_repairs_values():
    raw = [{"text": "  een  ", "place": "nope", "color": "#abc", "transparency": 140, "start": 8, "end": 2}]
    raw.extend({"text": f"t{index}", "place": "top-left"} for index in range(10))
    cleaned = clean_imprints(raw)
    assert len(cleaned) == 9
    assert cleaned[0]["text"] == "een"
    assert cleaned[0]["place"] == "bottom-center"
    assert cleaned[0]["color"] == "#aabbcc"
    assert cleaned[0]["transparency"] == 100
    assert cleaned[0]["start"] == 2
    assert cleaned[0]["end"] == 8
    assert clean_imprints([{"text": "   "}, "nee", None]) == []


def test_text_follows_place_shift_color_and_range():
    image = Image.new("RGB", (240, 160), (0, 0, 0))
    plain = np.asarray(image)
    top = np.asarray(apply_imprints(image, clean_imprints([_mark()]), 1))
    assert _red(top[:50, :80]).any()
    assert not _red(top[90:, :]).any()

    lowered = np.asarray(apply_imprints(image, clean_imprints([_mark(shift=90)]), 1))
    assert not _red(lowered[:40, :]).any()
    assert _red(lowered[90:150, :90]).any()

    corner = np.asarray(
        apply_imprints(
            image,
            clean_imprints([_mark("EINDE", "bottom-right", color="#0000ff", size=36)]),
            1,
        )
    )
    assert _blue(corner[-70:, -90:]).any()
    assert not _blue(corner[:40, :40]).any()

    faded = apply_imprints(image, clean_imprints([_mark(transparency=100)]), 1)
    assert np.array_equal(np.asarray(faded), plain)
    outside = apply_imprints(image, clean_imprints([_mark(start=2, end=2)]), 1)
    assert np.array_equal(np.asarray(outside), plain)

    both = np.asarray(
        apply_imprints(
            image,
            clean_imprints([
                _mark("A", "top-left"),
                _mark("B", "bottom-right", color="#0000ff"),
            ]),
            2,
        )
    )
    assert _red(both[:60, :80]).any()
    assert _blue(both[-70:, -90:]).any()


def test_processing_burns_only_the_chosen_frames(tmp_path: Path):
    image, truth = make_scan()
    source = tmp_path / "scans"
    source.mkdir()
    Image.fromarray(image, mode="RGB").save(source / "a.png")
    Image.fromarray(image, mode="RGB").save(source / "b.png")
    picture = truth["picture"]
    offsets = offsets_from_box(
        find_perforation(image),
        CropBox(picture[0], picture[1], picture[2], picture[3]),
    )
    imprints = [
        _mark("TITEL", "top-left", start=2, end=2, size=72),
        _mark("EINDE", "bottom-right", color="#0000ff", start=1, end=2, size=64),
    ]
    result = process_folder(source, tmp_path / "uit", offsets, side="left", imprints=imprints)
    assert result.failed == 0
    first = np.asarray(Image.open(tmp_path / "uit" / "a.png"))
    second = np.asarray(Image.open(tmp_path / "uit" / "b.png"))
    assert not _red(first).any()
    assert _blue(first).any()
    assert _red(second).any()
    assert _blue(second).any()
