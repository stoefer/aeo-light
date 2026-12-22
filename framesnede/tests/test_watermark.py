"""Het watermerk zet tekst en een logo op de uitsnede."""

from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.watermark import apply_watermark, clean_watermark


def test_empty_watermark_is_dropped():
    assert clean_watermark(None) is None
    assert clean_watermark({"text": "  ", "logo": ""}) is None


def test_text_watermark_marks_the_corner(tmp_path: Path):
    image = Image.new("RGB", (80, 60), (10, 20, 30))
    marked = apply_watermark(
        image,
        clean_watermark(
            {
                "text": "FILM",
                "place": "bottom-right",
                "transparency": 0,
                "color": "#ffffff",
                "size": 16,
            }
        ),
    )
    pixels = np.asarray(marked)
    assert pixels[40:, 40:].max() > 200
    assert tuple(pixels[2, 2]) == (10, 20, 30)


def test_logo_watermark_uses_the_image(tmp_path: Path):
    logo = tmp_path / "logo.png"
    Image.new("RGBA", (12, 12), (255, 0, 0, 255)).save(logo)
    image = Image.new("RGB", (80, 60), (10, 20, 30))
    marked = apply_watermark(
        image,
        {
            "text": "",
            "logo": str(logo),
            "place": "top-left",
            "shift": 0,
            "transparency": 0,
            "color": "#ffffff",
            "size": 16,
            "logo_size": 12,
        },
    )
    pixels = np.asarray(marked)
    assert tuple(pixels[14, 14]) == (255, 0, 0)
    assert tuple(pixels[40, 40]) == (10, 20, 30)
