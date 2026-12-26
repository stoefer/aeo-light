"""De uitsnede moet met de perforatie mee bewegen en hetzelfde beeld houden."""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.batch import process_folder, scan_folder
from framesnede.crop import (
    CropBox,
    CropOffsets,
    attach_picture_to_soundtrack,
    contain_in_perforations,
    nominal_picture_box,
    offsets_from_box,
    opposite_holes,
    resolve_crop,
    second_hole,
    separate_picture_from_soundtrack,
    side_inners,
    strip_widths,
    suggest_soundtrack_box,
)
from framesnede.detect import (
    Perforation,
    adjust_perforation,
    cover_perforation_rim,
    dark_limits,
    find_perforation,
    find_perforations,
    manual_perforation,
    pad_values,
)
from framesnede.images import list_frames
from framesnede.synthetic import DEMO_SHIFTS, make_scan, perforation_from_truth


def test_sharp_hole_is_measured_exactly():
    image, truth = make_scan()
    found = find_perforation(image)
    assert found is not None
    assert (found.x, found.y, found.w, found.h) == truth["perf"]
    assert found.side == "left"
    assert (found.anchor_x, found.anchor_y) == truth["anchor"]
    assert found.confidence > 0.5


def test_two_holes_put_the_frame_between_them():
    image = np.full((800, 1000, 3), 14, dtype=np.uint8)
    hole = (246, 246, 246)
    image[130:530, 220:860] = (70, 90, 60)
    image[40:124, 36:156] = hole
    image[535:619, 36:156] = hole
    holes = find_perforations(image, side="left")
    assert len(holes) >= 2
    box = nominal_picture_box(holes[0], holes)
    upper = min(holes, key=lambda item: item.y)
    lower = max(holes, key=lambda item: item.y)
    assert box.top >= upper.y + upper.h - 4
    assert box.bottom <= lower.y + 4
    assert box.height > 200
    assert box.left > upper.x + upper.w


def test_perforations_on_both_sides_keep_the_black_edge_out_of_the_frame():
    image = np.full((768, 1024, 3), 12, dtype=np.uint8)
    image[170:540, 170:800] = (90, 120, 70)
    image[70:152, 40:160] = 246
    image[548:630, 40:160] = 246
    image[72:154, 830:950] = 246
    image[550:632, 830:950] = 246
    left = find_perforations(image, side="left")
    right = find_perforations(image, side="right")
    assert len(left) >= 2
    assert len(right) >= 2
    box = nominal_picture_box(left[0], left, right)
    far = min(hole.anchor_x for hole in right)
    assert box.left >= left[0].anchor_x - 2
    assert box.right <= far + 2
    assert box.left < 200
    assert box.right > 780

    overlapping = CropBox(300, 180, 900, 530)
    fitted = contain_in_perforations(overlapping, left[0], right)
    assert fitted.right <= far
    assert fitted.width == overlapping.width
    assert fitted.left < overlapping.left

    offsets = offsets_from_box(left[0], overlapping)
    resolved, problem = resolve_crop(
        left[0], offsets, image.shape[1], image.shape[0], right
    )
    assert problem is None
    assert resolved.right == overlapping.right
    assert resolved.left == overlapping.left


def test_side_strips_reach_a_little_past_the_inner_edge():
    box = CropBox(10, 0, 110, 40)
    left_width, right_width = strip_widths(box, 30, 90)
    assert left_width == 24
    assert right_width == 24
    assert strip_widths(box, 10, 110) == (0, 0)


def test_a_lighter_opposite_edge_still_gives_the_left_inner_edge():
    image = np.full((768, 1024, 3), 12, dtype=np.uint8)
    image[:, :360] = 62
    image[170:540, 170:800] = (90, 120, 70)
    image[70:152, 40:160] = 246
    image[548:630, 40:160] = 246
    image[72:154, 830:950] = 246
    image[550:632, 830:950] = 246
    assert find_perforations(image, side="left") == []
    right = find_perforations(image, side="right")
    assert right
    found = opposite_holes(image, right[0], band_fraction=0.36, sensitivity=50)
    assert found
    left_inner, right_inner = side_inners(right[0], found)
    assert left_inner is not None
    assert right_inner == right[0].anchor_x
    assert left_inner < 200


def test_second_outline_follows_the_chosen_side():
    image = np.full((768, 1024, 3), 12, dtype=np.uint8)
    image[170:540, 170:800] = (90, 120, 70)
    image[70:152, 40:160] = 246
    image[548:630, 40:160] = 246
    image[72:154, 830:950] = 246
    image[550:632, 830:950] = 246
    image[18:168, 460:564] = 246
    left = find_perforations(image, side="left")
    assert left
    opposite = second_hole(image, left[0], "right", band_fraction=0.36, sensitivity=50)
    assert opposite is not None
    assert opposite.side == "right"
    assert opposite.x > 800
    same = second_hole(image, left[0], "left", band_fraction=0.36, sensitivity=50)
    assert same is not None
    assert same.side == "left"
    assert abs(same.y - left[0].y) > 200
    top = second_hole(image, left[0], "top", band_fraction=0.36, sensitivity=50)
    assert top is not None
    assert top.side == "top"
    assert top.y < 140
    padded = adjust_perforation(opposite, (2, 1, 3, 4), image.shape[1], image.shape[0])
    assert padded.anchor_x == opposite.anchor_x - 2


