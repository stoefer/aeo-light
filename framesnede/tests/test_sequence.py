"""Een frame eruit, of een gecorrigeerd beeld ertussen."""

from __future__ import annotations

from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.images import list_frames, natural_key
from framesnede.sequence import insert_frame, insertion_name, name_between, remove_frame


def test_a_name_sorts_between_its_neighbors():
    pairs = [
        ("scan_0001.tif", "scan_0002.tif", ".png"),
        (None, "scan_0001.tif", ".tif"),
        ("scan_0009.tif", None, ".tif"),
        ("a.png", "b.png", ".png"),
        ("0001.png", "0002.png", ".png"),
        ("frame_0010.tif", "frame_0010a.tif", ".tif"),
        ("IMG_100.JPG", "IMG_101.JPG", ".jpg"),
        ("file2.tif", "file.tif", ".tif"),
    ]
    for before, after, suffix in pairs:
        name = name_between(before, after, suffix, set())
        key = natural_key(name)
        if before is not None:
            assert natural_key(before) < key
        if after is not None:
            assert key < natural_key(after)


def test_taken_names_are_skipped():
    first = name_between("scan_0001.tif", "scan_0002.tif", ".tif", set())
    second = name_between("scan_0001.tif", "scan_0002.tif", ".tif", {first})
    assert first != second
    assert natural_key("scan_0001.tif") < natural_key(second) < natural_key("scan_0002.tif")


def test_several_names_keep_their_order():
    names = ["scan_0001.tif", "scan_0002.tif"]
    cursor = names[0]
    made = []
    for _ in range(3):
        new_name = name_between(cursor, names[1], ".png", set(names) | set(made))
        made.append(new_name)
        cursor = new_name
    ordered = [names[0], *made, names[1]]
    assert ordered == sorted(ordered, key=natural_key)


def test_remove_moves_the_frame_into_verwijderd(tmp_path: Path):
    image = np.zeros((8, 8, 3), dtype=np.uint8)
    Image.fromarray(image, mode="RGB").save(tmp_path / "b.png")
    Image.fromarray(image, mode="RGB").save(tmp_path / "a.png")
    target = remove_frame(tmp_path, "b.png")
    assert target.parent.name == "verwijderd"
    assert target.is_file()
    assert [path.name for path in list_frames(tmp_path)] == ["a.png"]
    again = remove_frame(tmp_path, "a.png")
    assert again.name == "a.png"
    restored = insert_frame(tmp_path, ["gap.png"], 0, "before", again)
    assert (tmp_path / restored).is_file()
    assert not again.exists()


def test_remove_can_move_a_frame_into_foute_frames(tmp_path: Path):
    image = np.zeros((8, 8, 3), dtype=np.uint8)
    Image.fromarray(image, mode="RGB").save(tmp_path / "b.png")
    Image.fromarray(image, mode="RGB").save(tmp_path / "a.png")
    target = remove_frame(tmp_path, "b.png", "Foute frames")
    assert target.parent.name == "Foute frames"
    assert target.is_file()
    assert [path.name for path in list_frames(tmp_path)] == ["a.png"]
    restored = insert_frame(tmp_path, ["a.png"], 0, "after", target)
    assert (tmp_path / restored).is_file()
    assert not target.exists()


def test_insert_copies_a_frame_before_or_after_the_visible_one(tmp_path: Path):
    image = np.zeros((8, 8, 3), dtype=np.uint8)
    for name in ("scan_0001.png", "scan_0002.png", "scan_0003.png"):
        Image.fromarray(image, mode="RGB").save(tmp_path / name)
    extra = tmp_path / "elders"
    extra.mkdir()
    corrected = np.full((8, 8, 3), 255, dtype=np.uint8)
    Image.fromarray(corrected, mode="RGB").save(extra / "rechtgezet.png")
    names = [path.name for path in list_frames(tmp_path)]
    added = insert_frame(tmp_path, names, 1, "before", extra / "rechtgezet.png")
    ordered = [path.name for path in list_frames(tmp_path)]
    assert ordered.index(added) == 1
    assert ordered[2] == "scan_0002.png"
    assert (extra / "rechtgezet.png").is_file()
    assert insertion_name(ordered, ordered.index(added), "after", ".png")
