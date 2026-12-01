"""Controle van de referentielijn, de tolerantie en het verplaatsen."""

from __future__ import annotations

import io
import json
import os
from PIL import Image
import shutil
import struct
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from framepositie_core.demo import create_demo, render_pattern
from framepositie_core.detect import (
    classify_shift,
    hole_centers,
    match_hole_positions,
    match_vertical_shift,
    min_correlation_for,
    prepare_profile,
    resolve_shift,
)
from framepositie_core.images import load_profile
from framepositie_core.scan import (
    ScanError,
    clean_prefix,
    list_frames,
    rename_frames,
    restore_moved,
    run_batch,
    run_scan,
    transfer_frames,
)
from framepositie_core.server import Handler, make_server, reset_state


def _render_edges(path: Path, top_shift: int, bottom_shift: int) -> None:
    """A thin top edge and a thicker frame line, each shifted on its own."""
    width, height = 120, 420
    image = Image.new("L", (width, height), 150)
    pixels = image.load()
    for y in range(91 + top_shift, 94 + top_shift):
        if 0 <= y < height:
            for x in range(width):
                pixels[x, y] = 12
    for y in range(360 + bottom_shift, 374 + bottom_shift):
        if 0 <= y < height:
            for x in range(width):
                pixels[x, y] = 8
    image.save(path)


def _render_film(path: Path, shift: int, line_y: int, hole_shift: int = 0, height: int = 420) -> None:
    """A scan with sprocket holes and a frame line in the picture."""
    width = 220
    image = Image.new("L", (width, height), 40)
    pixels = image.load()
    for y in range(height):
        for x in list(range(0, 40)) + list(range(width - 40, width)):
            pixels[x, y] = 8
    for hole_y in (24, 150, 280, 360):
        for y in range(hole_y + hole_shift, min(height, hole_y + hole_shift + 26)):
            if y < 0:
                continue
            for x in list(range(8, 30)) + list(range(width - 30, width - 8)):
                pixels[x, y] = 235
    for y in range(height):
        source = y - shift
        for x in range(40, width - 40):
            if source < 0 or source >= height:
                pixels[x, y] = 30
                continue
            value = 160 if source < 150 else 95
            if 146 <= source <= 152:
                value = 45
            if line_y - 18 <= source <= line_y + 18:
                value = 5
            pixels[x, y] = value
    image.save(path)


def _render_title_card(path: Path, text_shift: int = 0, hole_shift: int = 0) -> None:
    """A black card: sprocket holes in a light rebate, and a short caption."""
    width, height = 480, 420
    image = Image.new("L", (width, height), 6)
    pixels = image.load()
    for y in range(height):
        for x in range(0, 70):
            pixels[x, y] = 150
    for hole_y in (30, 250):
        for y in range(hole_y + hole_shift, min(height, hole_y + hole_shift + 48)):
            if y < 0:
                continue
            for x in range(58, 102):
                pixels[x, y] = 170
    base = 170 + text_shift
    for top, left, right in ((base, 180, 320), (base + 28, 200, 300)):
        for y in range(top, top + 16):
            if 0 <= y < height:
                for x in range(left, right):
                    pixels[x, y] = 220
    image.save(path)


def _render_clear_rebate(path: Path, hole_shift: int) -> None:
    """16mm: a bright outer edge, then sprocket holes just before the picture."""
    width, height = 500, 420
    image = Image.new("L", (width, height), 150)
    pixels = image.load()
    for y in range(height):
        for x in range(0, 70):
            pixels[x, y] = 210
        for x in range(70, 110):
            pixels[x, y] = 12
    for hole_y in (40, 250):
        for y in range(hole_y + hole_shift, min(height, hole_y + hole_shift + 28)):
            if y < 0:
                continue
            for x in range(78, 100):
                pixels[x, y] = 230
    bar = 249 + hole_shift
    for y in range(bar - 9, bar + 9):
        if 0 <= y < height:
            for x in range(120, width - 20):
                pixels[x, y] = 8
    image.save(path)


def _render_gray_base(path: Path, hole_shift: int) -> None:
    """Mid-gray rebate with bright sprocket openings and no dark film."""
    width, height = 240, 480
    image = Image.new("L", (width, height), 110)
    pixels = image.load()
    for hole_y in (60, 260):
        for y in range(hole_y + hole_shift, min(height, hole_y + hole_shift + 48)):
            if y < 0:
                continue
            for x in range(8, 28):
                pixels[x, y] = 210
    image.save(path)


def _render_clear_base(path: Path, hole_shift: int) -> None:
    """A transparent rebate whose openings are brighter than the clear film."""
    width, height = 240, 480
    image = Image.new("L", (width, height), 200)
    pixels = image.load()
    for hole_y in (60, 260):
        for y in range(hole_y + hole_shift, min(height, hole_y + hole_shift + 48)):
            if y < 0:
                continue
            for x in range(8, 28):
                pixels[x, y] = 250
    image.save(path)


def _render_repeating(path: Path, bar_y: int, depth: int) -> None:
    """A repeating picture with one frame bar, and no sprocket holes.

    The picture matches at shift 0. Only the bar carries the real position.
    """
    width, height = 160, 900
    image = Image.new("L", (width, height), 30)
    pixels = image.load()
    for y in range(height):
        value = min(255, 140 + (y % 18) * 4)
        for x in range(24, width - 24):
            pixels[x, y] = value
        distance = abs(y - bar_y)
        if distance <= 18:
            loss = int(depth * (1 - distance / 18))
            for x in range(24, width - 24):
                pixels[x, y] = max(4, pixels[x, y] - loss)
    image.save(path)


def _save_profile(path: Path, profile: list[float]) -> None:
    image = Image.new("L", (8, len(profile)))
    pixels = image.load()
    for y, value in enumerate(profile):
        level = max(0, min(255, int(round(value * 255))))
        for x in range(8):
            pixels[x, y] = level
    image.save(path)


def roll(profile: list[float], shift: int, fill: float = 0.2) -> list[float]:
    moved = [fill] * len(profile)
    for index, value in enumerate(profile):
        target = index + shift
        if 0 <= target < len(moved):
            moved[target] = value
    return moved