def test_a_hole_joined_to_the_bright_picture_is_still_found():
    image = np.full((768, 1024, 3), 16, dtype=np.uint8)
    # Helder genoeg om aan het gat vast te plakken, te zwak om zelf een gat te zijn.
    image[430:590, 160:470] = (112, 118, 104)
    image[470:554, 48:168] = 248
    image[500:530, 168:200] = 112
    found = find_perforations(image, side="left")
    assert found, "het gat moet loskomen van het heldere beeld"
    hole = found[0]
    assert abs(hole.x - 48) <= 6
    assert abs(hole.y - 470) <= 8
    assert 100 <= hole.w <= 140
    assert 70 <= hole.h <= 100


def test_two_holes_on_a_bright_edge_stay_in_frame():
    image = np.full((768, 1024, 3), 16, dtype=np.uint8)
    image[:, 30:48] = 150
    image[12:96, 40:168] = 248
    image[500:584, 40:168] = 248
    image[100:124, 44:100] = 190
    image[680:760, 500:555] = 210
    image[:, 900:1000] = (220, 180, 40)
    found = find_perforations(image)
    assert found, "beide perforaties moeten gevonden worden"
    assert found[0].side == "left"
    assert len(found) >= 2
    box = nominal_picture_box(found[0], found)
    assert 0 <= box.top < box.bottom <= image.shape[0]
    assert box.left > max(hole.x for hole in found)
    resolved, problem = resolve_crop(
        found[0], offsets_from_box(found[0], box), image.shape[1], image.shape[0]
    )
    assert problem is None
    assert resolved.top >= 0


def test_attached_picture_includes_the_soundtrack():
    image, _ = make_scan(soundtrack=True)
    found = find_perforations(image, side="left")
    assert found
    picture = nominal_picture_box(found[0], found)
    track = suggest_soundtrack_box(image, found[0])
    attached = attach_picture_to_soundtrack(picture, track, found[0])
    assert attached.left == picture.left
    assert attached.top == picture.top
    assert attached.bottom == picture.bottom
    assert attached.right == max(picture.right, track.right)
    assert attached.right > picture.right


def test_a_soft_hole_on_a_dark_frame_is_not_rejected():
    image = np.full((768, 1024, 3), 18, dtype=np.uint8)
    image[80:470, 180:820] = (28, 36, 48)
    image[470:554, 48:168] = 248
    for row, value in enumerate(range(220, 40, -10)):
        image[554 + row, 48:168] = value
    found = find_perforations(image, side="left", sensitivity=25)
    assert found, "de gloed rond het gat mag de donkere rand niet verbergen"
    assert abs(found[0].x - 48) <= 12
    assert abs(found[0].y - 470) <= 12


def test_a_hole_inside_a_tall_bright_blob_is_still_found():
    image = np.full((768, 1024, 3), 16, dtype=np.uint8)
    image[150:620, 155:420] = (118, 124, 108)
    image[470:554, 48:168] = 248
    image[500:530, 168:190] = 130
    found = find_perforations(image, side="left")
    assert found, "het gat moet loskomen uit de hoge vlek"
    hole = found[0]
    assert abs(hole.x - 48) <= 8
    assert abs(hole.y - 470) <= 10
    assert 100 <= hole.w <= 145
    assert 70 <= hole.h <= 110


def test_an_orange_edge_letter_beside_the_hole_is_ignored():
    image = np.full((768, 1024, 3), 18, dtype=np.uint8)
    image[470:554, 48:164] = 246
    # De letter bedekt een deel van de rand boven het gat, niet de hele strook.
    image[448:466, 50:108] = (210, 130, 28)
    found = find_perforations(image, side="left")
    assert found, "een randletter mag het gat niet verbergen"
    hole = found[0]
    assert abs(hole.x - 48) <= 6
    assert abs(hole.y - 470) <= 8
    assert 100 <= hole.w <= 140


def test_a_faded_hole_joined_underneath_is_still_found():
    image = np.full((768, 1024, 3), 8, dtype=np.uint8)
    image[8:90, 48:164] = 145
    image[486:568, 48:164] = 145
    # De vlek onder het gat maakt de component langer en ijler.
    image[560:640, 90:210] = 112
    found = find_perforations(image, side="left")
    assert len(found) >= 2, "het verschoten gat onderaan moet ook gevonden worden"
    lower = max(found, key=lambda hole: hole.y)
    assert abs(lower.x - 48) <= 8
    assert abs(lower.y - 486) <= 12
    assert 100 <= lower.w <= 140
    assert 70 <= lower.h <= 100


def test_a_dim_hole_beside_a_snowy_picture_is_still_found():
    image = np.full((768, 1024, 3), 8, dtype=np.uint8)
    # Het sneeuwbeeld zit net onder het doffe gat en raakt het zonder kier.
    image[90:470, 164:900] = 108
    image[566:740, 164:900] = 108
    image[8:90, 48:164] = 152
    image[484:566, 48:164] = 152
    image[:, 930:1024] = 210
    found = find_perforations(image, side="left")
    assert len(found) >= 2, "beide doffe gaten moeten gevonden worden"
    for hole in found[:2]:
        assert hole.x < 70
        assert 100 <= hole.w <= 140
        assert 70 <= hole.h <= 100
    auto = find_perforations(image)
    assert auto and auto[0].side == "left"
    assert len(auto) >= 2


