"""Een gekopieerd vlak herstelt het frame en zet het origineel apart."""

from pathlib import Path

from PIL import Image

from framesnede.framefix import (
    DAMAGED_FOLDER,
    FIXED_FOLDER,
    apply_fix,
    restore_damaged,
    restore_fixed,
    restored_for_crop,
)


def _frame(path: Path, color: tuple[int, int, int]) -> None:
    Image.new("RGB", (40, 30), color).save(path)


def test_copy_saves_fixed_frame_and_parks_the_original(tmp_path: Path):
    _frame(tmp_path / "a.png", (10, 10, 10))
    _frame(tmp_path / "b.png", (200, 20, 20))
    _frame(tmp_path / "c.png", (10, 10, 10))
    result = apply_fix(
        tmp_path,
        "b.png",
        [{"neighbor": "a.png", "left": 4, "top": 5, "right": 16, "bottom": 18}],
    )
    assert result["frames"] == ["a.png", "c.png"]
    assert (tmp_path / FIXED_FOLDER / "b.png").is_file()
    assert (tmp_path / DAMAGED_FOLDER / "b.png").is_file()
    assert not (tmp_path / "b.png").exists()
    fixed = Image.open(tmp_path / FIXED_FOLDER / "b.png")
    assert fixed.getpixel((8, 8)) == (10, 10, 10)
    assert fixed.getpixel((30, 20)) == (200, 20, 20)


def test_restored_frames_can_return_or_the_old_frames_can(tmp_path: Path):
    _frame(tmp_path / "a.png", (10, 10, 10))
    _frame(tmp_path / "b.png", (200, 20, 20))
    apply_fix(tmp_path, "b.png", [{"neighbor": "a.png", "left": 2, "top": 2, "right": 10, "bottom": 10}])
    back = restore_fixed(tmp_path)
    assert "b.png" in back["frames"]
    assert Image.open(tmp_path / "b.png").getpixel((4, 4)) == (10, 10, 10)
    old = restore_damaged(tmp_path)
    assert "b.png" in old["frames"]
    assert Image.open(tmp_path / "b.png").getpixel((4, 4)) == (200, 20, 20)
    assert (tmp_path / FIXED_FOLDER / "b.png").is_file()


def test_approved_frames_return_so_they_can_be_cropped(tmp_path: Path):
    _frame(tmp_path / "a.png", (10, 10, 10))
    _frame(tmp_path / "b.png", (200, 20, 20))
    apply_fix(tmp_path, "b.png", [{"neighbor": "a.png", "left": 2, "top": 2, "right": 10, "bottom": 10}])
    names = restored_for_crop(tmp_path)
    assert names == ["b.png"]
    assert (tmp_path / "b.png").is_file()
    assert not (tmp_path / FIXED_FOLDER / "b.png").exists()
    try:
        restored_for_crop(tmp_path)
    except ValueError as error:
        assert "geen herstelde frames" in str(error)
    else:
        raise AssertionError("een lege herstelmap moet geweigerd worden")


def test_folder_with_only_parked_frames_keeps_the_scan_order(tmp_path: Path):
    from framesnede.framefix import sequence_names

    _frame(tmp_path / "a.png", (10, 10, 10))
    _frame(tmp_path / "b.png", (200, 20, 20))
    apply_fix(tmp_path, "a.png", [{"neighbor": "b.png", "left": 2, "top": 2, "right": 10, "bottom": 10}])
    apply_fix(tmp_path, "b.png", [{"neighbor": "a.png", "left": 2, "top": 2, "right": 10, "bottom": 10}])
    assert sequence_names(tmp_path) == ["a.png", "b.png"]
    assert not (tmp_path / "a.png").exists()
    assert not (tmp_path / "b.png").exists()
