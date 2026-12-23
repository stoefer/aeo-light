"""Filters moeten op elk uitgesneden frame dezelfde bewerking doen."""

from __future__ import annotations

from PIL import Image

from framesnede.filters import apply_filters, clean_filters


def test_greyscale_makes_the_channels_equal():
    image = Image.new("RGB", (8, 6), (200, 40, 10))
    grey = apply_filters(image, [{"id": "greyscale"}])
    pixel = grey.getpixel((2, 2))
    assert pixel[0] == pixel[1] == pixel[2]


def test_crop_removes_the_edges():
    image = Image.new("RGB", (20, 16), (10, 20, 30))
    cropped = apply_filters(image, [{"id": "crop", "left": 2, "right": 3, "top": 1, "bottom": 4}])
    assert cropped.size == (15, 11)


def test_unknown_filters_are_dropped_and_values_are_clamped():
    cleaned = clean_filters(
        [
            {"id": "nope"},
            {"id": "brightness", "value": 400},
            {"id": "rotate", "value": 45},
            {"id": "denoise", "value": 4},
        ]
    )
    assert [item["id"] for item in cleaned] == ["brightness", "rotate", "denoise"]
    assert cleaned[0]["value"] == 100
    assert cleaned[1]["value"] == 90
    assert cleaned[2]["value"] == 3


def test_auto_contrast_stretches_a_flat_picture():
    image = Image.new("RGB", (8, 8), (40, 40, 40))
    image.putpixel((0, 0), (80, 80, 80))
    stretched = apply_filters(image, [{"id": "contrast", "auto": True, "value": 0}])
    assert stretched.getpixel((1, 1))[0] < 10
    assert stretched.getpixel((0, 0))[0] > 240


def test_auto_contrast_still_stretches_when_a_few_pixels_are_black_or_white():
    image = Image.new("RGB", (40, 40), (90, 90, 90))
    for x in range(40):
        image.putpixel((x, 20), (150, 150, 150))
    image.putpixel((0, 0), (0, 0, 0))
    image.putpixel((1, 0), (255, 255, 255))
    stretched = apply_filters(image, [{"id": "contrast", "auto": True, "value": 0}])
    assert stretched.getpixel((10, 10))[0] < 20
    assert stretched.getpixel((10, 20))[0] > 230


def test_autogain_opens_a_narrow_luma_range():
    image = Image.new("RGB", (8, 8), (70, 70, 70))
    image.putpixel((0, 0), (90, 90, 90))
    gained = apply_filters(image, [{"id": "color_yuv", "autogain": True, "autowhite": False}])
    assert gained.getpixel((1, 1))[0] < image.getpixel((1, 1))[0]
    assert gained.getpixel((0, 0))[0] > image.getpixel((0, 0))[0]


def test_color_yuv_keeps_its_flags():
    cleaned = clean_filters([{"id": "color_yuv", "levels": "pc_to_tv", "clip_tv": True}])
    assert cleaned == [
        {
            "id": "color_yuv",
            "y": True,
            "u": True,
            "v": True,
            "autowhite": True,
            "autogain": True,
            "clip_tv": True,
            "levels": "pc_to_tv",
        }
    ]
    assert clean_filters([{"id": "brightness", "auto": True}])[0]["auto"] is True


def test_the_chain_runs_in_order():
    image = Image.new("RGB", (10, 10), (255, 0, 0))
    result = apply_filters(
        image,
        [
            {"id": "crop", "left": 1, "right": 1, "top": 0, "bottom": 0},
            {"id": "flip_h"},
        ],
    )
    assert result.size == (8, 10)