def test_a_hole_against_a_bright_frame_line_is_still_found():
    image = np.full((768, 1024, 3), 16, dtype=np.uint8)
    image[16:100, 48:168] = 246
    image[496:578, 48:168] = 246
    # Het beeld onder het gat loopt tot in de kolommen van de perforatie.
    image[578:700, 40:700] = 150
    image[200:470, 190:800] = (40, 46, 38)
    # Een donkere vlek in het gat mag het vlak niet tot een hoek krimpen.
    image[520:560, 48:100] = 18
    found = find_perforations(image, side="left")
    assert len(found) >= 2
    lower = max(found, key=lambda hole: hole.y)
    assert abs(lower.x - 48) <= 8
    assert abs(lower.y - 496) <= 12
    assert lower.w >= 100
    assert lower.h >= 70


def test_a_square_hole_on_the_frame_line_is_still_found():
    image = np.full((720, 960, 3), 14, dtype=np.uint8)
    image[400:680, 150:820] = (36, 78, 48)
    image[300:420, 36:156] = 242
    found = find_perforation(image, side="left")
    assert found is not None
    assert abs(found.x - 36) <= 4
    assert abs(found.y - 300) <= 8
    assert found.w > 80 and found.h > 70


def test_a_tall_narrow_cyan_hole_is_the_perforation():
    """Sommige scans hebben een cyan gat dat hoger is dan breed."""

    image = np.full((768, 1024, 3), 8, dtype=np.uint8)
    image[40:720, 220:980] = (120, 48, 32)
    image[300:420, 500:680] = (230, 230, 220)
    image[91:179, 126:158] = (150, 235, 220)
    image[599:687, 126:158] = (150, 235, 220)
    found = find_perforations(image, side="left")
    assert len(found) >= 2
    for hole in found[:2]:
        assert 110 <= hole.x <= 145
        assert 20 <= hole.w <= 50
        assert hole.h > hole.w * 2
    box = nominal_picture_box(found[0], found)
    assert 160 < box.top < 220
    assert 560 < box.bottom < 640
    assert box.left > found[0].x + found[0].w
    assert box.width > 400
    auto = find_perforations(image)
    assert auto and auto[0].side == "left"


def test_a_wide_blob_does_not_replace_the_sprocket_row():
    """Een breder vlekje in het beeld mag de smalle perforatierij niet wissen."""

    image = np.full((768, 1024, 3), 8, dtype=np.uint8)
    image[40:720, 220:980] = (120, 48, 32)
    image[370:490, 250:390] = 10
    image[400:450, 280:356] = (240, 240, 230)
    image[91:179, 126:158] = (150, 235, 220)
    image[599:687, 126:158] = (150, 235, 220)
    found = find_perforations(image, side="left")
    assert len(found) >= 2
    assert found[0].x < 160
    assert found[0].h > found[0].w * 2
    box = nominal_picture_box(found[0], found)
    resolved, problem = resolve_crop(
        found[0], offsets_from_box(found[0], box), image.shape[1], image.shape[0]
    )
    assert problem is None
    assert resolved.bottom <= image.shape[0]


def test_a_sprocket_pair_beats_a_bright_patch_on_another_edge():
    """Een lichte vlek aan een andere rand mag de perforatierij niet verdringen."""

    image = np.full((768, 1024, 3), 8, dtype=np.uint8)
    image[40:720, 220:980] = (120, 48, 32)
    image[0:50, 460:570] = (245, 245, 235)
    image[91:179, 126:158] = (150, 235, 220)
    image[599:687, 126:158] = (150, 235, 220)
    found = find_perforations(image)
    assert found
    assert found[0].side == "left"
    assert len(found) >= 2
    assert found[0].x < 160
    box = nominal_picture_box(found[0], found)
    resolved, problem = resolve_crop(
        found[0], offsets_from_box(found[0], box), image.shape[1], image.shape[0]
    )
    assert problem is None
    assert resolved.width > 400


def test_suggestion_lands_on_the_picture():
    image, truth = make_scan()
    found = find_perforation(image)
    box = nominal_picture_box(found)
    assert (box.left, box.top, box.right, box.bottom) == truth["picture"]


def test_locked_distance_survives_shift_on_every_side():
    for side, size in (
        ("left", (1400, 960)),
        ("right", (1400, 960)),
        ("top", (1200, 1500)),
        ("bottom", (1200, 1500)),
    ):
        crops = []
        offsets = None
        for shift in ((0, 0), (14, -8), (-6, 11)):
            image, truth = make_scan(width=size[0], height=size[1], side=side, shift=shift)
            found = find_perforation(image, side=side)
            assert found is not None, side
            assert (found.x, found.y, found.w, found.h) == truth["perf"]
            if offsets is None:
                picture = truth["picture"]
                from framesnede.crop import CropBox

                offsets = offsets_from_box(
                    found,
                    CropBox(picture[0], picture[1], picture[2], picture[3]),
                )
            box, problem = resolve_crop(found, offsets, image.shape[1], image.shape[0])
            assert problem is None, (side, problem)
            crops.append(image[box.top : box.bottom, box.left : box.right])
        assert crops[1].shape == crops[0].shape
        assert np.array_equal(crops[1], crops[0])
        assert np.array_equal(crops[2], crops[0])


def test_rounded_hole_stays_within_one_pixel():
    image, truth = make_scan(rounded=True)
    found = find_perforation(image)
    assert found is not None
    tx, ty, tw, th = truth["perf"]
    assert abs(found.x - tx) <= 1
    assert abs(found.y - ty) <= 1
    assert abs(found.w - tw) <= 2
    assert abs(found.h - th) <= 2