class DetectTests(unittest.TestCase):
    def setUp(self) -> None:
        self.reference = [0.2 + ((index * 3) % 5) * 0.04 for index in range(180)]
        self.reference[70] = 0.0
        self.reference[71] = 1.0
        self.reference[72] = 0.05

    def test_same_profile_stays_on_the_line(self) -> None:
        shift, correlation, on_edge = match_vertical_shift(self.reference, self.reference, 71, 40)
        self.assertFalse(on_edge)
        self.assertEqual(shift, 0)
        self.assertGreater(correlation, 0.99)
        self.assertEqual(classify_shift(shift, correlation, 8), "keep")

    def test_downward_shift_is_positive(self) -> None:
        shift, correlation, _on_edge = match_vertical_shift(
            self.reference, roll(self.reference, 20), 71, 40
        )
        self.assertEqual(shift, 20)
        self.assertGreater(correlation, 0.9)
        self.assertEqual(classify_shift(shift, correlation, 8), "move")

    def test_upward_shift_is_negative(self) -> None:
        shift, _correlation, _on_edge = match_vertical_shift(
            self.reference, roll(self.reference, -12), 71, 40
        )
        self.assertEqual(shift, -12)

    def test_tolerance_boundary_keeps_equal_deviation(self) -> None:
        self.assertEqual(classify_shift(8, 0.95, 8), "keep")
        self.assertEqual(classify_shift(-8, 0.95, 8), "keep")
        self.assertEqual(classify_shift(9, 0.95, 8), "move")

    def test_low_correlation_is_outside(self) -> None:
        self.assertEqual(classify_shift(0, 0.1, 8), "move")
        self.assertEqual(classify_shift(None, 0.0, 8), "unreadable")

    def test_sensitivity_accepts_a_faint_match_and_rejects_it_when_sharp(self) -> None:
        self.assertAlmostEqual(min_correlation_for(50), 0.35)
        self.assertEqual(classify_shift(3, 0.22, 8, min_correlation_for(0)), "keep")
        self.assertEqual(classify_shift(3, 0.22, 8, min_correlation_for(100)), "move")

    def test_low_contrast_lifts_a_faint_band_and_high_contrast_keeps_the_edge(self) -> None:
        profile = [0.40] * 100
        for index in range(40, 60):
            profile[index] = 0.43
        profile[5] = 1.0
        faint = prepare_profile(profile, 0)
        self.assertGreater(faint[50] - faint[10], 0.5)
        self.assertLess(abs((faint[5] - faint[10]) - (faint[50] - faint[10])), 0.05)
        sharp = prepare_profile(profile, 100)
        self.assertGreater(sharp[5], sharp[50])
        self.assertEqual(prepare_profile(profile, 50), profile)

    def test_a_shift_past_the_search_radius_is_still_measured(self) -> None:
        shift, correlation, on_edge = match_vertical_shift(
            self.reference, roll(self.reference, 36), 71, 10
        )
        self.assertEqual(shift, 36)
        self.assertFalse(on_edge)
        self.assertGreater(correlation, 0.9)

    def test_top_edge_decides_when_the_frame_line_disagrees(self) -> None:
        self.assertEqual(resolve_shift(-45, 0, 40), (0, "bovenrand"))
        self.assertEqual(resolve_shift(-206, -160, 40), (-160, "bovenrand"))
        self.assertEqual(resolve_shift(390, -181, 50), (0, "oneens"))
        self.assertEqual(resolve_shift(-315, -64, 50), (0, "oneens"))
        self.assertEqual(resolve_shift(-8, -180, 40), (-8, "framelijn"))
        self.assertEqual(resolve_shift(-50, -50, 40), (-50, "framelijn"))
        self.assertEqual(resolve_shift(10, 8, 40), (10, "framelijn"))
        self.assertEqual(resolve_shift(-45, None, 40), (-45, "framelijn"))

    def test_hole_positions_follow_the_openings_and_ignore_a_far_patch(self) -> None:
        reference = [0.04] * 420
        moved = [0.04] * 420
        patched = [0.04] * 420
        for start in (40, 160, 280):
            for offset in range(26):
                reference[start + offset] = 0.92
                moved[start + 70 + offset] = 0.92
                patched[start + offset] = 0.92
        for offset in range(26):
            patched[230 + offset] = 0.98
        same, confidence = match_hole_positions(reference, reference, 250)
        self.assertEqual(same, 0)
        self.assertGreaterEqual(confidence, 0.9)
        shift, _confidence = match_hole_positions(reference, moved, 250)
        self.assertGreaterEqual(shift, 66)
        self.assertLessEqual(shift, 74)
        false_shift, _confidence = match_hole_positions(reference, patched, 250)
        self.assertEqual(false_shift, 0)

    def test_a_dip_inside_a_hole_stays_one_opening_and_both_must_move(self) -> None:
        reference = [0.05] * 900
        for start, length in ((80, 160), (520, 40), (600, 140)):
            for offset in range(length):
                reference[start + offset] = 0.9
        together = [0.05] * 900
        for row, value in enumerate(reference):
            if row + 70 < len(together):
                together[row + 70] = value
        single = [0.05] * 900
        for offset in range(160):
            single[80 + offset] = 0.9
        for start, length in ((520, 40), (600, 140)):
            for offset in range(length):
                single[start + 70 + offset] = 0.9
        self.assertEqual(len(hole_centers(reference)), 2)
        shift, _confidence = match_hole_positions(reference, together, 560)
        self.assertGreaterEqual(shift, 66)
        self.assertLessEqual(shift, 74)
        missed, _confidence = match_hole_positions(reference, single, 560)
        self.assertIsNone(missed)

    def test_equal_match_prefers_the_line(self) -> None:
        shift, _correlation, _on_edge = match_vertical_shift(self.reference, list(self.reference), 71, 30)
        self.assertEqual(shift, 0)


