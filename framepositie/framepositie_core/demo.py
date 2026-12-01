"""Maak een kleine voorbeeldreeks met een bekende framelijn."""

from __future__ import annotations

import tempfile
from pathlib import Path

from PIL import Image


def render_pattern(width: int, height: int, feature_y: int, shift: int) -> Image.Image:
    """Draw a frame whose horizontal feature sits ``shift`` rows below feature_y."""
    image = Image.new("L", (width, height), 28)
    pixels = image.load()
    for y in range(height):
        source_y = y - shift
        if 0 <= source_y < height:
            value = 46 + (source_y % 7) * 10
            if feature_y - 2 <= source_y <= feature_y + 2:
                value = 6 if source_y == feature_y else 235
            elif 36 <= source_y <= 52 and source_y % 2 == 0:
                value = 190
        else:
            value = 28
        for x in range(width):
            pixels[x, y] = value
    return image


def create_demo(directory: Path | None = None) -> dict[str, object]:
    """Write 12 frames. Three of them sit outside an 8 px tolerance.

    Index 2 is shifted by exactly 8 px and must stay. Indexes 3, 7 and 10
    sit further out and must be moved.
    """
    folder = Path(directory) if directory is not None else Path(
        tempfile.mkdtemp(prefix="framepositie-")
    )
    folder.mkdir(parents=True, exist_ok=True)
    feature_y = 120
    shifts = {2: 8, 3: 9, 7: -18, 10: 24}
    for index in range(12):
        image = render_pattern(320, 240, feature_y, shifts.get(index, 0))
        image.save(folder / f"frame_{index:04d}.png")
    return {
        "folder": str(folder),
        "destination": str(folder / "fout-gepositioneerd"),
        "startFrames": 12,
        "lineY": feature_y,
        "referenceName": "frame_0000.png",
        "tolerance": 8,
        "searchRadius": 80,
        "expectedMoved": 3,
        "height": 240,
        "width": 320,
    }