def test_green_box_covers_the_soft_rim_and_stops_at_the_film():
    """Een inset kern moet tot de rand van het gat groeien, niet de film in."""

    height, width = 420, 560
    gray = np.full((height, width), 186, dtype=np.uint8)
    gray[:, 220:] = 28
    x, y, w, h = 48, 150, 96, 72
    gray[y : y + h, x : x + w] = 246
    # Zachte rand: buiten dim, tegen de kern aan bijna even helder als het gat.
    for step in range(8):
        level = 190 + step * 7
        gray[y + step, x + step : x + w - step] = level
        gray[y + h - 1 - step, x + step : x + w - step] = level
        gray[y + step : y + h - step, x + step] = level
        gray[y + step : y + h - step, x + w - 1 - step] = level
    inset = 14
    found = cover_perforation_rim(
        gray, x + inset, y + inset, w - 2 * inset, h - 2 * inset, "left"
    )
    fx, fy, fw, fh = found
    # De buitenste pixels liggen al tegen de film aan en horen er niet meer bij.
    assert abs(fx - x) <= 5
    assert abs(fy - y) <= 5
    assert abs((fx + fw) - (x + w)) <= 5
    assert abs((fy + fh) - (y + h)) <= 5
    assert fx >= x - 1
    assert fy >= y - 1
    assert fx + fw <= x + w + 1
    assert fy + fh <= y + h + 1


def test_ignores_edge_marks_specks_and_a_bright_window():
    image, truth = make_scan(specks=True, edge_mark=True, decoy=True, seed=3)
    found = find_perforation(image)
    assert found is not None
    assert (found.x, found.y, found.w, found.h) == truth["perf"]


def test_noise_keeps_the_same_crop():
    crops = []
    offsets = None
    for shift in ((0, 0), (10, -6), (-4, 9)):
        image, truth = make_scan(shift=shift, noise=6, seed=4 + shift[0])
        found = find_perforation(image)
        assert found is not None
        tx, ty, tw, th = truth["perf"]
        assert abs(found.x - tx) <= 2
        assert abs(found.y - ty) <= 2
        assert abs((found.x + found.w) - (tx + tw)) <= 2
        assert abs((found.y + found.h) - (ty + th)) <= 2
        if offsets is None:
            from framesnede.crop import CropBox

            picture = truth["picture"]
            # Zet de lijnen op het echte kader via het gemeten anker.
            # Een vaste meetfout zit dan in de afstand en mag niet per frame wijzigen.
            offsets = offsets_from_box(
                found, CropBox(picture[0], picture[1], picture[2], picture[3])
            )
        box, problem = resolve_crop(found, offsets, image.shape[1], image.shape[0])
        assert problem is None
        crops.append(image[box.top : box.bottom, box.left : box.right])
    # Ruis maakt de pixels zelf anders; de kaderpositie t.o.v. het echte beeld
    # mag hoogstens een paar pixels schuiven.
    assert abs(crops[1].shape[1] - crops[0].shape[1]) <= 4
    assert abs(crops[1].shape[0] - crops[0].shape[0]) <= 4


def test_sensitivity_moves_the_black_edge_limit():
    assert dark_limits(50) == (58.0, 78.0)

    light, truth = make_scan(border=90)
    assert find_perforation(light, side="left") is None
    found = find_perforation(light, side="left", sensitivity=100)
    assert found is not None
    assert abs(found.x - truth["perf"][0]) <= 4
    assert abs(found.y - truth["perf"][1]) <= 4

    strict, _ = make_scan(border=40)
    assert find_perforation(strict, side="left") is not None
    assert find_perforation(strict, side="left", sensitivity=0) is None


def test_scan_lists_a_frame_without_a_hole_and_writes_nothing(tmp_path: Path):
    source = tmp_path / "scans"
    source.mkdir()
    good, _ = make_scan()
    empty, _ = make_scan(hole=None)
    Image.fromarray(good, mode="RGB").save(source / "goed.png")
    Image.fromarray(empty, mode="RGB").save(source / "leeg.png")
    found = find_perforation(good, side="left")
    assert found is not None
    box = nominal_picture_box(found)
    offsets = offsets_from_box(found, box)
    result = scan_folder(source, offsets, side="left")
    assert result.failed == 1
    assert result.succeeded == 1
    assert result.failures[0].name == "leeg.png"
    assert not (source / "framesnede-rapport.json").exists()
    assert sorted(path.name for path in source.iterdir()) == ["goed.png", "leeg.png"]
    assert result.checked == ["goed.png", "leeg.png"]
    skipped = scan_folder(source, offsets, side="left", skip_names={"goed.png"})
    assert skipped.checked == ["leeg.png"]
    assert skipped.failed == 1
    assert skipped.cancelled is False


