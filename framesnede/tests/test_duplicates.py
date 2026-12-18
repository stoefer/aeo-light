"""Een tweede foto van hetzelfde beeld, met de perforatie verschoven, gaat eruit."""

from __future__ import annotations

from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.duplicates import find_duplicate_frames, move_duplicates
from framesnede.synthetic import make_scan


def _write(folder: Path, name: str, image: np.ndarray) -> None:
    folder.mkdir(parents=True, exist_ok=True)
    Image.fromarray(image, mode="RGB").save(folder / name)


def test_a_second_photo_with_a_shifted_perforation_is_taken_out(tmp_path: Path):
    normal, _ = make_scan(shift=(0, 0))
    again, _ = make_scan(shift=(0, 90))
    other, _ = make_scan(shift=(0, 0))
    other = other.copy()
    other[300:700, 400:1000] = (20, 90, 210)
    _write(tmp_path, "a.png", normal)
    _write(tmp_path, "b.png", again)
    _write(tmp_path, "c.png", normal)
    _write(tmp_path, "d.png", other)

    found = find_duplicate_frames(tmp_path, side="left")
    assert [item.name for item in found.duplicates] == ["b.png"]
    assert found.duplicates[0].match == "a.png"
    assert found.duplicates[0].pixels > 40
    assert "lager" in found.duplicates[0].message()

    moved, destination = move_duplicates(tmp_path, ["b.png"])
    assert moved == ["b.png"]
    assert (destination / "b.png").is_file()
    assert not (tmp_path / "b.png").exists()
    assert (tmp_path / "a.png").is_file()


def test_a_different_picture_with_a_shifted_perforation_stays(tmp_path: Path):
    normal, _ = make_scan(shift=(0, 0))
    other, _ = make_scan(shift=(0, 90))
    other = other.copy()
    other[300:760, 400:1100] = (20, 90, 210)
    _write(tmp_path, "a.png", normal)
    _write(tmp_path, "b.png", other)
    _write(tmp_path, "c.png", normal)
    found = find_duplicate_frames(tmp_path, side="left")
    assert found.duplicates == []


def test_the_entered_shift_distance_selects_that_photo(tmp_path: Path):
    normal, _ = make_scan(shift=(0, 0))
    again, _ = make_scan(shift=(0, 90))
    _write(tmp_path, "a.png", normal)
    _write(tmp_path, "b.png", again)
    _write(tmp_path, "c.png", normal)

    near = find_duplicate_frames(tmp_path, side="left", shift_pixels=90)
    assert [item.name for item in near.duplicates] == ["b.png"]

    far = find_duplicate_frames(tmp_path, side="left", shift_pixels=400)
    assert far.duplicates == []


def test_a_paused_search_continues_from_the_measured_frames(tmp_path: Path):
    normal, _ = make_scan(shift=(0, 0))
    again, _ = make_scan(shift=(0, 90))
    other, _ = make_scan(shift=(0, 0))
    other = other.copy()
    other[300:700, 400:1000] = (20, 90, 210)
    _write(tmp_path, "a.png", normal)
    _write(tmp_path, "b.png", again)
    _write(tmp_path, "c.png", normal)
    _write(tmp_path, "d.png", other)
    calls = {"n": 0}

    def cancel() -> bool:
        calls["n"] += 1
        return calls["n"] > 1

    paused = find_duplicate_frames(tmp_path, side="left", should_cancel=cancel)
    assert paused.cancelled is True
    assert len(paused.positions) == 1
    resumed = find_duplicate_frames(
        tmp_path, side="left", start_positions=list(paused.positions)
    )
    assert resumed.cancelled is False
    assert [item.name for item in resumed.duplicates] == ["b.png"]


def test_two_copies_in_the_same_place_stay(tmp_path: Path):
    normal, _ = make_scan(shift=(0, 0))
    _write(tmp_path, "a.png", normal)
    _write(tmp_path, "b.png", normal)
    _write(tmp_path, "c.png", normal)
    found = find_duplicate_frames(tmp_path, side="left")
    assert found.duplicates == []
