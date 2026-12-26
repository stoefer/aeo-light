"""De tweede perforatie houdt het kader op zijn plek als het eerste gat zwak is."""

from __future__ import annotations

import numpy as np
from PIL import Image

from framesnede.batch import _process_one
from framesnede.crop import CropOffsets, resolve_crop
from framesnede.detect import Perforation, find_perforations
from framesnede.pair import choose_reference, clean_pair, hole_from_rect, partner_for_placed, pitch_partner, side_of_hole


def _hole(x, y, w, h, side, confidence) -> Perforation:
    if side == "left":
        anchor_x, anchor_y, name = x + w, y, "inner-top"
    elif side == "right":
        anchor_x, anchor_y, name = x, y, "inner-top"
    elif side == "top":
        anchor_x, anchor_y, name = x, y + h, "inner-left"
    else:
        anchor_x, anchor_y, name = x, y, "inner-left"
    return Perforation(x, y, w, h, side, confidence, anchor_x, anchor_y, name)


def _lock(lower: Perforation, upper: Perforation, height: int, sensitivity: float) -> dict:
    return clean_pair(
        {
            "enabled": True,
            "sensitivity": sensitivity,
            "dx": upper.anchor_x - lower.anchor_x,
            "dy": upper.anchor_y - lower.anchor_y,
            "primary_x": lower.anchor_x / 1000.0,
            "primary_y": lower.anchor_y / height,
            "primary_w": lower.w,
            "primary_h": lower.h,
            "side": lower.side,
        }
    )


def test_a_disabled_pair_is_ignored():
    assert clean_pair({"enabled": False, "dx": 0, "dy": -400}) is None
    assert clean_pair({"enabled": True, "dx": 1, "dy": 1, "primary_w": 40, "primary_h": 80, "side": "left", "primary_x": 0.1, "primary_y": 0.6}) is None


def test_a_strong_lower_hole_stays_the_reference():
    lower = _hole(36, 535, 120, 84, "left", 0.82)
    upper = _hole(36, 40, 120, 84, "left", 0.9)
    lock = _lock(lower, upper, 800, 50)
    chosen, role = choose_reference([upper, lower], lock, 1000, 800)
    assert role == "primary"
    assert (chosen.anchor_x, chosen.anchor_y) == (lower.anchor_x, lower.anchor_y)


def test_sensitivity_zero_switches_only_when_the_hole_is_missing():
    lower = _hole(36, 535, 120, 84, "left", 0.15)
    upper = _hole(36, 40, 120, 84, "left", 0.95)
    lock = _lock(lower, upper, 800, 0)
    chosen, role = choose_reference([lower, upper], lock, 1000, 800)
    assert role == "primary"
    assert chosen.anchor_y == lower.anchor_y
    fallen, role = choose_reference([upper], lock, 1000, 800)
    assert role == "second"
    assert fallen.anchor_y == lower.anchor_y


def test_a_weak_lower_hole_uses_the_upper_one_without_moving_the_crop():
    lower = _hole(36, 535, 120, 84, "left", 0.2)
    upper = _hole(40, 42, 118, 82, "left", 0.88)
    lock = _lock(lower, upper, 800, 50)
    chosen, role = choose_reference([upper, lower], lock, 1000, 800)
    assert role == "second"
    assert chosen.anchor_x == upper.anchor_x - lock["dx"]
    assert chosen.anchor_y == upper.anchor_y - lock["dy"]
    offsets = CropOffsets(left=30, right=420, top=-380, bottom=-30)
    direct, problem = resolve_crop(lower, offsets, 1000, 800)
    moved, moved_problem = resolve_crop(chosen, offsets, 1000, 800)
    jumped, _ = resolve_crop(upper, offsets, 1000, 800)
    assert problem is None and moved_problem is None
    assert abs(moved.top - direct.top) <= 2
    assert abs(moved.left - direct.left) <= 2
    assert abs(jumped.top - direct.top) > 100


def test_full_sensitivity_prefers_the_more_confident_hole():
    lower = _hole(36, 535, 120, 84, "left", 0.7)
    upper = _hole(36, 40, 120, 84, "left", 0.95)
    lock = _lock(lower, upper, 800, 100)
    chosen, role = choose_reference([lower, upper], lock, 1000, 800)
    assert role == "second"
    assert chosen.anchor_y == lower.anchor_y
    stay, stay_role = choose_reference([lower, upper], _lock(lower, upper, 800, 50), 1000, 800)
    assert stay_role == "primary"
    assert stay is lower


