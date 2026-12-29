"""Een gat in een doorzichtige, gekleurde filmrand."""

from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.clear_edge import clear_threshold, find_clear_perforations
from framesnede.detect import find_perforations


def _frame(base, hole, width=800, height=600):
    image = np.zeros((height, width, 3), dtype=np.uint8)
    image[:, :] = (70, 88, 76)
    image[:, :180] = base
    image[40:104, 36:126] = hole
    image[400:464, 36:126] = hole
    image[:, -28:] = (8, 12, 10)
    return image


def test_clear_threshold_drops_as_sensitivity_rises():
    assert clear_threshold(50) == 46
    assert clear_threshold(80) < clear_threshold(50)
    assert clear_threshold(20) > clear_threshold(50)


def test_green_film_base_finds_both_holes_and_anchors_the_inner_corner():
    image = _frame(base=(101, 156, 128), hole=(102, 181, 177))
    holes = find_clear_perforations(image, side="left")
    assert len(holes) == 2
    assert {hole.side for hole in holes} == {"left"}
    for hole in holes:
        assert 30 <= hole.x <= 45
        assert 80 <= hole.w <= 100
        assert 55 <= hole.h <= 75
        assert hole.anchor_x == hole.x + hole.w
        assert hole.anchor == "inner-top"
    # Het gat dichter bij het midden is het anker.
    assert holes[0].y > holes[1].y


def test_auto_prefers_the_clear_edge_over_the_soundtrack():
    image = _frame(base=(101, 156, 128), hole=(102, 181, 177))
    holes = find_perforations(image, edge="clear")
    assert holes
    assert holes[0].side == "left"
    assert find_perforations(image, side="left") == []


def test_auto_edge_follows_a_dark_frame_and_a_clear_frame():
    from framesnede.detect import resolve_edge
    from framesnede.synthetic import make_scan

    dark, _truth = make_scan()
    clear = _frame(base=(101, 156, 128), hole=(102, 181, 177))
    assert resolve_edge(dark, side="left") == "dark"
    assert resolve_edge(clear, side="left") == "clear"
    assert find_perforations(dark, side="left", edge="auto")
    assert find_perforations(clear, side="left", edge="auto")


def test_orange_film_base_uses_the_same_rule():
    image = _frame(base=(176, 108, 58), hole=(214, 198, 186))
    holes = find_clear_perforations(image, side="left")
    assert len(holes) == 2
    assert holes[0].anchor == "inner-top"


def test_rim_stays_on_the_hole_when_cream_separates_it_from_the_picture():
    """Het groene vlak dekt de perforatie, niet de filmrand tot aan het beeld."""

    height, width = 640, 900
    image = np.zeros((height, width, 3), dtype=np.uint8)
    image[:, :200] = (214, 206, 176)
    image[:, 200:] = (48, 18, 32)
    x, y, w, h = 40, 420, 110, 80
    radius = 16
    yy, xx = np.ogrid[:h, :w]
    mask = np.zeros((h, w), dtype=bool)
    mask[radius : h - radius, :] = True
    mask[:, radius : w - radius] = True
    for cy, cx in (
        (radius, radius),
        (radius, w - radius - 1),
        (h - radius - 1, radius),
        (h - radius - 1, w - radius - 1),
    ):
        mask[(yy - cy) ** 2 + (xx - cx) ** 2 <= radius ** 2] = True
    patch = image[y : y + h, x : x + w]
    patch[mask] = (248, 248, 246)
    holes = find_clear_perforations(image, side="left")
    assert len(holes) == 1
    hole = holes[0]
    assert abs(hole.x - x) <= 3
    assert abs(hole.y - y) <= 3
    assert abs((hole.x + hole.w) - (x + w)) <= 4
    assert abs((hole.y + hole.h) - (y + h)) <= 4
    assert hole.x + hole.w < 200


def test_high_sensitivity_still_finds_a_pale_hole_in_a_light_border():
    image = _frame(base=(176, 172, 186), hole=(196, 194, 210))
    holes = find_clear_perforations(image, side="left", sensitivity=100)
    assert len(holes) == 2


def _pale_scan_with_dark_margin():
    """Lichte filmrand, donkere scanrand links, zwakke gaten, één gat afgesneden."""

    height, width = 768, 1024
    image = np.zeros((height, width, 3), dtype=np.uint8)
    image[:, :] = (22, 18, 20)
    film = (177, 172, 186)
    hole = (196, 192, 210)
    image[:, :200] = film
    image[:, 840:] = film
    image[:, :36] = (110, 104, 112)
    image[6:86, 78:196] = hole
    image[490:566, 76:198] = hole
    image[0:78, 864:984] = hole
    image[480:562, 862:986] = hole
    return image


