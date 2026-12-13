"""Het herstelvak vult wit en zwart met het beeld ernaast."""

from __future__ import annotations

import numpy as np

from framesnede.repair import clean_repair, fill_from_neighbor, repair_crop


def test_a_left_strip_is_mirrored_from_the_picture_on_its_right():
    image = np.zeros((12, 20, 3), dtype=np.uint8)
    image[:, 6:] = (10, 40, 80)
    image[:, :6] = (255, 255, 255)
    filled = fill_from_neighbor(image, (0, 0, 6, 12), (10, 6))
    assert filled[4, 5].tolist() == [10, 40, 80]
    assert filled[4, 0].tolist() == image[4, 11].tolist()
    assert filled[4, 8].tolist() == [10, 40, 80]


def test_a_black_band_on_top_is_filled_from_the_picture_below():
    image = np.zeros((16, 10, 3), dtype=np.uint8)
    image[5:, :] = (20, 30, 40)
    filled = fill_from_neighbor(image, (0, 0, 10, 5), (5, 10))
    assert filled[4, 3].tolist() == [20, 30, 40]
    assert filled[0, 3].tolist() == image[9, 3].tolist()
    assert filled[8, 3].tolist() == [20, 30, 40]


def test_repair_uses_distances_from_the_anchor():
    image = np.zeros((10, 18, 3), dtype=np.uint8)
    image[:, 4:] = (7, 8, 9)
    image[:, :4] = (250, 250, 250)
    filled = repair_crop(
        image,
        {"left": -4, "right": 0, "top": 0, "bottom": 10},
        anchor_x=4,
        anchor_y=0,
        origin_x=0,
        origin_y=0,
    )
    assert filled[2, 0].tolist() == [7, 8, 9]
    assert filled[2, 6].tolist() == [7, 8, 9]


def test_a_repair_needs_a_real_rectangle():
    assert clean_repair(None) is None
    assert clean_repair({"left": 1, "right": 2, "top": 0, "bottom": 8}) is None
    assert clean_repair({"left": 4, "right": 1, "top": 9, "bottom": 2}) == {
        "left": 1,
        "right": 4,
        "top": 2,
        "bottom": 9,
        "feather": 0,
    }
    assert clean_repair(
        {"left": 0, "right": 8, "top": 0, "bottom": 8, "feather": 12}
    )["feather"] == 12
    assert clean_repair(
        {"left": 0, "right": 8, "top": 0, "bottom": 8, "feather": -4}
    )["feather"] == 0


def test_a_soft_edge_fades_into_the_picture_and_keeps_the_inside():
    image = np.zeros((40, 40, 3), dtype=np.uint8)
    image[:, 12:] = (0, 0, 180)
    image[:, :12] = (255, 255, 255)
    filled = fill_from_neighbor(image, (0, 8, 12, 32), (30, 20), feather=4)
    assert filled[20, 6].tolist() == [0, 0, 180]
    edge = filled[20, 11].astype(int)
    assert edge[0] > 200
    assert edge[2] < 255
    assert filled[20, 20].tolist() == [0, 0, 180]
