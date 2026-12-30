"""Automatische uitsnede kiest per frame de instelling en het kader."""

from __future__ import annotations

from pathlib import Path

import numpy as np

from framesnede.autocrop import choose_frame, pale_left_margin
from framesnede.batch import process_folder
from framesnede.crop import CropOffsets
from framesnede.images import load_frame, to_rgb8

FIXTURES = Path(__file__).parent / "fixtures"


def _rgb(name: str) -> np.ndarray:
    return to_rgb8(load_frame(FIXTURES / name))


def test_dark_default_still_finds_the_pale_pair():
    rgb = _rgb("pale-pair-cage.jpg")
    choice = choose_frame(rgb, side="left", band=0.36, sensitivity=50, edge="dark")
    assert choice is not None
    assert len(choice.holes) >= 2
    assert choice.box.left >= 200
    crop = rgb[choice.box.top : choice.box.bottom, choice.box.left : choice.box.right]
    assert pale_left_margin(crop) == 0


def test_low_sensitivity_is_raised_until_both_holes_are_found():
    rgb = _rgb("pale-pair-gram.jpg")
    choice = choose_frame(rgb, side="left", band=0.36, sensitivity=30, edge="clear")
    assert choice is not None
    assert len(choice.holes) >= 2
    assert choice.box.top >= 90
    assert choice.box.bottom <= 530


def test_offsets_that_keep_the_film_margin_are_replaced():
    rgb = _rgb("pale-pair-cage.jpg")
    shifted = CropOffsets(-90, 620, -395, -5)
    choice = choose_frame(
        rgb, side="left", band=0.36, sensitivity=50, edge="clear", offsets=shifted
    )
    assert choice is not None
    assert choice.replace_offsets
    crop = rgb[choice.box.top : choice.box.bottom, choice.box.left : choice.box.right]
    assert pale_left_margin(crop) == 0
    assert choice.box.left >= 200


def test_each_frame_keeps_its_own_crop_when_the_other_lines_still_fit():
    cage = _rgb("pale-pair-cage.jpg")
    gram = _rgb("pale-pair-gram.jpg")
    other = choose_frame(gram, side="auto", band=0.36, sensitivity=50, edge="dark")
    assert other is not None
    choice = choose_frame(
        cage,
        side="auto",
        band=0.36,
        sensitivity=50,
        edge="dark",
        offsets=other.offsets,
    )
    assert choice is not None
    assert choice.box.left >= 200
    crop = cage[choice.box.top : choice.box.bottom, choice.box.left : choice.box.right]
    assert pale_left_margin(crop) == 0


def test_auto_crop_cuts_each_pale_frame_on_its_own_picture(tmp_path):
    source = tmp_path / "bron"
    source.mkdir()
    for name in ("pale-pair-cage.jpg", "pale-pair-gram.jpg"):
        (source / name).write_bytes((FIXTURES / name).read_bytes())
    gram = choose_frame(_rgb("pale-pair-gram.jpg"), side="auto", band=0.36, sensitivity=50, edge="dark")
    assert gram is not None
    target = tmp_path / "doel"
    result = process_folder(
        source,
        target,
        gram.offsets,
        side="auto",
        band_fraction=0.36,
        sensitivity=50,
        edge="dark",
        auto_crop=True,
    )
    assert result.failed == 0
    assert result.succeeded == 2
    cage = next(item for item in result.frames if item.name == "pale-pair-cage.jpg")
    assert cage.crop["left"] >= 200
    saved = to_rgb8(load_frame(target / "pale-pair-cage.jpg"))
    assert pale_left_margin(saved) == 0