def test_visible_picture_is_the_crop_for_a_range(tmp_path: Path):
    source = tmp_path / "scans"
    output = tmp_path / "out"
    source.mkdir()
    empty, _ = make_scan(hole=None)
    Image.fromarray(empty, mode="RGB").save(source / "een.png")
    Image.fromarray(empty, mode="RGB").save(source / "twee.png")
    fixed = {
        "crop": {"left": 100, "top": 80, "right": 500, "bottom": 400},
        "perforation": {"x": 20, "y": 200, "width": 40, "height": 80, "side": "left"},
    }
    offsets = CropOffsets(left=10, right=200, top=10, bottom=200)
    result = process_folder(
        source,
        output,
        offsets,
        side="left",
        fixed=fixed,
        range_names={"twee.png"},
    )
    assert result.succeeded == 1
    assert result.total == 1
    saved = Image.open(output / "twee.png")
    assert saved.size == (400, 320)
    assert not (output / "een.png").exists()
    measured = scan_folder(source, offsets, side="left", fixed=fixed)
    assert measured.failed == 0
    assert measured.succeeded == 2


def test_selected_frames_are_cropped_in_one_run(tmp_path: Path):
    source = tmp_path / "scans"
    output = tmp_path / "out"
    source.mkdir()
    empty, _ = make_scan(hole=None)
    for name in ("een.png", "twee.png", "drie.png"):
        Image.fromarray(empty, mode="RGB").save(source / name)
    fixed = {
        "crop": {"left": 100, "top": 80, "right": 500, "bottom": 400},
        "perforation": {"x": 20, "y": 200, "width": 40, "height": 80, "side": "left"},
    }
    offsets = CropOffsets(left=10, right=200, top=10, bottom=200)
    result = process_folder(
        source,
        output,
        offsets,
        side="left",
        fixed=fixed,
        range_names={"een.png", "drie.png"},
    )
    assert result.succeeded == 2
    assert (output / "een.png").is_file()
    assert (output / "drie.png").is_file()
    assert not (output / "twee.png").exists()


def test_a_saved_correction_crops_only_that_frame(tmp_path: Path):
    source = tmp_path / "scans"
    output = tmp_path / "out"
    source.mkdir()
    empty, _ = make_scan(hole=None)
    good, _ = make_scan()
    Image.fromarray(empty, mode="RGB").save(source / "fout.png")
    Image.fromarray(good, mode="RGB").save(source / "goed.png")
    offsets = CropOffsets(left=10, right=200, top=10, bottom=200)
    measured = scan_folder(source, offsets, side="left")
    assert measured.failed == 1
    fix = {
        "crop": {"left": 100, "top": 80, "right": 500, "bottom": 400},
        "perforation": {"x": 20, "y": 200, "width": 40, "height": 80, "side": "left"},
    }
    result = process_folder(
        source,
        output,
        offsets,
        side="left",
        fixes={"fout.png": fix},
    )
    assert result.failed == 0
    assert (output / "fout.png").is_file()
    assert Image.open(output / "fout.png").size == (400, 320)
    assert (output / "goed.png").is_file()
    assert Image.open(output / "goed.png").size != (400, 320)


def test_rescan_keeps_a_frame_it_did_not_reach(tmp_path: Path):
    source = tmp_path / "scans"
    source.mkdir()
    pale, _ = make_scan(border=90)
    Image.fromarray(pale, mode="RGB").save(source / "a.png")
    Image.fromarray(pale, mode="RGB").save(source / "b.png")
    found = find_perforation(make_scan()[0], side="left")
    assert found is not None
    offsets = offsets_from_box(found, nominal_picture_box(found))
    calls = {"n": 0}

    def cancel() -> bool:
        calls["n"] += 1
        return calls["n"] > 1

    result = scan_folder(source, offsets, side="left", only_names={"a.png", "b.png"}, should_cancel=cancel)
    assert result.cancelled is True
    assert result.total == 2
    assert result.checked == ["a.png"]
    assert result.failures[0].name == "a.png"


def test_no_hole_or_gray_border_is_rejected():
    empty, _ = make_scan(hole=None)
    assert find_perforation(empty) is None

    gray, _ = make_scan(border=96)
    assert find_perforation(gray) is None

    photo = np.full((900, 1400, 3), 140, dtype=np.uint8)
    photo[200:700, 300:1100] = 210
    assert find_perforation(photo) is None


def test_large_scan_is_refined_at_full_resolution():
    image, truth = make_scan()
    tall = np.repeat(np.repeat(image, 2, axis=0), 2, axis=1)
    found = find_perforation(tall)
    assert found is not None
    tx, ty, tw, th = truth["perf"]
    assert (found.x, found.y, found.w, found.h) == (tx * 2, ty * 2, tw * 2, th * 2)


def test_two_holes_prefer_the_central_one():
    image, truth = make_scan()
    x, y, w, h = truth["perf"]
    extra_y = 30
    image[extra_y : extra_y + h, x : x + w] = 246
    found = find_perforation(image)
    assert found is not None
    assert abs(found.y - y) <= 1


def test_folder_crop_is_identical_for_every_frame(tmp_path: Path):
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    arrays = []
    offsets = None
    reference = None
    for index, shift in enumerate(DEMO_SHIFTS, start=1):
        image, truth = make_scan(shift=shift)
        arrays.append(image)
        Image.fromarray(image, mode="RGB").save(source / f"frame_{index:04d}.png")
        if offsets is None:
            from framesnede.crop import CropBox

            found = find_perforation(image)
            picture = truth["picture"]
            offsets = offsets_from_box(
                found, CropBox(picture[0], picture[1], picture[2], picture[3])
            )
            reference = (image.shape[1], image.shape[0])

    names = [path.name for path in list_frames(source)]
    assert names == [f"frame_{i:04d}.png" for i in range(1, 7)]
    # natuurlijke volgorde, niet frame_10 voor frame_2
    (source / "frame_10.png").write_bytes((source / "frame_0001.png").read_bytes())
    ordered = [path.name for path in list_frames(source)]
    assert ordered.index("frame_0002.png") < ordered.index("frame_10.png")
    (source / "frame_10.png").unlink()

    result = process_folder(
        source,
        target,
        offsets,
        side="left",
        reference_size=reference,
    )
    assert result.failed == 0
    assert result.succeeded == len(DEMO_SHIFTS)
    expected = None
    for index in range(1, len(DEMO_SHIFTS) + 1):
        saved = np.asarray(Image.open(target / f"frame_{index:04d}.png"))
        if expected is None:
            expected = saved
        else:
            assert np.array_equal(saved, expected)
    report = json.loads((target / "framesnede-rapport.json").read_text(encoding="utf-8"))
    assert report["offsets"]["left"] == offsets.left
    assert report["succeeded"] == len(DEMO_SHIFTS)


