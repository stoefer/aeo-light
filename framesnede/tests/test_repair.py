"""Het herstelvak vult wit en zwart met het beeld ernaast."""

from __future__ import annotations

import numpy as np

from framesnede.repair import clean_repair, cover_side_strips, fill_from_neighbor, fill_from_source, repair_crop


def test_a_left_strip_keeps_the_picture_on_its_right_in_the_same_direction():
    image = np.zeros((12, 20, 3), dtype=np.uint8)
    image[:, 6:] = (10, 40, 80)
    image[:, :6] = (255, 255, 255)
    image[:, 6] = (1, 2, 3)
    image[:, 11] = (4, 5, 6)
    filled = fill_from_neighbor(image, (0, 0, 6, 12), (10, 6))
    assert filled[4, 0].tolist() == [1, 2, 3]
    assert filled[4, 5].tolist() == [4, 5, 6]
    assert filled[4, 8].tolist() == [10, 40, 80]


def test_a_black_band_on_top_keeps_the_picture_below_in_the_same_direction():
    image = np.zeros((16, 10, 3), dtype=np.uint8)
    image[5:, :] = (20, 30, 40)
    image[5, :] = (1, 2, 3)
    image[9, :] = (4, 5, 6)
    filled = fill_from_neighbor(image, (0, 0, 10, 5), (5, 10))
    assert filled[0, 3].tolist() == [1, 2, 3]
    assert filled[4, 3].tolist() == [4, 5, 6]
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
        "fill_perforation": True,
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


def test_a_corner_is_filled_from_the_chosen_crop():
    image = np.zeros((20, 20, 3), dtype=np.uint8)
    image[8:12, 8:12] = (9, 40, 70)
    image[0:4, 0:4] = (255, 255, 255)
    filled = fill_from_source(image, (0, 0, 4, 4), (8, 8, 12, 12))
    assert filled[1, 1].tolist() == [9, 40, 70]
    assert filled[10, 10].tolist() == [9, 40, 70]


def test_four_corner_patches_are_kept_and_a_fifth_is_dropped():
    patches = []
    for index in range(5):
        patches.append(
            {
                "left": index,
                "right": index + 6,
                "top": 0,
                "bottom": 6,
                "source_left": 10,
                "source_right": 16,
                "source_top": 10,
                "source_bottom": 16,
            }
        )
    cleaned = clean_repair({"feather": 3, "patches": patches})
    assert cleaned is not None
    assert cleaned["feather"] == 3
    assert len(cleaned["patches"]) == 4
    assert cleaned["patches"][0]["source_left"] == 10


def test_repair_crop_fills_a_corner_from_its_source():
    image = np.zeros((12, 12, 3), dtype=np.uint8)
    image[6:10, 6:10] = (4, 5, 6)
    filled = repair_crop(
        image,
        {
            "feather": 0,
            "patches": [
                {
                    "left": -2,
                    "right": 2,
                    "top": -2,
                    "bottom": 2,
                    "source_left": 4,
                    "source_right": 8,
                    "source_top": 4,
                    "source_bottom": 8,
                }
            ],
        },
        anchor_x=2,
        anchor_y=2,
        origin_x=0,
        origin_y=0,
    )
    assert filled[0, 0].tolist() == [4, 5, 6]
    assert filled[8, 8].tolist() == [4, 5, 6]


def test_a_free_fill_covers_the_marked_spot_only_inside_the_range():
    image = np.zeros((16, 20, 3), dtype=np.uint8)
    image[:, :] = (12, 40, 70)
    image[6:10, 8:12] = (250, 250, 250)
    repair = {
        "feather": 0,
        "patches": [],
        "spots": [{"left": 8, "right": 12, "top": 6, "bottom": 10}],
        "spot_feather": 0,
        "spot_from": 3,
        "spot_to": 5,
    }
    cleaned = clean_repair(repair)
    assert cleaned is not None
    assert cleaned["spots"][0]["left"] == 8
    inside = repair_crop(
        image, cleaned, anchor_x=0, anchor_y=0, origin_x=0, origin_y=0, frame_number=4
    )
    outside = repair_crop(
        image, cleaned, anchor_x=0, anchor_y=0, origin_x=0, origin_y=0, frame_number=2
    )
    assert inside[7, 9].tolist() == [12, 40, 70]
    assert outside[7, 9].tolist() == [250, 250, 250]
    assert inside[1, 1].tolist() == [12, 40, 70]


def test_a_hole_is_filled_from_a_piece_of_the_same_size():
    from framesnede.crop import CropBox
    from framesnede.repair import cover_holes

    image = np.zeros((40, 40, 3), dtype=np.uint8)
    image[:, :] = (12, 40, 70)
    image[10:22, 2:10] = (250, 250, 250)
    image[0:6, :] = (200, 10, 10)
    box = CropBox(0, 0, 40, 40)
    filled = cover_holes(
        image,
        box,
        [{"x": 2, "y": 10, "width": 8, "height": 12, "side": "left"}],
        anchor_x=10,
        anchor_y=10,
    )
    assert filled[16, 4].tolist() == [12, 40, 70]
    assert filled[2, 4].tolist() == [200, 10, 10]
    image[10:22, 30:38] = (20, 180, 40)
    kept = cover_holes(
        image,
        box,
        [{"x": 2, "y": 10, "width": 8, "height": 12, "side": "left"}],
        anchor_x=10,
        anchor_y=10,
        sources={"left": {"left": 20, "right": 28, "top": 0, "bottom": 12}},
    )
    assert kept[16, 4].tolist() == [20, 180, 40]
    assert kept[2, 4].tolist() == [200, 10, 10]