class ImageScanTests(unittest.TestCase):
    def test_png_sequence_moves_only_frames_outside_tolerance(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        summary = run_scan(
            folder,
            Path(str(demo["destination"])),
            str(demo["referenceName"]),
            int(demo["lineY"]),
            int(demo["tolerance"]),
            int(demo["searchRadius"]),
            move=True,
        )
        self.assertEqual(summary.start_frames, 12)
        self.assertEqual(summary.moved, 3)
        self.assertEqual(summary.outside, 3)
        self.assertEqual(summary.kept, 9)
        self.assertEqual(summary.unreadable, 0)
        self.assertTrue((folder / "frame_0000.png").exists())
        self.assertTrue((folder / "frame_0002.png").exists())
        self.assertFalse((folder / "frame_0003.png").exists())
        self.assertFalse((folder / "frame_0007.png").exists())
        self.assertFalse((folder / "frame_0010.png").exists())
        destination = Path(str(demo["destination"]))
        self.assertTrue((destination / "frame_0003.png").exists())
        report = (destination / "framepositie-rapport.txt").read_text(encoding="utf-8")
        self.assertIn("Gevonden startframes: 12", report)
        self.assertIn("Verplaatste frames: 3", report)
        self.assertIn("Wegfilteren boven: 8 px", report)
        self.assertIn("Wegfilteren gebeurt alleen boven de toegestane afwijking.", report)
        self.assertIn("Perforatie-achtergrond: donker", report)

    def test_each_perforation_background_uses_its_own_hole_columns(self) -> None:
        folder = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, folder, True)
        gray = folder / "grijs.png"
        shifted = folder / "grijs-70.png"
        clear = folder / "helder.png"
        dark = folder / "zwart.png"
        _render_gray_base(gray, 0)
        _render_gray_base(shifted, 70)
        _render_clear_base(clear, 0)
        _render_film(dark, 0, 220)
        self.assertIsNone(load_profile(gray).perforations)
        gray_profile = load_profile(gray, perforation_mode="grijs")
        self.assertIsNotNone(gray_profile.perforations)
        moved = load_profile(shifted, perforation_mode="grijs")
        shift, _correlation = match_hole_positions(
            gray_profile.perforations,
            moved.perforations,
            200,
            background="grijs",
        )
        self.assertEqual(shift, 70)
        self.assertIsNone(load_profile(clear).perforations)
        self.assertIsNotNone(load_profile(clear, perforation_mode="transparant").perforations)
        self.assertIsNotNone(load_profile(dark).perforations)
        self.assertIsNotNone(load_profile(dark, perforation_mode="transparant").perforations)
        destination = folder / "weg"
        summary = run_scan(
            folder,
            destination,
            "grijs.png",
            200,
            50,
            0,
            40,
            move=True,
            perforation_mode="grijs",
        )
        self.assertIn("grijs-70.png", {item.name for item in summary.decisions if item.action == "move"})
        report = (destination / "framepositie-rapport.txt").read_text(encoding="utf-8")
        self.assertIn("Perforatie-achtergrond: grijs", report)

    def test_a_marked_region_keeps_a_hole_inside_and_removes_one_outside(self) -> None:
        folder = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, folder, True)
        _render_film(folder / "ref.png", 0, 200)
        _render_film(folder / "binnen.png", 80, 200, hole_shift=8)
        _render_film(folder / "buiten.png", 0, 200, hole_shift=80)
        region = {"left": 0, "top": 140, "right": 40, "bottom": 200}
        summary = run_scan(
            folder,
            folder / "weg",
            "ref.png",
            200,
            50,
            0,
            move=True,
            perforation_region=region,
        )
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["binnen.png"].action, "keep")
        self.assertIn("binnen het gebied", by_name["binnen.png"].detail)
        self.assertEqual(by_name["buiten.png"].action, "move")
        self.assertIn("buiten het gebied", by_name["buiten.png"].detail)
        report = (folder / "weg" / "framepositie-rapport.txt").read_text(encoding="utf-8")
        self.assertIn("Perforatiegebied: links 0 px, rechts 40 px, boven 140 px, onder 200 px", report)

    def test_batch_keeps_each_range_settings_and_moves_only_inside_them(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        summary = run_batch(
            folder,
            Path(str(demo["destination"])),
            [
                {
                    "fromFrame": 1,
                    "toFrame": 6,
                    "referenceName": "frame_0000.png",
                    "lineY": 120,
                    "tolerance": 8,
                    "searchRadius": 80,
                    "sensitivity": 20,
                },
                {
                    "fromFrame": 8,
                    "toFrame": 12,
                    "referenceName": "frame_0000.png",
                    "lineY": 120,
                    "tolerance": 8,
                    "searchRadius": 80,
                    "sensitivity": 90,
                },
            ],
        )
        self.assertEqual(summary.start_frames, 11)
        self.assertEqual(summary.moved, 3)
        moved = {item.name for item in summary.decisions if item.action == "move"}
        self.assertEqual(moved, {"frame_0003.png", "frame_0007.png", "frame_0010.png"})
        self.assertTrue((folder / "frame_0002.png").exists())
        self.assertTrue((folder / "frame_0006.png").exists())
        report = Path(str(summary.report)).read_text(encoding="utf-8")
        self.assertIn("Range: 1-6 · gevoeligheid 20", report)
        self.assertIn("Range: 8-12 · gevoeligheid 90", report)

    def test_range_outside_the_folder_is_refused(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        with self.assertRaises(ScanError):
            run_batch(
                folder,
                Path(str(demo["destination"])),
                [{"fromFrame": 100, "toFrame": 200, "referenceName": "frame_0000.png", "lineY": 120, "tolerance": 8, "searchRadius": 80, "sensitivity": 50}],
            )

    def test_only_a_frame_line_beyond_the_allowance_is_moved(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-film-"))
        self.addCleanup(shutil.rmtree, folder, True)
        line = 250
        _render_film(folder / "ref.png", 0, line)
        _render_film(folder / "binnen.png", 20, line)
        _render_film(folder / "ook-binnen.png", -15, line)
        _render_film(folder / "IMG00539.png", 70, line, hole_shift=70)
        summary = run_scan(folder, folder / "uit", "ref.png", line, 50, 30, move=True)
        moved = {item.name for item in summary.decisions if item.action == "move"}
        self.assertEqual(moved, {"IMG00539.png"})
        kept = {item.name: item.shift for item in summary.decisions if item.action == "keep"}
        self.assertEqual(kept["binnen.png"], 0)
        self.assertEqual(kept["ook-binnen.png"], 0)
        bad = next(item for item in summary.decisions if item.name == "IMG00539.png")
        self.assertGreaterEqual(bad.shift, 66)
        self.assertLessEqual(bad.shift, 74)
        self.assertIn("perforaties", bad.detail)
        self.assertFalse((folder / "IMG00539.png").exists())
        self.assertTrue((folder / "binnen.png").exists())

    def test_a_scene_change_stays_and_a_shifted_bar_is_removed(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-scene-"))
        self.addCleanup(shutil.rmtree, folder, True)
        line = 250
        _render_film(folder / "ref.png", 0, line)
        scene = folder / "scene.png"
        _render_film(scene, 0, line)
        image = Image.open(scene)
        pixels = image.load()
        for y in range(50, line - 40):
            for x in range(50, 170):
                pixels[x, y] = 210 if (x + y) % 5 else 60
        image.save(scene)
        _render_film(folder / "balk.png", 80, line)
        summary = run_scan(folder, folder / "uit", "ref.png", line, 50, 30, move=True)
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["scene.png"].action, "keep")
        self.assertIn("perforaties", by_name["scene.png"].detail)
        self.assertEqual(by_name["balk.png"].action, "move")
        self.assertIn("beeldovergang", by_name["balk.png"].detail)
        self.assertTrue(scene.exists())
        self.assertFalse((folder / "balk.png").exists())

    def test_a_black_title_card_follows_the_perforations(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-titel-"))
        self.addCleanup(shutil.rmtree, folder, True)
        _render_title_card(folder / "ref.png")
        _render_title_card(folder / "titel.png", text_shift=90)
        _render_title_card(folder / "sprong.png", text_shift=90, hole_shift=80)
        summary = run_scan(folder, folder / "uit", "ref.png", 200, 50, 30, move=True)
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["titel.png"].action, "keep", by_name["titel.png"].detail)
        self.assertIn("perforaties", by_name["titel.png"].detail)
        self.assertNotIn("beeldovergang", by_name["titel.png"].detail)
        self.assertEqual(by_name["sprong.png"].action, "move", by_name["sprong.png"].detail)
        self.assertIn("perforaties", by_name["sprong.png"].detail)
        self.assertGreaterEqual(abs(by_name["sprong.png"].shift), 60)
        self.assertTrue((folder / "titel.png").exists())
        self.assertFalse((folder / "sprong.png").exists())

    def test_perforations_keep_a_scene_change_and_remove_a_jumped_scan(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-perf-"))
        self.addCleanup(shutil.rmtree, folder, True)
        line = 250
        _render_film(folder / "ref.png", 0, line)
        _render_film(folder / "overgang.png", 80, line)
        _render_film(folder / "sprong.png", 80, line, hole_shift=80)
        summary = run_scan(folder, folder / "uit", "ref.png", line, 50, 30, move=True)
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["overgang.png"].action, "move")
        self.assertIn("beeldovergang", by_name["overgang.png"].detail)
        self.assertEqual(by_name["sprong.png"].action, "move")
        self.assertIn("perforaties", by_name["sprong.png"].detail)
        self.assertGreaterEqual(abs(by_name["sprong.png"].shift), 66)
        self.assertFalse((folder / "overgang.png").exists())
        self.assertFalse((folder / "sprong.png").exists())

    def test_holes_in_the_clear_rebate_are_measured(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-16mm-"))
        self.addCleanup(shutil.rmtree, folder, True)
        _render_clear_rebate(folder / "ref.png", 0)
        _render_clear_rebate(folder / "sprong.png", 70)
        reference = load_profile(folder / "ref.png")
        self.assertIsNotNone(reference.perforations)
        summary = run_scan(folder, folder / "uit", "ref.png", 249, 50, 30, move=True)
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["sprong.png"].action, "move")
        self.assertIn("perforaties", by_name["sprong.png"].detail)
        self.assertGreaterEqual(abs(by_name["sprong.png"].shift), 60)
        self.assertFalse((folder / "sprong.png").exists())

    def test_a_hole_match_far_from_the_frame_bar_stays(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-gat-"))
        self.addCleanup(shutil.rmtree, folder, True)
        line = 250
        _render_film(folder / "ref.png", 0, line)
        _render_film(folder / "mist.png", 0, line, hole_shift=120)
        _render_film(folder / "sprong.png", 120, line, hole_shift=120)
        summary = run_scan(folder, folder / "uit", "ref.png", line, 50, 30, move=True)
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["mist.png"].action, "keep")
        self.assertIn("beeldovergang", by_name["mist.png"].detail)
        self.assertEqual(by_name["sprong.png"].action, "move")
        self.assertTrue((folder / "mist.png").exists())
        self.assertFalse((folder / "sprong.png").exists())

    def test_a_bright_patch_in_the_rebate_does_not_move_a_correct_frame(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-vlek-"))
        self.addCleanup(shutil.rmtree, folder, True)
        line = 250
        _render_film(folder / "ref.png", 0, line)
        patch = folder / "vlek.png"
        _render_film(patch, 0, line)
        image = Image.open(patch)
        pixels = image.load()
        for y in range(200, 226):
            for x in list(range(8, 30)) + list(range(image.width - 30, image.width - 8)):
                pixels[x, y] = 250
        image.save(patch)
        summary = run_scan(folder, folder / "uit", "ref.png", line, 50, 30, move=True)
        decision = next(item for item in summary.decisions if item.name == "vlek.png")
        self.assertEqual(decision.action, "keep")
        self.assertTrue(patch.exists())

    def test_a_shared_modest_shift_stays_and_an_isolated_jump_goes(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-reeks-"))
        self.addCleanup(shutil.rmtree, folder, True)
        line = 250
        _render_film(folder / "frame_00.png", 0, line, height=720)
        for name in ("frame_01.png", "frame_02.png", "frame_03.png"):
            _render_film(folder / name, 60, line, hole_shift=60, height=720)
        _render_film(folder / "frame_04.png", 0, line, height=720)
        _render_film(folder / "frame_05.png", 160, line, hole_shift=160, height=720)
        _render_film(folder / "frame_06.png", 0, line, height=720)
        summary = run_scan(folder, folder / "uit", "frame_00.png", line, 50, 30, move=True)
        by_name = {item.name: item for item in summary.decisions}
        for name in ("frame_01.png", "frame_02.png", "frame_03.png"):
            self.assertEqual(by_name[name].action, "keep", by_name[name].detail)
            self.assertIn("omliggende", by_name[name].detail)
            self.assertTrue((folder / name).exists())
        self.assertEqual(by_name["frame_05.png"].action, "move")
        self.assertGreaterEqual(abs(by_name["frame_05.png"].shift), 140)
        self.assertFalse((folder / "frame_05.png").exists())
        self.assertEqual(summary.moved, 1)

    def test_a_run_of_large_jumps_is_still_removed(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-grote-sprong-"))
        self.addCleanup(shutil.rmtree, folder, True)
        line = 250
        _render_film(folder / "frame_00.png", 0, line, height=720)
        for name in ("frame_01.png", "frame_02.png", "frame_03.png"):
            _render_film(folder / name, 160, line, hole_shift=160, height=720)
        summary = run_scan(folder, folder / "uit", "frame_00.png", line, 50, 30, move=True)
        moved = {item.name for item in summary.decisions if item.action == "move"}
        self.assertEqual(moved, {"frame_01.png", "frame_02.png", "frame_03.png"})
        self.assertEqual(summary.moved, 3)

    def test_a_shallow_upward_jump_is_removed_when_the_picture_stays(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-hoog-"))
        self.addCleanup(shutil.rmtree, folder, True)
        _render_repeating(folder / "ref.png", 560, 180)
        _render_repeating(folder / "hoog.png", 400, 40)
        _render_repeating(folder / "zelfde.png", 560, 40)
        summary = run_scan(folder, folder / "uit", "ref.png", 620, 50, 200, move=True)
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["hoog.png"].action, "move")
        self.assertIn("beeldovergang", by_name["hoog.png"].detail)
        self.assertLess(by_name["hoog.png"].shift, -50)
        self.assertEqual(by_name["zelfde.png"].action, "keep")
        self.assertFalse((folder / "hoog.png").exists())
        self.assertTrue((folder / "zelfde.png").exists())

    def test_top_edge_keeps_a_false_frame_line_and_removes_a_real_jump(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-bovenrand-"))
        self.addCleanup(shutil.rmtree, folder, True)
        top, bottom = 91, 366
        _render_edges(folder / "ref.png", 0, 0)
        _render_edges(folder / "vals.png", 0, -50)
        _render_edges(folder / "echt.png", -50, -50)
        _render_edges(folder / "sliver.png", -60, 0)
        summary = run_scan(
            folder, folder / "uit", "ref.png", bottom, 40, 30, move=True, top_line_y=top
        )
        by_name = {item.name: item for item in summary.decisions}
        self.assertEqual(by_name["vals.png"].action, "move")
        self.assertIn("beeldovergang", by_name["vals.png"].detail)
        self.assertEqual(by_name["echt.png"].action, "move")
        self.assertEqual(by_name["sliver.png"].action, "keep")
        self.assertFalse((folder / "vals.png").exists())
        self.assertFalse((folder / "echt.png").exists())
        self.assertTrue((folder / "sliver.png").exists())
        report = (folder / "uit" / "framepositie-rapport.txt").read_text(encoding="utf-8")
        self.assertIn("Bovenrand: 91 px", report)
        self.assertIn("Bij twijfel beslist de bovenrand.", report)

    def test_restore_puts_frames_back_and_deletes_the_report(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        destination = Path(str(demo["destination"]))
        run_scan(
            folder,
            destination,
            str(demo["referenceName"]),
            int(demo["lineY"]),
            int(demo["tolerance"]),
            int(demo["searchRadius"]),
            move=True,
        )
        self.assertFalse((folder / "frame_0003.png").exists())
        self.assertTrue((destination / "framepositie-rapport.txt").exists())
        restored = restore_moved(folder, destination)
        self.assertEqual(restored.restored, 3)
        self.assertTrue(restored.report_removed)
        self.assertTrue((folder / "frame_0003.png").exists())
        self.assertTrue((folder / "frame_0007.png").exists())
        self.assertTrue((folder / "frame_0010.png").exists())
        self.assertFalse((destination / "framepositie-rapport.txt").exists())
        self.assertEqual(len(list_frames(folder)), 12)

    def test_rename_renumbers_the_source_and_leaves_removed_frames(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-naam-"))
        self.addCleanup(shutil.rmtree, folder, True)
        for name in ("IMG0010.png", "IMG0002.png"):
            Image.new("L", (8, 8), 20).save(folder / name)
        (folder / "notitie.txt").write_text("blijft", encoding="utf-8")
        removed = folder / "uit"
        removed.mkdir()
        Image.new("L", (8, 8), 20).save(removed / "IMG0003.png")
        summary = rename_frames(folder, "Frame")
        self.assertEqual(summary.renamed, 2)
        self.assertEqual(summary.prefix, "Frame")
        self.assertEqual(
            summary.names,
            [("IMG0002.png", "Frame0001.png"), ("IMG0010.png", "Frame0002.png")],
        )
        self.assertTrue((folder / "Frame0001.png").is_file())
        self.assertTrue((folder / "Frame0002.png").is_file())
        self.assertFalse((folder / "IMG0002.png").exists())
        self.assertEqual((folder / "notitie.txt").read_text(encoding="utf-8"), "blijft")
        self.assertTrue((removed / "IMG0003.png").is_file())
        again = rename_frames(folder, "")
        self.assertEqual(again.renamed, 0)
        self.assertEqual(again.prefix, "Frame")

    def test_rename_can_use_a_name_that_is_already_in_the_folder(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-wissel-"))
        self.addCleanup(shutil.rmtree, folder, True)
        Image.new("L", (8, 8), 20).save(folder / "Frame0001.png")
        Image.new("L", (8, 8), 30).save(folder / "extra.png")
        summary = rename_frames(folder, "Rol-")
        self.assertEqual(summary.renamed, 2)
        self.assertEqual([item[1] for item in summary.names], ["Rol-0001.png", "Rol-0002.png"])
        self.assertEqual(len(list_frames(folder)), 2)
        with self.assertRaises(ScanError):
            clean_prefix("Frame/1")

    def test_transfer_moves_only_the_chosen_frames_either_way(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-kies-"))
        self.addCleanup(shutil.rmtree, folder, True)
        kept = folder / "goed"
        rejected = folder / "fout"
        kept.mkdir()
        rejected.mkdir()
        for name in ("a.png", "b.png"):
            Image.new("L", (8, 4), 20).save(kept / name)
        Image.new("L", (8, 4), 40).save(rejected / "c.png")
        gone = transfer_frames(kept, rejected, ["b.png"])
        self.assertEqual(gone.moved, [("b.png", "b.png")])
        self.assertFalse((kept / "b.png").exists())
        self.assertTrue((rejected / "b.png").is_file())
        self.assertTrue((kept / "a.png").is_file())
        back = transfer_frames(rejected, kept, ["b.png", "ontbreekt.png"])
        self.assertEqual([item[0] for item in back.moved], ["b.png"])
        self.assertEqual(back.missing, ["ontbreekt.png"])
        self.assertTrue((kept / "b.png").is_file())
        with self.assertRaises(ScanError):
            transfer_frames(kept, rejected, ["../c.png"])

    def test_dry_run_does_not_move_files(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        summary = run_scan(
            folder,
            Path(str(demo["destination"])),
            str(demo["referenceName"]),
            int(demo["lineY"]),
            int(demo["tolerance"]),
            int(demo["searchRadius"]),
            move=False,
        )
        self.assertEqual(summary.moved, 0)
        self.assertEqual(summary.outside, 3)
        self.assertEqual(len(list_frames(folder)), 12)

    def test_same_folder_is_refused(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        with self.assertRaises(ScanError):
            run_scan(folder, folder, "frame_0000.png", 120, 8, 80, move=True)

    def test_existing_destination_name_gets_a_suffix(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        destination = Path(str(demo["destination"]))
        destination.mkdir()
        (destination / "frame_0003.png").write_bytes(b"already")
        run_scan(folder, destination, "frame_0000.png", 120, 8, 80, move=True)
        self.assertEqual((destination / "frame_0003.png").read_bytes(), b"already")
        self.assertTrue((destination / "frame_0003-1.png").exists())

    def test_unreadable_frame_stays(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        (folder / "frame_0099.png").write_text("geen beeld", encoding="utf-8")
        summary = run_scan(folder, Path(str(demo["destination"])), "frame_0000.png", 120, 8, 80)
        self.assertEqual(summary.start_frames, 13)
        self.assertEqual(summary.unreadable, 1)
        self.assertTrue((folder / "frame_0099.png").exists())

    def test_cancel_stops_before_the_end(self) -> None:
        demo = create_demo()
        folder = Path(str(demo["folder"]))
        self.addCleanup(shutil.rmtree, folder, True)
        seen = {"count": 0}

        def cancel() -> bool:
            seen["count"] += 1
            return seen["count"] > 2

        summary = run_scan(
            folder,
            Path(str(demo["destination"])),
            "frame_0000.png",
            120,
            8,
            80,
            cancel=cancel,
        )
        self.assertTrue(summary.cancelled)
        self.assertLess(len(summary.decisions), 12)
        self.assertEqual(summary.start_frames, 12)

    def test_natural_order(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-order-"))
        self.addCleanup(shutil.rmtree, folder, True)
        for name in ("frame_10.png", "frame_2.png", "frame_1.png"):
            render_pattern(40, 30, 12, 0).save(folder / name)
        names = [path.name for path in list_frames(folder)]
        self.assertEqual(names, ["frame_1.png", "frame_2.png", "frame_10.png"])


class DpxTests(unittest.TestCase):
    def test_eight_bit_and_ten_bit_profiles_follow_the_bright_row(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-dpx-"))
        self.addCleanup(shutil.rmtree, folder, True)
        eight = folder / "eight.dpx"
        _write_dpx(eight, width=4, height=6, bit_size=8, bright_row=4)
        profile = load_profile(eight)
        self.assertEqual(profile.height, 6)
        self.assertEqual(profile.profile.index(max(profile.profile)), 4)

        ten = folder / "ten.dpx"
        _write_dpx(ten, width=2, height=2, bit_size=10, bright_row=1)
        profile = load_profile(ten)
        self.assertGreater(profile.profile[1], profile.profile[0])

    def test_bottom_up_orientation_flips_the_profile(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-dpx-"))
        self.addCleanup(shutil.rmtree, folder, True)
        path = folder / "bottom.dpx"
        _write_dpx(path, width=4, height=5, bit_size=8, bright_row=0, orientation=2)
        profile = load_profile(path)
        self.assertEqual(profile.profile.index(max(profile.profile)), 4)


class ServerTests(unittest.TestCase):
    def setUp(self) -> None:
        reset_state()
        self.settings_file = Path(tempfile.mkdtemp(prefix="framepositie-settings-")) / "settings.json"
        self.addCleanup(shutil.rmtree, self.settings_file.parent, True)
        self._previous_settings = os.environ.get("FRAMEPOSITIE_SETTINGS")
        os.environ["FRAMEPOSITIE_SETTINGS"] = str(self.settings_file)
        self.server = make_server("127.0.0.1", 0)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        self.base = f"http://127.0.0.1:{self.server.server_address[1]}"

    def tearDown(self) -> None:
        self.server.shutdown()
        self.server.server_close()
        reset_state()
        if self._previous_settings is None:
            os.environ.pop("FRAMEPOSITIE_SETTINGS", None)
        else:
            os.environ["FRAMEPOSITIE_SETTINGS"] = self._previous_settings

    def test_demo_scan_reports_start_and_moved_counts(self) -> None:
        demo = self._post("/api/demo", {})
        folder = Path(demo["folder"])
        self.addCleanup(shutil.rmtree, folder, True)
        self.assertEqual(demo["startFrames"], 12)
        self._post(
            "/api/scan",
            {
                "referenceName": demo["referenceName"],
                "lineY": demo["lineY"],
                "tolerance": demo["tolerance"],
                "searchRadius": demo["searchRadius"],
                "destination": demo["destination"],
                "move": True,
            },
        )
        job = self._wait_until_done()
        self.assertEqual(job["startFrames"], 12)
        self.assertEqual(job["moved"], 3)
        self.assertEqual(len(job["movedFiles"]), 3)
        self.assertEqual(len(job["frames"]), 9)
        page = urllib.request.urlopen(self.base + "/", timeout=5)
        html = page.read().decode("utf-8")
        self.assertIn("Gevonden startframes", html)
        self.assertIn("Binnen tolerantie", html)
        self.assertIn("Buiten tolerantie", html)
        self.assertIn('id="keptCount" class="count-ok"', html)
        self.assertIn('id="outsideCount" class="count-bad"', html)
        self.assertIn("Verplaatste frames", html)
        self.assertIn("Schijf", html)
        self.assertIn("Startframe", html)
        self.assertIn("Vaste map voor verwijderde frames", html)
        self.assertIn('draggable="false"', html)
        self.assertNotIn("zoekgebied", html)
        self.assertIn("Pixelafwijking", html)
        self.assertIn("De gouden band rond de lijn is diezelfde afwijking.", html)
        self.assertIn("Bovenrand", html)
        self.assertIn("perforaties", html)
        self.assertIn("Achtergrond bij de perforaties", html)
        self.assertIn("Donker", html)
        self.assertIn("Grijs", html)
        self.assertIn("Transparant", html)
        self.assertIn("Perforatiegebied", html)
        self.assertIn("Gebied tekenen", html)
        self.assertIn("Preset bewaren", html)
        self.assertIn('id="loadPresetButton"', html)
        self.assertIn(">Laden<", html)
        self.assertIn('id="presetPicker"', html)
        self.assertIn("Mappen", html)
        self.assertIn("<details", html)
        self.assertIn("Projectnaam", html)
        self.assertIn(">Sluiten<", html)
        self.assertIn('id="projectOpen" class="tone-yellow">Laden<', html)
        self.assertIn('id="frameUp" class="tone-purple"', html)
        self.assertIn('id="frameDown" class="tone-cyan"', html)
        self.assertIn(">Bewaren<", html)
        self.assertIn(">Nieuw<", html)
        self.assertIn("◀ Omhoog", html)
        self.assertIn("Omlaag ▶", html)
        self.assertIn('id="projectSave" class="tone-red"', html)
        self.assertIn('id="projectNew" class="tone-green"', html)
        self.assertIn('id="projectClose" class="tone-orange"', html)
        self.assertIn('id="restore" class="tone-red"', html)
        self.assertIn('id="renameFrames"', html)
        self.assertIn('id="renamePrefix"', html)
        self.assertIn('value="Frame"', html)
        self.assertIn('id="useReference" class="tone-green"', html)
        self.assertIn("panel-heading", html)
        self.assertIn('class="shift-panel"', html)
        self.assertIn('id="drawRegion" class="tone-green"', html)
        self.assertIn('class="panel-name"', html)
        self.assertIn('aria-label="Previewgrootte"', html)
        self.assertIn('class="panel-board"', html)
        self.assertIn('class="stage-nav"', html)
        self.assertIn('id="openOverview"', html)
        self.assertIn(">Overzicht<", html)
        self.assertIn('id="openLog"', html)
        self.assertIn(">Logbestanden<", html)
        with urllib.request.urlopen(self.base + "/app.css", timeout=5) as style:
            css = style.read().decode("utf-8")
        self.assertIn("button.tone-red", css)
        self.assertIn("#3c3c3c", css)
        self.assertIn("#efeae2", css)
        self.assertIn("#767676", css)
        self.assertIn("button.tone-purple", css)
        self.assertIn("button.tone-cyan", css)
        self.assertIn("--subpanel: #322c25", css)
        self.assertIn("--panel-accent: #3ec6d6", css)
        self.assertIn("--panel-accent: #7dcea0", css)
        self.assertIn("--panel-accent: #c9a0e8", css)
        self.assertIn("--panel-accent: #e08a72", css)
        with urllib.request.urlopen(self.base + "/app.js", timeout=5) as script:
            script_text = script.read().decode("utf-8")
        self.assertIn("SD_PREVIEW = 720", script_text)
        self.assertIn('button.className = here ? "tone-red" : "tone-green"', script_text)
        self.assertIn('textContent = "Wissen"', script_text)
        self.assertNotIn('textContent = "Weg"', script_text)
        self.assertIn("justify-content: flex-start", css)
        self.assertIn("margin-left: auto", css)
        self.assertIn("Wegfilteren boven", html)
        self.assertIn("Range toevoegen", html)
        self.assertIn("Batch uitvoeren", html)
        self.assertIn("Terugzetten", html)
        self.assertIn("Weinig contrast", html)
        self.assertIn("Hoog contrast", html)

    def test_settings_keep_the_line_and_fixed_removed_folder(self) -> None:
        saved = self._post(
            "/api/settings",
            {"lineY": 840, "fixedFolder": True, "fixedDestination": "D:\\verwijderd"},
        )
        self.assertEqual(saved["lineY"], 840)
        self.assertTrue(saved["fixedFolder"])
        with urllib.request.urlopen(self.base + "/api/settings", timeout=5) as response:
            again = json.loads(response.read().decode("utf-8"))
        self.assertEqual(again["fixedDestination"], "D:\\verwijderd")
        self.assertEqual(again["lineY"], 840)
        tuned = self._post("/api/settings", {"sensitivity": 15})
        self.assertEqual(tuned["sensitivity"], 15)
        self.assertEqual(tuned["lineY"], 840)
        full = self._post(
            "/api/settings",
            {
                "sourcePath": "D:\\frames",
                "destination": "D:\\verwijderd",
                "tolerance": 50,
                "referenceName": "IMG00500.JPG",
                "moveFiles": False,
                "frameIndex": 12,
            },
        )
        self.assertEqual(full["sourcePath"], "D:\\frames")
        self.assertEqual(full["destination"], "D:\\verwijderd")
        self.assertEqual(full["tolerance"], 50)
        self.assertEqual(full["referenceName"], "IMG00500.JPG")
        self.assertFalse(full["moveFiles"])
        self.assertEqual(full["frameIndex"], 12)
        self.assertEqual(full["lineY"], 840)
        placed = self._post("/api/settings", {"topLineY": 148})
        self.assertEqual(placed["topLineY"], 148)
        self.assertEqual(placed["lineY"], 840)
        cleared = self._post("/api/settings", {"topLineY": None})
        self.assertIsNone(cleared["topLineY"])
        stored = self._post(
            "/api/settings",
            {
                "ranges": [
                    {
                        "id": "rol-a",
                        "folder": "D:\\frames",
                        "fromFrame": 100,
                        "toFrame": 200,
                        "referenceName": "IMG00100.JPG",
                        "lineY": 2239,
                        "tolerance": 12,
                        "searchRadius": 200,
                        "sensitivity": 20,
                        "perforationMode": "transparant",
                        "selected": True,
                    }
                ]
            },
        )
        self.assertEqual(stored["ranges"][0]["sensitivity"], 20)
        self.assertEqual(stored["ranges"][0]["toFrame"], 200)
        self.assertEqual(stored["ranges"][0]["perforationMode"], "transparant")
        chosen = self._post("/api/settings", {"perforationMode": "grijs", "tolerance": 12})
        self.assertEqual(chosen["perforationMode"], "grijs")
        self.assertEqual(chosen["tolerance"], 12)
        self.assertEqual(chosen["presets"]["grijs"]["sensitivity"], 40)
        self.assertEqual(chosen["presets"]["transparant"]["tolerance"], 80)
        self.assertEqual(chosen["lineY"], 840)
        with self.assertRaises(urllib.error.HTTPError):
            self._post("/api/settings", {"perforationMode": "blauw"})
        boxed = self._post(
            "/api/settings",
            {"perforationRegion": {"left": 20, "top": 400, "right": 80, "bottom": 700}},
        )
        self.assertEqual(boxed["perforationRegion"], {"left": 20, "top": 400, "right": 80, "bottom": 700})
        self.assertEqual(boxed["lineY"], 840)
        cleared_region = self._post("/api/settings", {"perforationRegion": None})
        self.assertIsNone(cleared_region["perforationRegion"])
        with self.assertRaises(urllib.error.HTTPError):
            self._post("/api/settings", {"perforationRegion": {"left": 1, "top": 1, "right": 2, "bottom": 2}})
        named = self._post(
            "/api/settings",
            {
                "regionPresets": [
                    {
                        "id": "links",
                        "name": "16mm links",
                        "region": {"left": 10, "top": 90, "right": 70, "bottom": 180},
                    },
                    {
                        "id": "leeg",
                        "name": "  ",
                        "region": {"left": 4, "top": 8, "right": 20, "bottom": 40},
                    },
                ],
                "panels": {"folders": False, "perforations": True},
            },
        )
        self.assertEqual(named["regionPresets"][0]["name"], "16mm links")
        self.assertEqual(named["regionPresets"][0]["region"]["left"], 10)
        self.assertEqual(named["regionPresets"][1]["name"], "4–20 × 8–40")
        self.assertFalse(named["panels"]["folders"])
        self.assertTrue(named["panels"]["perforations"])
        self.assertEqual(named["lineY"], 840)
        sized = self._post("/api/settings", {"panelRatio": 0.42})
        self.assertEqual(sized["panelRatio"], 0.42)
        automatic = self._post("/api/settings", {"panelRatio": None})
        self.assertIsNone(automatic["panelRatio"])
        with self.assertRaises(urllib.error.HTTPError):
            self._post("/api/settings", {"lineY": -3})

    def test_project_file_keeps_every_setting(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-project-"))
        self.addCleanup(shutil.rmtree, folder, True)
        saved = self._post(
            "/api/project/save",
            {
                "directory": str(folder),
                "name": "Rol 12",
                "settings": {
                    "lineY": 2196,
                    "topLineY": 152,
                    "tolerance": 80,
                    "sensitivity": 50,
                    "perforationMode": "donker",
                    "sourcePath": str(folder),
                    "destination": str(folder / "uit"),
                    "perforationRegion": {"left": 160, "top": 2050, "right": 720, "bottom": 2480},
                    "regionPresets": [
                        {
                            "id": "links",
                            "name": "16mm links",
                            "region": {"left": 160, "top": 2050, "right": 720, "bottom": 2480},
                        }
                    ],
                    "ranges": [
                        {
                            "id": "deel",
                            "folder": str(folder),
                            "fromFrame": 10,
                            "toFrame": 20,
                            "referenceName": "beeld.jpg",
                            "lineY": 2196,
                            "topLineY": 152,
                            "tolerance": 80,
                            "searchRadius": 0,
                            "sensitivity": 40,
                            "selected": True,
                        }
                    ],
                    "panels": {"folders": False, "lines": True},
                },
            },
        )
        self.assertTrue(saved["path"].endswith("Rol 12.framepositie.json"))
        self.assertEqual(saved["name"], "Rol 12")
        self.assertEqual(saved["settings"]["lineY"], 2196)
        self.assertEqual(saved["settings"]["perforationRegion"]["left"], 160)
        opened = self._post("/api/project/open", {"path": saved["path"]})
        self.assertEqual(opened["settings"]["topLineY"], 152)
        self.assertEqual(opened["settings"]["regionPresets"][0]["name"], "16mm links")
        self.assertEqual(opened["settings"]["ranges"][0]["fromFrame"], 10)
        self.assertEqual(opened["settings"]["ranges"][0]["sensitivity"], 40)
        self.assertFalse(opened["settings"]["panels"]["folders"])
        self.assertEqual(opened["settings"]["destination"], str(folder / "uit"))
        listed = json.loads(
            urllib.request.urlopen(
                self.base + "/api/browse?path=" + urllib.parse.quote(str(folder)) + "&files=project",
                timeout=5,
            ).read().decode("utf-8")
        )
        self.assertIn("Rol 12.framepositie.json", listed["files"])
        closed = self._post("/api/project/close", {})
        self.assertEqual(closed["projectPath"], "")
        self.assertEqual(closed["projectName"], "")
        self.assertIsNone(closed["lineY"])
        self.assertTrue(Path(saved["path"]).is_file())
        with self.assertRaises(urllib.error.HTTPError):
            self._post("/api/project/save", {"directory": str(folder), "name": "   ", "settings": {}})

    def test_browse_lists_drives_for_the_frame_folder(self) -> None:
        with urllib.request.urlopen(self.base + "/api/browse?path=.", timeout=5) as response:
            payload = json.loads(response.read().decode("utf-8"))
        self.assertIn("/", payload["drives"])
        self.assertEqual(payload["drive"], "/")

    def test_thumbnail_keeps_the_aspect_and_transfer_refuses_a_path(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-duim-"))
        self.addCleanup(shutil.rmtree, folder, True)
        Image.new("RGB", (80, 40), (20, 30, 40)).save(folder / "breed.png")
        query = urllib.parse.urlencode({"path": str(folder), "name": "breed.png", "size": "64"})
        with urllib.request.urlopen(self.base + "/api/thumb?" + query, timeout=5) as response:
            payload = response.read()
            self.assertEqual(response.headers.get("Content-Type"), "image/jpeg")
        thumb = Image.open(io.BytesIO(payload))
        self.assertEqual(thumb.size, (64, 32))
        with self.assertRaises(urllib.error.HTTPError):
            urllib.request.urlopen(
                self.base + "/api/thumb?" + urllib.parse.urlencode(
                    {"path": str(folder), "name": "../breed.png", "size": "64"}
                ),
                timeout=5,
            )
        other = folder / "weg"
        other.mkdir()
        moved = self._post("/api/transfer", {"from": str(folder), "to": str(other), "names": ["breed.png"]})
        self.assertEqual(moved["count"], 1)
        self.assertTrue((other / "breed.png").is_file())

    def test_log_viewer_reads_a_text_file_and_refuses_another_type(self) -> None:
        folder = Path(tempfile.mkdtemp(prefix="framepositie-log-"))
        self.addCleanup(shutil.rmtree, folder, True)
        (folder / "framepositie-rapport.txt").write_text("Verplaatste frames: 2\nmove\tIMG0002.JPG\t80\n", encoding="utf-8")
        (folder / "notitie.log").write_text("een logregel", encoding="utf-8")
        Image.new("L", (4, 4), 1).save(folder / "plaatje.png")
        query = urllib.parse.urlencode({"source": str(folder), "destination": str(folder / "ontbreekt")})
        with urllib.request.urlopen(self.base + "/api/logs?" + query, timeout=5) as response:
            listed = json.loads(response.read().decode("utf-8"))
        names = [item["name"] for item in listed["folders"][0]["files"]]
        self.assertEqual(names, ["framepositie-rapport.txt", "notitie.log"])
        self.assertEqual(listed["folders"][1]["files"], [])
        text_query = urllib.parse.urlencode({"path": str(folder), "name": "notitie.log"})
        with urllib.request.urlopen(self.base + "/api/text?" + text_query, timeout=5) as response:
            body = json.loads(response.read().decode("utf-8"))
        self.assertEqual(body["text"], "een logregel")
        self.assertFalse(body["truncated"])
        with self.assertRaises(urllib.error.HTTPError):
            urllib.request.urlopen(
                self.base + "/api/text?" + urllib.parse.urlencode({"path": str(folder), "name": "plaatje.png"}),
                timeout=5,
            )

    def test_a_closed_thumbnail_connection_stays_quiet(self) -> None:
        class Closed(Handler):
            def __init__(self) -> None:
                self.close_connection = False
                self.wfile = self

            def send_response(self, code: int, message: str | None = None) -> None:
                return

            def send_header(self, keyword: str, value: str) -> None:
                return

            def end_headers(self) -> None:
                return

            def write(self, payload: bytes) -> None:
                raise ConnectionAbortedError(10053, "De verbinding is verbroken")

        handler = Closed()
        handler._send_bytes(200, b"jpeg", "image/jpeg")
        self.assertTrue(handler.close_connection)

    def _post(self, path: str, payload: dict) -> dict:
        request = urllib.request.Request(
            self.base + path,
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        with urllib.request.urlopen(request, timeout=10) as response:
            return json.loads(response.read().decode("utf-8"))

    def _wait_until_done(self) -> dict:
        for _ in range(100):
            with urllib.request.urlopen(self.base + "/api/job", timeout=5) as response:
                job = json.loads(response.read().decode("utf-8"))
            if job.get("error"):
                self.fail(job["error"])
            if job.get("done") and not job.get("running"):
                return job
            threading.Event().wait(0.05)
        self.fail("scan werd niet op tijd klaar")


def _write_dpx(
    path: Path,
    width: int,
    height: int,
    bit_size: int,
    bright_row: int,
    orientation: int = 0,
) -> None:
    header = bytearray(2048)
    header[0:4] = b"SDPX"
    struct.pack_into(">I", header, 4, 2048)
    header[8:16] = b"V1.0\x00\x00\x00\x00"
    struct.pack_into(">H", header, 768, orientation)
    struct.pack_into(">H", header, 770, 1)
    struct.pack_into(">I", header, 772, width)
    struct.pack_into(">I", header, 776, height)
    header[800] = 50
    header[803] = bit_size
    struct.pack_into(">H", header, 804, 0)
    struct.pack_into(">H", header, 806, 0)
    struct.pack_into(">I", header, 808, 2048)
    rows = []
    for y in range(height):
        bright = y == bright_row
        if bit_size == 8:
            value = 255 if bright else 0
            rows.append(bytes([value, value, value]) * width)
        else:
            value = 1023 if bright else 0
            word = (value << 22) | (value << 12) | (value << 2)
            rows.append(struct.pack(">I", word) * width)
    path.write_bytes(bytes(header) + b"".join(rows))


if __name__ == "__main__":
    unittest.main()