def test_batch_skips_a_frame_without_a_hole(tmp_path: Path):
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    good, truth = make_scan()
    bad, _ = make_scan(hole=None)
    Image.fromarray(good, mode="RGB").save(source / "a.png")
    Image.fromarray(bad, mode="RGB").save(source / "b.png")
    found = find_perforation(good)
    from framesnede.crop import CropBox

    picture = truth["picture"]
    offsets = offsets_from_box(found, CropBox(*picture))
    result = process_folder(source, target, offsets, side="left", reference_size=good.shape[1::-1])
    assert result.succeeded == 1
    assert result.failed == 1
    assert (target / "a.png").exists()
    assert not (target / "b.png").exists()


def test_retry_adds_only_the_skipped_frame(tmp_path: Path):
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    good, truth = make_scan()
    pale, _ = make_scan(border=90)
    other, _ = make_scan(width=1600, height=1200)
    Image.fromarray(good, mode="RGB").save(source / "a.png")
    Image.fromarray(pale, mode="RGB").save(source / "b.png")
    Image.fromarray(other, mode="RGB").save(source / "c.png")
    found = find_perforation(good)
    picture = truth["picture"]
    offsets = offsets_from_box(found, CropBox(*picture))
    size = (good.shape[1], good.shape[0])
    first = process_folder(source, target, offsets, side="left", reference_size=size, sensitivity=50)
    assert first.succeeded == 1
    assert first.failed == 2
    kept = (target / "a.png").read_bytes()
    report = json.loads((target / "framesnede-rapport.json").read_text(encoding="utf-8"))
    assert report["skipped"] == ["b.png", "c.png"]
    second = process_folder(
        source,
        target,
        offsets,
        side="left",
        reference_size=size,
        sensitivity=100,
        only_names={"b.png", "c.png"},
    )
    assert second.succeeded == 1
    assert second.failed == 1
    assert "Andere afmeting" in next(item.message for item in second.frames if item.name == "c.png")
    assert second.total == 2
    assert (target / "a.png").read_bytes() == kept
    assert (target / "b.png").is_file()
    assert not (target / "c.png").exists()
    report = json.loads((target / "framesnede-rapport.json").read_text(encoding="utf-8"))
    assert report["skipped"] == ["c.png"]
    assert report["succeeded"] == 2
    names = [item["name"] for item in report["frames"]]
    assert names == ["a.png", "b.png", "c.png"]


def test_sixteen_bit_tiff_keeps_its_depth(tmp_path: Path):
    image, truth = make_scan()
    gray = image[:, :, 0].astype(np.uint16) * 200
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    Image.frombytes("I;16", (gray.shape[1], gray.shape[0]), gray.astype("<u2").tobytes()).save(
        source / "scan.tif"
    )
    found = find_perforation(image)
    from framesnede.crop import CropBox

    offsets = offsets_from_box(found, CropBox(*truth["picture"]))
    result = process_folder(
        source,
        target,
        offsets,
        side="left",
        reference_size=(image.shape[1], image.shape[0]),
    )
    assert result.succeeded == 1
    saved = Image.open(target / "scan.tif")
    assert saved.mode == "I;16"
    picture = truth["picture"]
    expected = gray[picture[1] : picture[3], picture[0] : picture[2]]
    assert np.array_equal(np.asarray(saved), expected)


def test_refuses_to_overwrite_the_source_folder(tmp_path: Path):
    image, truth = make_scan()
    Image.fromarray(image, mode="RGB").save(tmp_path / "a.png")
    found = find_perforation(image)
    from framesnede.crop import CropBox

    offsets = offsets_from_box(found, CropBox(*truth["picture"]))
    try:
        process_folder(tmp_path, tmp_path, offsets, side="left")
    except ValueError as error:
        assert "doelmap" in str(error).lower() or "andere" in str(error).lower()
    else:
        raise AssertionError("bronmap mocht niet overschreven worden")


def test_anchor_moves_exactly_with_the_hole():
    base, truth = make_scan()
    moved, moved_truth = make_scan(shift=(15, -11))
    base_found = find_perforation(base)
    moved_found = find_perforation(moved)
    assert base_found.anchor_x - truth["anchor"][0] == 0
    assert moved_found.anchor_x - base_found.anchor_x == 15
    assert moved_found.anchor_y - base_found.anchor_y == -11
    assert moved_truth["anchor"] == (moved_found.anchor_x, moved_found.anchor_y)
    assert perforation_from_truth(truth).anchor == "inner-top"


