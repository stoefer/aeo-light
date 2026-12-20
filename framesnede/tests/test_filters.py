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
