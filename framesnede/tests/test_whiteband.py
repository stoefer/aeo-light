"""Uitgesneden frames met een witte band links gaan naar een eigen map."""

from __future__ import annotations

from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.whiteband import find_white_bands, move_white_bands, white_left_band

FIXTURES = Path(__file__).parent / "fixtures"


def _save(path: Path, array: np.ndarray) -> None:
    Image.fromarray(array).save(path)


def test_example_crops_have_a_white_left_band():
    for name in ("white-band-veil.jpg", "white-band-cow.jpg"):
        image = np.asarray(Image.open(FIXTURES / name).convert("RGB"))
        assert white_left_band(image) > 0


def test_good_crop_and_scene_bar_are_left_alone():
    cage = np.asarray(Image.open(FIXTURES / "pale-pair-cage.jpg").convert("RGB"))
    assert white_left_band(cage) == 0
    scene = np.full((200, 300, 3), 40, dtype=np.uint8)
    scene[:, 24:70] = 210
    assert white_left_band(scene) == 0


def test_noisy_bright_left_is_not_a_band():
    rng = np.random.default_rng(1)
    image = rng.integers(20, 90, (180, 260, 3), dtype=np.uint8)
    image[:, :36] = rng.integers(190, 255, (180, 36, 3), dtype=np.uint8)
    assert white_left_band(image) == 0


def test_search_and_move_use_the_output_folder(tmp_path: Path):
    band = np.full((120, 200, 3), 30, dtype=np.uint8)
    band[:, :24] = 235
    plain = np.full((120, 200, 3), 40, dtype=np.uint8)
    _save(tmp_path / "frame-0001.jpg", band)
    _save(tmp_path / "frame-0002.jpg", plain)
    found = find_white_bands(tmp_path)
    assert [item.name for item in found.frames] == ["frame-0001.jpg"]
    moved, destination = move_white_bands(tmp_path, ["frame-0001.jpg"])
    assert moved == ["frame-0001.jpg"]
    assert destination.name == "witte band"
    assert (destination / "frame-0001.jpg").is_file()
    assert (tmp_path / "frame-0002.jpg").is_file()
    assert not (tmp_path / "frame-0001.jpg").exists()