def test_yellow_track_is_not_taken_for_a_perforation():
    image, truth = make_scan(soundtrack=True)
    found = find_perforation(image, side="auto")
    assert found is not None
    assert found.side == "left"
    assert abs(found.x - truth["perf"][0]) <= 2
    assert find_perforation(image, side="right") is None


def test_picture_suggestion_stops_before_the_soundtrack():
    image, _ = make_scan(soundtrack=True)
    found = find_perforation(image)
    track = suggest_soundtrack_box(image, found)
    wide = CropBox(track.left - 400, 20, track.left + 40, 500)
    picture = separate_picture_from_soundtrack(wide, track, found)
    assert picture.left == wide.left
    assert picture.right <= track.left - 4
    untouched = separate_picture_from_soundtrack(nominal_picture_box(found), track, found)
    assert untouched.right <= track.left


def test_soundtrack_suggestion_follows_the_yellow_band():
    image, truth = make_scan(soundtrack=True)
    found = find_perforation(image)
    box = suggest_soundtrack_box(image, found)
    start, end = truth["sound"]
    assert box.left <= start + 4
    assert box.right >= end - 4
    assert box.left >= start - 40
    assert box.right <= end + 40
    # Korte oranje randcode links van de strook hoort er niet in.
    assert box.left > start - 30


def test_soundtrack_stays_locked_when_the_film_shifts(tmp_path: Path):
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    offsets = None
    for index, shift in enumerate(DEMO_SHIFTS, start=1):
        image, truth = make_scan(shift=shift, soundtrack=True, seed=index)
        Image.fromarray(image, mode="RGB").save(source / f"frame_{index:04d}.png")
        if offsets is None:
            found = find_perforation(image)
            picture = offsets_from_box(found, CropBox(*truth["picture"]))
            left, right = truth["sound_offsets"]
            offsets = CropOffsets(
                picture.left,
                picture.right,
                picture.top,
                picture.bottom,
                left,
                right,
            )
    assert offsets is not None
    result = process_folder(source, target, offsets, side="left")
    assert result.failed == 0, [frame.message for frame in result.frames if not frame.ok]
    assert result.geluid_dir == str(target / "geluid")
    pictures = []
    sounds = []
    for index in range(1, len(DEMO_SHIFTS) + 1):
        pictures.append(np.asarray(Image.open(target / f"frame_{index:04d}.png")))
        sounds.append(np.asarray(Image.open(target / "geluid" / f"frame_{index:04d}.png")))
    assert all(np.array_equal(image, pictures[0]) for image in pictures)
    assert all(np.array_equal(image, sounds[0]) for image in sounds)
    assert sounds[0].shape[0] == pictures[0].shape[0]
    assert sounds[0].shape[1] == offsets.sound_right - offsets.sound_left
    report = json.loads((target / "framesnede-rapport.json").read_text(encoding="utf-8"))
    assert report["soundtrack"] is True
    assert report["frames"][0]["soundtrack"]["width"] == sounds[0].shape[1]


def test_without_soundtrack_there_is_no_sound_folder(tmp_path: Path):
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    image, truth = make_scan(soundtrack=True)
    Image.fromarray(image, mode="RGB").save(source / "a.png")
    found = find_perforation(image)
    offsets = offsets_from_box(found, CropBox(*truth["picture"]))
    result = process_folder(source, target, offsets, side="left")
    assert result.succeeded == 1
    assert result.geluid_dir is None
    assert not (target / "geluid").exists()


def test_horizontal_soundtrack_is_as_wide_as_the_picture(tmp_path: Path):
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    offsets = None
    for index, shift in enumerate(((0, 0), (12, -8)), start=1):
        image, truth = make_scan(
            width=960,
            height=1400,
            side="top",
            shift=shift,
            soundtrack=True,
        )
        Image.fromarray(image, mode="RGB").save(source / f"f{index}.png")
        if offsets is None:
            found = find_perforation(image, side="top")
            picture = offsets_from_box(found, CropBox(*truth["picture"]))
            start, end = truth["sound_offsets"]
            offsets = CropOffsets(
                picture.left, picture.right, picture.top, picture.bottom, start, end
            )
    result = process_folder(source, target, offsets, side="top")
    assert result.failed == 0, [frame.message for frame in result.frames if not frame.ok]
    first = np.asarray(Image.open(target / "geluid" / "f1.png"))
    second = np.asarray(Image.open(target / "geluid" / "f2.png"))
    assert np.array_equal(first, second)
    picture = np.asarray(Image.open(target / "f1.png"))
    assert first.shape[1] == picture.shape[1]


def test_the_window_can_move_across_the_whole_scan():
    raw = Perforation(10, 20, 30, 40, "left", 0.9, 40, 20, "inner-top")
    adjusted = adjust_perforation(raw, {"left": 0, "top": 0, "right": 800, "bottom": 0}, 4000, 3000)
    assert adjusted.w == 830
    assert pad_values({"left": 4000, "top": -1200, "right": 0, "bottom": 0}) == (4000, -1200, 0, 0)