def test_pale_holes_beside_a_dark_scan_margin_are_found_as_a_pair():
    image = _pale_scan_with_dark_margin()
    for side in ("left", "right"):
        for sensitivity, band in ((50, 0.36), (100, 0.50)):
            holes = find_clear_perforations(
                image, side=side, band_fraction=band, sensitivity=sensitivity
            )
            assert len(holes) >= 2, (side, sensitivity, band, holes)
            assert {hole.side for hole in holes} == {side}


def test_a_hole_cut_by_the_scan_edge_is_not_the_anchor():
    image = _pale_scan_with_dark_margin()
    holes = find_clear_perforations(image, side="right", sensitivity=80)
    assert len(holes) >= 2
    assert holes[0].y > 100
    assert holes[0].y + holes[0].h < image.shape[0] - 2


def test_automatic_side_keeps_the_left_hole_when_the_picture_has_a_bright_pair():
    """Kant Automatisch. Op het ene frame liggen twee lichte vlekken rechts
    op de perforatiesteek. Het echte gat zit links, dichter bij de scanrand.
    """

    root = Path(__file__).parent / "fixtures"
    for name in ("pale-hole-core.jpg", "pale-hole-full.jpg"):
        image = np.asarray(Image.open(root / name).convert("RGB"))
        for sensitivity in (50, 60, 70):
            holes = find_perforations(
                image,
                side="auto",
                edge="clear",
                band_fraction=0.36,
                sensitivity=sensitivity,
            )
            assert holes, (name, sensitivity)
            assert {hole.side for hole in holes} == {"left"}, (name, sensitivity, holes)
            assert holes[0].anchor_x >= 155, (name, sensitivity, holes[0])


def test_a_bright_core_does_not_leave_the_anchor_inside_the_hole():
    """Twee gave frames van dezelfde film. Op het ene blijft de strenge
    drempel bij de kern van het gat. Het anker hoort toch op de binnenrand,
    anders schuift de uitsnede en blijft het frame zonder foutmelding.
    """

    root = Path(__file__).parent / "fixtures"
    anchors = []
    for name in ("pale-hole-core.jpg", "pale-hole-full.jpg"):
        image = np.asarray(Image.open(root / name).convert("RGB"))
        holes = find_clear_perforations(image, side="left", band_fraction=0.36, sensitivity=50)
        assert holes, name
        hole = holes[0]
        # Het gat loopt tot vlak voor het beeld. De kern alleen eindigt rond x=99.
        assert hole.w >= 100, (name, hole)
        assert hole.anchor_x >= 155, (name, hole)
        assert hole.anchor_x <= 172, (name, hole)
        anchors.append(hole.anchor_x)
    assert abs(anchors[0] - anchors[1]) <= 4, anchors


def test_pale_pair_keeps_one_frame_between_both_holes():
    """Op deze 16mm-scan is het bovenste gat zwakker. Bij gevoeligheid 50
    horen beide gaten gevonden te worden, en het groene vlak blijft op het
    gat. Het kader hoort tussen de twee gaten, niet over de beeldlijn.
    """

    from framesnede.crop import (
        clamp_box,
        nominal_picture_box,
        separate_picture_from_soundtrack,
        suggest_soundtrack_box,
    )

    root = Path(__file__).parent / "fixtures"
    for name in ("pale-pair-cage.jpg", "pale-pair-gram.jpg", "pale-hole-full.jpg"):
        image = np.asarray(Image.open(root / name).convert("RGB"))
        holes = find_perforations(
            image,
            side="left",
            edge="clear",
            band_fraction=0.36,
            sensitivity=50,
        )
        assert len(holes) >= 2, (name, holes)
        assert {hole.side for hole in holes} == {"left"}
        for hole in holes:
            assert hole.x >= 40, (name, hole)
            assert hole.anchor_x >= 155, (name, hole)
            assert hole.w <= 130, (name, hole)
            assert hole.h <= 100, (name, hole)
        picture = nominal_picture_box(holes[0], holes)
        sound = suggest_soundtrack_box(image, holes[0])
        sound = type(sound)(sound.left, picture.top, sound.right, picture.bottom)
        box = clamp_box(
            separate_picture_from_soundtrack(picture, sound, holes[0]),
            image.shape[1],
            image.shape[0],
        )
        assert 90 <= box.top <= 140, (name, box)
        assert 470 <= box.bottom <= 530, (name, box)
        assert box.left >= 200, (name, box)
        assert box.right <= 860, (name, box)


def test_right_edge_anchors_the_inner_side():
    image = np.ascontiguousarray(_frame(base=(101, 156, 128), hole=(102, 181, 177))[:, ::-1])
    holes = find_clear_perforations(image, side="right")
    assert len(holes) == 2
    assert holes[0].side == "right"
    assert holes[0].anchor_x == holes[0].x
    assert holes[0].anchor == "inner-top"