def test_a_single_hole_near_the_upper_band_is_the_second_reference():
    lower = _hole(36, 535, 120, 84, "left", 0.8)
    upper = _hole(36, 40, 120, 84, "left", 0.8)
    lock = _lock(lower, upper, 800, 40)
    found = _hole(38, 48, 116, 80, "left", 0.6)
    chosen, role = choose_reference([found], lock, 1000, 800)
    assert role == "second"
    assert abs(chosen.anchor_y - lower.anchor_y) <= 12


def test_a_placed_hole_finds_the_other_hole_on_its_own_edge():
    image = np.zeros((600, 800, 3), dtype=np.uint8)
    image[:, :] = (70, 88, 76)
    image[:, -180:] = (176, 172, 186)
    image[40:120, 680:760] = (196, 194, 210)
    image[400:480, 680:760] = (196, 194, 210)
    placed = hole_from_rect(680, 400, 80, 80, "right")
    assert side_of_hole(680, 400, 80, 80, 800, 600) == "right"
    holes = find_perforations(image, side="right", band_fraction=0.5, sensitivity=80, edge="clear")
    partner = partner_for_placed(
        image, placed, holes, band_fraction=0.5, sensitivity=80, edge="clear"
    )
    assert partner is not None
    assert partner.y < 160


def test_pitch_partner_prefers_the_hole_above():
    lower = _hole(36, 535, 120, 84, "left", 0.8)
    upper = _hole(36, 40, 120, 84, "left", 0.8)
    stray = _hole(36, 300, 40, 30, "left", 0.4)
    assert pitch_partner(lower, [lower, stray, upper]) is upper


def test_pitch_partner_follows_the_film_format():
    from framesnede.film_format import set_film_format

    lower = _hole(36, 400, 40, 28, "left", 0.8)
    upper = _hole(36, 316, 40, 28, "left", 0.8)
    set_film_format("8mm")
    try:
        assert pitch_partner(lower, [lower, upper]) is upper
    finally:
        set_film_format("16mm")


def test_a_blanked_lower_hole_still_crops_from_the_upper_one(tmp_path):
    image = np.full((800, 1000, 3), 14, dtype=np.uint8)
    image[130:530, 220:860] = (70, 90, 60)
    image[40:124, 36:156] = (246, 246, 246)
    image[535:619, 36:156] = (246, 246, 246)
    holes = find_perforations(image, side="left")
    assert len(holes) >= 2
    lower = max(holes, key=lambda hole: hole.anchor_y)
    upper = min(holes, key=lambda hole: hole.anchor_y)
    height, width = image.shape[:2]
    lock = clean_pair(
        {
            "enabled": True,
            "sensitivity": 50,
            "dx": upper.anchor_x - lower.anchor_x,
            "dy": upper.anchor_y - lower.anchor_y,
            "primary_x": lower.anchor_x / width,
            "primary_y": lower.anchor_y / height,
            "primary_w": lower.w,
            "primary_h": lower.h,
            "side": "left",
        }
    )
    offsets = CropOffsets(left=30, right=420, top=-380, bottom=-30)
    source = tmp_path / "heel.png"
    broken_path = tmp_path / "boven.png"
    Image.fromarray(image).save(source)
    whole = _process_one(
        source, source, offsets, side="left", band_fraction=0.36, save=False, pair=lock
    )
    assert whole.ok
    assert "andere perforatie" not in whole.message
    damaged = image.copy()
    damaged[lower.y - 30 : lower.y + lower.h + 30, 0 : lower.x + lower.w + 40] = 14
    Image.fromarray(damaged).save(broken_path)
    found = find_perforations(damaged, side="left")
    assert found
    assert all(abs(hole.anchor_y - lower.anchor_y) > 80 for hole in found)
    fallback = _process_one(
        broken_path,
        broken_path,
        offsets,
        side="left",
        band_fraction=0.36,
        save=False,
        pair=lock,
    )
    assert fallback.ok
    assert "andere perforatie" in fallback.message
    assert abs(fallback.crop["top"] - whole.crop["top"]) <= 16
    assert abs(fallback.crop["left"] - whole.crop["left"]) <= 16
    assert abs(fallback.crop["bottom"] - whole.crop["bottom"]) <= 16


def test_a_taller_second_hole_still_matches_on_its_anchor():
    lower = _hole(36, 535, 120, 84, "left", 0.2)
    upper = _hole(28, 36, 128, 98, "left", 0.9)
    lock = _lock(lower, upper, 800, 50)
    chosen, role = choose_reference([upper, lower], lock, 1000, 800)
    assert role == "second"
    assert chosen.anchor_x == upper.anchor_x - lock["dx"]
    assert chosen.anchor_y == upper.anchor_y - lock["dy"]