def test_a_top_hole_uses_its_own_fill_piece():
    from framesnede.crop import CropBox
    from framesnede.repair import clean_repair, cover_holes

    image = np.zeros((40, 40, 3), dtype=np.uint8)
    image[:, :] = (12, 40, 70)
    image[2:10, 12:24] = (250, 250, 250)
    image[30:38, 12:24] = (30, 90, 160)
    box = CropBox(0, 0, 40, 40)
    filled = cover_holes(
        image,
        box,
        [{"x": 12, "y": 2, "width": 12, "height": 8, "side": "top"}],
        anchor_x=10,
        anchor_y=10,
    )
    assert filled[5, 16].tolist() == [12, 40, 70]
    kept = cover_holes(
        image,
        box,
        [{"x": 12, "y": 2, "width": 12, "height": 8, "side": "top"}],
        anchor_x=10,
        anchor_y=10,
        sources={"top": {"left": 2, "right": 14, "top": 20, "bottom": 28}},
    )
    assert kept[5, 16].tolist() == [30, 90, 160]
    cleaned = clean_repair(
        {
            "feather": 0,
            "patches": [],
            "fill_perforation": True,
            "fill_top": {"left": 2, "right": 14, "top": 20, "bottom": 28},
            "fill_bottom": {"left": 2, "right": 14, "top": -8, "bottom": 0},
        }
    )
    assert cleaned is not None
    assert cleaned["fill_top"]["top"] == 20
    assert cleaned["fill_bottom"]["bottom"] == 0


def test_each_corner_keeps_its_own_fill_piece():
    from framesnede.crop import CropBox
    from framesnede.repair import clean_repair, cover_holes

    image = np.zeros((40, 40, 3), dtype=np.uint8)
    image[:, :] = (12, 40, 70)
    image[2:10, 2:10] = (250, 250, 250)
    image[28:36, 2:10] = (250, 250, 250)
    image[2:10, 20:28] = (20, 180, 40)
    image[28:36, 20:28] = (180, 40, 20)
    box = CropBox(0, 0, 40, 40)
    holes = [
        {"x": 2, "y": 2, "width": 8, "height": 8, "side": "left"},
        {"x": 2, "y": 28, "width": 8, "height": 8, "side": "left"},
    ]
    filled = cover_holes(
        image,
        box,
        holes,
        anchor_x=10,
        anchor_y=10,
        sources={
            "left-top": {"left": 10, "right": 18, "top": -8, "bottom": 0},
            "left-bottom": {"left": 10, "right": 18, "top": 18, "bottom": 26},
        },
    )
    assert filled[5, 4].tolist() == [20, 180, 40]
    assert filled[31, 4].tolist() == [180, 40, 20]
    cleaned = clean_repair(
        {
            "feather": 0,
            "patches": [],
            "fill_perforation": True,
            "fill_left_top": {"left": 10, "right": 18, "top": -8, "bottom": 0},
        }
    )
    assert cleaned is not None
    assert cleaned["fill_left_top"]["left"] == 10


def test_fill_off_keeps_the_perforation():
    from PIL import Image

    from framesnede.batch import _finish_crop
    from framesnede.crop import CropBox

    image = np.zeros((40, 40, 3), dtype=np.uint8)
    image[:, :] = (12, 40, 70)
    image[10:22, 2:10] = (250, 250, 250)
    cropped = Image.fromarray(image, mode="RGB")
    box = CropBox(0, 0, 40, 40)
    hole = {"x": 2, "y": 10, "width": 8, "height": 12, "side": "left"}
    kept = _finish_crop(
        cropped,
        box,
        {"feather": 0, "patches": [], "fill_perforation": False},
        10,
        10,
        None,
        None,
        None,
        (),
        holes=[hole],
    )
    assert clean_repair({"feather": 0, "patches": [], "fill_perforation": False})["fill_perforation"] is False
    assert list(kept.getpixel((4, 16))) == [250, 250, 250]
    filled = _finish_crop(
        cropped,
        box,
        {"feather": 4, "patches": [], "fill_perforation": True},
        10,
        10,
        None,
        None,
        None,
        (),
        holes=[hole],
    )
    assert list(filled.getpixel((4, 16))) == [12, 40, 70]


def test_side_strips_are_filled_from_the_picture_beside_them():
    image = np.zeros((10, 20, 3), dtype=np.uint8)
    image[:, 4:16] = (12, 40, 70)
    image[:, :4] = (250, 250, 250)
    image[:, 16:] = (250, 250, 250)
    filled = cover_side_strips(image, 4, 4)
    assert filled[3, 0].tolist() == [12, 40, 70]
    assert filled[3, 19].tolist() == [12, 40, 70]
    assert filled[3, 8].tolist() == [12, 40, 70]