def test_a_cut_off_hole_uses_the_placed_window(tmp_path: Path):
    image, _ = make_scan()
    cut = image[:, 140:]
    assert find_perforation(cut, side="left") is None
    height, width = cut.shape[:2]
    source = tmp_path / "in"
    source.mkdir()
    Image.fromarray(cut, mode="RGB").save(source / "a.png")
    raw = manual_perforation(width, height, "left")
    placed = adjust_perforation(
        raw, {"left": 0, "top": -80, "right": 40, "bottom": 80}, width, height
    )
    picture = nominal_picture_box(placed)
    offsets = offsets_from_box(placed, picture)
    skipped = process_folder(source, tmp_path / "overgeslagen", offsets, side="left")
    assert skipped.failed == 1
    assert not skipped.frames[0].ok
    used = process_folder(
        source,
        tmp_path / "gebruikt",
        offsets,
        side="left",
        perf_pad={"left": 0, "top": -80, "right": 40, "bottom": 80},
        manual_window=True,
    )
    assert used.failed == 0, [frame.message for frame in used.frames if not frame.ok]
    assert used.frames[0].perforation["y"] == placed.y
    assert used.frames[0].perforation["width"] == placed.w
    assert (tmp_path / "gebruikt" / "a.png").is_file()


def test_perforation_window_can_be_shifted():
    raw = Perforation(10, 20, 30, 40, "left", 0.9, 40, 20, "inner-top")
    adjusted = adjust_perforation(raw, {"left": 2, "top": 3, "right": 4, "bottom": 5}, 1000, 1000)
    assert (adjusted.x, adjusted.y, adjusted.w, adjusted.h) == (8, 17, 36, 48)
    assert (adjusted.anchor_x, adjusted.anchor_y) == (44, 17)
    assert adjust_perforation(raw, None, 1000, 1000) is raw


def test_manual_window_moves_the_crop_with_the_anchor(tmp_path: Path):
    source = tmp_path / "in"
    plain_dir = tmp_path / "plain"
    moved_dir = tmp_path / "moved"
    source.mkdir()
    image, truth = make_scan()
    Image.fromarray(image, mode="RGB").save(source / "a.png")
    found = find_perforation(image)
    offsets = offsets_from_box(found, CropBox(*truth["picture"]))
    plain = process_folder(source, plain_dir, offsets, side="left")
    moved = process_folder(
        source,
        moved_dir,
        offsets,
        side="left",
        perf_pad={"left": 0, "top": 0, "right": 20, "bottom": 0},
    )
    assert plain.failed == 0 and moved.failed == 0
    assert moved.frames[0].crop["left"] == plain.frames[0].crop["left"] + 20
    assert moved.frames[0].crop["top"] == plain.frames[0].crop["top"]


def test_resume_leaves_finished_files_untouched(tmp_path: Path):
    source = tmp_path / "in"
    target = tmp_path / "out"
    source.mkdir()
    image, truth = make_scan()
    Image.fromarray(image, mode="RGB").save(source / "klaar.png")
    Image.fromarray(image, mode="RGB").save(source / "nog.png")
    found = find_perforation(image)
    offsets = offsets_from_box(found, CropBox(*truth["picture"]))
    marker = target
    marker.mkdir()
    (marker / "klaar.png").write_bytes(b"niet-overschrijven")
    result = process_folder(
        source,
        target,
        offsets,
        side="left",
        skip_names={"klaar.png"},
    )
    assert result.succeeded == 1
    assert result.skipped == 1
    assert result.total == 1
    assert (target / "klaar.png").read_bytes() == b"niet-overschrijven"
    assert (target / "nog.png").exists()
    try:
        process_folder(source, target, offsets, side="left", skip_names={"klaar.png", "nog.png"})
    except ValueError as error:
        assert "al verwerkt" in str(error)
    else:
        raise AssertionError("een afgewerkte map moet niet opnieuw starten")


def test_a_narrow_zone_still_finds_a_hole_wider_than_the_zone():
    image, _truth = make_scan()
    holes = find_perforations(image, side="left", band_fraction=0.10, sensitivity=50)
    assert holes
    assert holes[0].side == "left"
    assert holes[0].w >= 80


def test_a_wide_zone_still_finds_holes_beside_a_light_picture():
    image = np.full((800, 1000, 3), 12, dtype=np.uint8)
    image[80:720, 180:820] = (190, 190, 190)
    image[40:124, 36:156] = 246
    image[535:619, 36:156] = 246
    holes = find_perforations(image, side="left", band_fraction=0.36, sensitivity=50)
    assert len(holes) >= 2
    assert holes[0].side == "left"


def test_a_shown_hole_on_the_wrong_side_does_not_hide_the_real_hole(tmp_path: Path):
    from framesnede.server import _inspect

    image, _truth = make_scan()
    path = tmp_path / "scan.png"
    Image.fromarray(image, mode="RGB").save(path)
    width = image.shape[1]
    # Een vlak rechts, terwijl het gat links zit. Kant Automatisch moet links vinden.
    found = _inspect(
        path,
        side="auto",
        band=0.36,
        sensitivity=50,
        edge="dark",
        token=1,
        index=0,
        placed=(width - 90, 40, 70, 60),
    )
    assert found["perforation"] is not None
    assert found["perforation"]["side"] == "left"


def test_a_hand_placed_hole_keeps_the_search_on_its_own_side(tmp_path: Path):
    from framesnede.server import _inspect

    image, _truth = make_scan()
    path = tmp_path / "scan.png"
    Image.fromarray(image, mode="RGB").save(path)
    width = image.shape[1]
    found = _inspect(
        path,
        side="auto",
        band=0.36,
        sensitivity=50,
        edge="dark",
        token=1,
        index=0,
        placed=(width - 90, 40, 70, 60),
        manual=True,
    )
    assert found["perforation"] is None
