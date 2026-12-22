"""Bediening: lijnen volgen de perforatie en een map wordt uitgesneden."""

from __future__ import annotations

import threading
import time
from pathlib import Path

import numpy as np
import pytest
from PIL import Image

from framesnede.server import reset_state, serve
from framesnede.synthetic import DEMO_SHIFTS, make_scan

pytest.importorskip("playwright")


def test_lines_stay_locked_while_browsing_and_the_folder_is_cut(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    output = tmp_path / "uitsnede"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1440, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede && window.__framesnede.etaText")
            assert page.evaluate(
                "() => window.__framesnede.etaText(1, 40, performance.now())"
            ) == "resterende tijd berekenen…"
            assert page.evaluate(
                "() => window.__framesnede.etaText(11, 100, performance.now() - 10000)"
            ).startswith("nog 1 min")
            page.locator("#browseOutput").scroll_into_view_if_needed()
            output_box = page.locator("#outputPath").bounding_box()
            output_button = page.locator("#browseOutput").bounding_box()
            assert page.locator("#browseOutput").inner_text() == "Output folder"
            assert output_button["y"] >= output_box["y"] + output_box["height"] - 1
            assert abs(output_button["x"] - output_box["x"]) < 4
            page.locator("#openInput").scroll_into_view_if_needed()
            input_box = page.locator("#inputPath").bounding_box()
            choose = page.locator("#browseInput").bounding_box()
            open_map = page.locator("#openInput").bounding_box()
            assert page.locator("#browseInput").inner_text() == "Kies"
            assert choose["y"] >= input_box["y"] + input_box["height"] - 1
            assert abs(choose["y"] - open_map["y"]) < 4
            assert open_map["x"] > choose["x"] + choose["width"] - 4
            page.locator("#browseOutput").click()
            page.locator("#modal").wait_for(state="visible")
            page.locator("#closeModal").click()
            page.locator("#modal").wait_for(state="hidden")
            page.locator("#browseInput").click()
            page.locator("#modal").wait_for(state="visible")
            page.locator("#dirList button").first.wait_for()
            assert page.locator("#browseMeta").inner_text().strip()
            page.locator("#closeModal").click()
            page.locator("#modal").wait_for(state="hidden")
            page.locator("#loadDemo").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            page.locator("#inputCount").get_by_text("6 frames in deze map").wait_for()
            counts = page.locator("#folderCounts").inner_text()
            assert "Bronmap: 6 frames" in counts
            assert "Doelmap: niet gekozen" in counts
            page.locator("#overlay line[data-line='left']").wait_for(state="attached")

            first = page.evaluate("() => window.__framesnede.state()")
            assert first["perforation"]["side"] == "left"
            assert first["offsets"]["right"] > first["offsets"]["left"]
            left_before = page.locator("#overlay line[data-line='left']").get_attribute("x1")

            assert page.locator("#offLeft").is_enabled()
            page.locator("#offLeft").fill(str(first["offsets"]["left"] + 15))
            page.locator("#offLeft").blur()
            top_field = page.locator("#offTop")
            top_field.click()
            top_field.press("Control+a")
            top_field.press("Backspace")
            top_field.press_sequentially("-30")
            top_field.press("Enter")
            moved = page.evaluate("() => window.__framesnede.state()")
            assert moved["offsets"]["left"] == first["offsets"]["left"] + 15
            assert moved["offsets"]["right"] == first["offsets"]["right"]
            assert moved["offsets"]["top"] == -30
            left_after = page.locator("#overlay line[data-line='left']").get_attribute("x1")
            assert float(left_after) > float(left_before)

            page.screenshot(path="/tmp/framesnede-scan.png")
            page.get_by_role("button", name="Volgende").click()
            page.wait_for_function("() => window.__framesnede.state().index === 1")
            second = page.evaluate("() => window.__framesnede.state()")
            assert second["offsets"] == moved["offsets"]
            assert second["perforation"]["anchor_x"] - moved["perforation"]["anchor_x"] == DEMO_SHIFTS[1][0]
            assert second["perforation"]["anchor_y"] - moved["perforation"]["anchor_y"] == DEMO_SHIFTS[1][1]

            page.get_by_role("button", name="Uitsnede", exact=True).click()
            page.wait_for_function(
                "() => window.__framesnede.state().mode === 'crop' "
                "&& document.getElementById('world').style.clipPath.includes('inset')"
            )
            page.screenshot(path="/tmp/framesnede-crop.png")

            page.locator("#soundEnabled").check()
            page.locator("#overlay line[data-line='sound_left']").wait_for(state="attached")
            with_sound = page.evaluate("() => window.__framesnede.state()")
            assert with_sound["sound"] is True
            assert with_sound["offsets"]["sound_right"] > with_sound["offsets"]["sound_left"]
            page.locator("#soundAttached").check()
            page.locator("#overlay line[data-line='sound_left']").wait_for(state="detached")
            page.locator("#soundAttachedHint").wait_for(state="visible")
            kept = page.evaluate("() => window.__framesnede.state()")
            assert kept["soundAttached"] is True
            assert "sound_left" not in kept["offsets"]
            assert kept["offsets"]["right"] >= with_sound["offsets"]["sound_right"]
            page.locator("#soundSeparate").check()
            page.locator("#overlay line[data-line='sound_left']").wait_for(state="attached")
            restored = page.evaluate("() => window.__framesnede.state()")
            assert restored["soundAttached"] is False
            assert restored["offsets"]["right"] == with_sound["offsets"]["right"]
            assert restored["offsets"]["sound_left"] == with_sound["offsets"]["sound_left"]
            assert restored["offsets"]["sound_right"] == with_sound["offsets"]["sound_right"]
            page.get_by_role("button", name="Volgende").click()
            page.wait_for_function("() => window.__framesnede.state().index === 2")
            later = page.evaluate("() => window.__framesnede.state()")
            assert later["offsets"]["sound_left"] == with_sound["offsets"]["sound_left"]
            assert later["offsets"]["sound_right"] == with_sound["offsets"]["sound_right"]
            page.locator("#viewSound").click()
            page.wait_for_function(
                "() => window.__framesnede.state().mode === 'sound' "
                "&& document.getElementById('world').style.clipPath.includes('inset')"
            )
            page.screenshot(path="/tmp/framesnede-sound.png")

            page.locator("#sensitivity").fill("80")
            page.wait_for_function("() => window.__framesnede.state().sensitivity === 80")
            page.get_by_role("button", name="Standaardwaarden").click()
            page.wait_for_function(
                "() => window.__framesnede.state().sensitivity === 50 "
                "&& window.__framesnede.state().band === 0.36"
            )
            page.locator("#scanErrors").click()
            page.locator("#scanErrors", has_text="Ja, scan").click()
            page.locator("#scanCancel").wait_for(state="visible")
            page.locator("#scanSummary").get_by_text("0 van").wait_for(timeout=20000)
            page.locator("#scanList").wait_for(state="visible")
            assert "Geen foute frames." in page.locator("#scanList").input_value()
            page.locator("#scanErrors").click()
            page.locator("#scanErrors", has_text="Ja, scan").click()
            page.locator("#scanCompare").get_by_text("zijn nu goed").wait_for(timeout=20000)
            page.locator("#outputPath").fill(str(output))
            page.locator("#folderCounts").get_by_text("nog geen map").wait_for()
            page.get_by_role("button", name="Verwerk de map").click()
            page.locator("#cancel").wait_for(state="visible")
            assert page.locator("#cancel").inner_text() == "Afbreken"
            page.locator("#status").get_by_text("frames uitgesneden").wait_for(timeout=20000)
            page.locator("#folderCounts").get_by_text("Doelmap: 6 frames").wait_for()
            page.locator("#cancel").wait_for(state="hidden")
            page.screenshot(path="/tmp/framesnede-done.png")
            browser.close()

        saved = [
            np.asarray(Image.open(output / f"frame_{index:04d}.png"))
            for index in range(1, len(DEMO_SHIFTS) + 1)
        ]
        # Stof op de scan zit stil; het kader zelf houdt dezelfde maat.
        assert {image.shape for image in saved} == {saved[0].shape}
        assert saved[0].shape[1] == (first["offsets"]["right"] - (first["offsets"]["left"] + 15))
        sounds = [
            np.asarray(Image.open(output / "geluid" / f"frame_{index:04d}.png"))
            for index in range(1, len(DEMO_SHIFTS) + 1)
        ]
        assert {image.shape for image in sounds} == {sounds[0].shape}
        assert sounds[0].shape[0] == saved[0].shape[0]
        assert sounds[0].shape[1] == (
            with_sound["offsets"]["sound_right"] - with_sound["offsets"]["sound_left"]
        )
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_progress_keeps_moving_while_the_folder_count_is_slow(tmp_path: Path):
    """Een trage telling van de doelmap mag de balk niet laten stilvallen."""

    from playwright.sync_api import sync_playwright

    from framesnede import batch
    from framesnede import server as server_module

    source = tmp_path / "scans"
    source.mkdir()
    for index in range(16):
        image, _ = make_scan(shift=(index % 4, index % 3), seed=index)
        Image.fromarray(image).save(source / f"frame_{index:04d}.png")
    output = tmp_path / "uitsnede"
    original = batch._process_one

    def paced(*args, **kwargs):
        time.sleep(0.25)
        return original(*args, **kwargs)

    batch._process_one = paced
    real_count = server_module._count_images
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            page.locator("#outputPath").fill(str(output))
            page.locator("#folderCounts").get_by_text("nog geen map").wait_for()
            real_count = server_module._count_images

            def slow_count(path):
                time.sleep(30)
                return real_count(path)

            server_module._count_images = slow_count
            page.get_by_role("button", name="Verwerk de map").click()
            page.wait_for_function(
                """() => {
                  const match = document.getElementById('progressText').textContent.match(/^(\\d+) \\/ 16/);
                  return match && Number(match[1]) >= 8;
                }""",
                timeout=12000,
            )
            page.locator("#status").get_by_text("16 frames uitgesneden").wait_for(timeout=15000)
            browser.close()
    finally:
        server_module._count_images = real_count
        batch._process_one = original
        server.shutdown()
        server.server_close()
        reset_state()


def test_a_project_reloads_and_pause_continues_the_rest(tmp_path: Path, monkeypatch):
    from playwright.sync_api import sync_playwright

    from framesnede import batch

    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    output = tmp_path / "uitsnede"
    original = batch._process_one

    def paced(*args, **kwargs):
        time.sleep(0.35)
        return original(*args, **kwargs)

    batch._process_one = paced
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("h2", has_text="Project").wait_for()
            page.locator("#loadDemo").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            assert page.locator("#projectName").input_value() == "voorbeeld"
            page.locator("#outputPath").fill(str(output))
            before = page.evaluate("() => window.__framesnede.state().offsets.left")
            page.locator("#saveProject").click()
            page.locator("#status").get_by_text("bewaard").wait_for()
            page.locator("#offLeft").fill("12")
            page.locator("#offLeft").press("Enter")
            page.locator("#projectList").select_option("voorbeeld")
            page.locator("#loadProject").click()
            page.locator("#status").get_by_text("geopend").wait_for()
            page.wait_for_function(
                "(value) => window.__framesnede.state().offsets && window.__framesnede.state().offsets.left === value",
                arg=before,
            )
            page.get_by_role("button", name="Verwerk de map").click()
            page.locator("#pause").click()
            page.locator("#status").get_by_text("Gepauzeerd").wait_for(timeout=20000)
            page.get_by_role("button", name="Ga verder met de resterende bestanden").click()
            page.locator("#status").get_by_text("uitgesneden").wait_for(timeout=30000)
            written = list(output.glob("*.png"))
            assert len(written) == len(DEMO_SHIFTS)
            browser.close()
    finally:
        batch._process_one = original
        server.shutdown()
        server.server_close()
        reset_state()


def test_the_perforation_window_can_be_typed_and_dragged(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1400, "height": 900})
            page.goto(base)
            page.locator("#loadDemo").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            before = page.evaluate("() => window.__framesnede.state()")
            page.locator("#perfRight").fill("20")
            page.locator("#perfRight").press("Enter")
            page.wait_for_function(
                "(width) => window.__framesnede.state().perforation.width === width + 20",
                arg=before["perforation"]["width"],
            )
            typed = page.evaluate("() => window.__framesnede.state()")
            assert typed["perfPad"]["right"] == 20
            assert typed["perforation"]["anchor_x"] == before["perforation"]["anchor_x"] + 20
            assert typed["offsets"]["left"] == before["offsets"]["left"]
            assert typed["offsets"]["top"] == before["offsets"]["top"]
            edge = page.evaluate(
                """() => {
                  const img = document.getElementById("frame");
                  const box = img.getBoundingClientRect();
                  const state = window.__framesnede.state();
                  const perf = state.perforation;
                  const scaleX = box.width / state.width;
                  const scaleY = box.height / state.height;
                  return {
                    x: box.left + (perf.x + perf.width) * scaleX,
                    y: box.top + (perf.y + perf.height / 2) * scaleY,
                  };
                }"""
            )
            page.mouse.move(edge["x"], edge["y"])
            page.mouse.down()
            page.mouse.move(edge["x"] + 36, edge["y"], steps=4)
            page.mouse.up()
            dragged = page.evaluate("() => window.__framesnede.state().perforation.width")
            assert dragged > typed["perforation"]["width"]
            page.locator("#resetPerf").click()
            page.wait_for_function(
                "(width) => window.__framesnede.state().perforation.width === width",
                arg=before["perforation"]["width"],
            )
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_project_panel_is_first_and_panels_collapse(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1400, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            titles = page.locator("aside h2").all_inner_texts()
            assert [title.split()[-1] for title in titles] == [
                "Project",
                "Bronmap",
                "Perforatie",
                "Uitsnedelijnen",
                "Inprint",
            ]
            assert page.locator("#projectName").is_visible()
            page.locator("aside > section[data-panel='project'] .panel-toggle").click()
            page.wait_for_function(
                "() => document.querySelector(\"[data-panel='project']\").classList.contains('collapsed')"
            )
            assert page.locator("#projectName").is_hidden()
            page.locator("aside > section[data-panel='project'] .panel-toggle").click()
            page.wait_for_function(
                "() => !document.querySelector(\"[data-panel='project']\").classList.contains('collapsed')"
            )
            assert page.locator("#projectName").is_visible()
            page.reload()
            page.wait_for_function("() => window.__framesnede")
            assert page.locator("#projectName").is_visible()
            page.locator("aside > section[data-panel='lines'] .panel-toggle").click()
            page.reload()
            page.wait_for_function("() => window.__framesnede")
            assert page.locator("#offLeft").is_hidden()
            assert page.locator("#projectName").is_visible()
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_skipped_frames_can_be_added_after_the_detection_changes(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    source = tmp_path / "scans"
    source.mkdir()
    good, _ = make_scan()
    pale, _ = make_scan(border=90)
    Image.fromarray(good, mode="RGB").save(source / "a.png")
    Image.fromarray(pale, mode="RGB").save(source / "b.png")
    output = tmp_path / "uitsnede"
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            page.locator("#outputPath").fill(str(output))
            page.get_by_role("button", name="Verwerk de map").click()
            page.locator("#retrySkipped").wait_for(state="visible", timeout=20000)
            assert page.locator("#retrySkipped").inner_text() == "Voeg het overgeslagen frame toe"
            assert "perforatievenster" in page.locator("#retryHint").inner_text()
            assert (output / "a.png").is_file()
            kept = (output / "a.png").read_bytes()
            assert not (output / "b.png").exists()
            page.locator("#sensitivity").evaluate(
                "(el) => { el.value = '100'; el.dispatchEvent(new Event('input', { bubbles: true })); }"
            )
            page.locator("#retrySkipped").click()
            page.locator("#status").get_by_text("1 overgeslagen frame toegevoegd.").wait_for(timeout=20000)
            assert page.locator("#retrySkipped").is_hidden()
            assert (output / "a.png").read_bytes() == kept
            assert (output / "b.png").is_file()
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_a_shifted_duplicate_can_be_moved_out_of_the_folder(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    source = tmp_path / "scans"
    source.mkdir()
    normal, _ = make_scan(shift=(0, 0))
    again, _ = make_scan(shift=(0, 90))
    other, _ = make_scan(shift=(0, 0))
    other = other.copy()
    other[300:700, 400:1000] = (20, 90, 210)
    Image.fromarray(normal, mode="RGB").save(source / "a.png")
    Image.fromarray(again, mode="RGB").save(source / "b.png")
    Image.fromarray(normal, mode="RGB").save(source / "c.png")
    Image.fromarray(other, mode="RGB").save(source / "d.png")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            page.locator("#shiftPixels").fill("400")
            page.get_by_role("button", name="Zoek dubbele opnames").click()
            page.locator("#dupSummary").get_by_text("Geen dubbele opnames gevonden.").wait_for(timeout=20000)
            page.locator("#shiftPixels").fill("90")
            page.get_by_role("button", name="Zoek dubbele opnames").click()
            page.locator("#dupSummary").get_by_text("1 afwijkende opname.").wait_for(timeout=20000)
            assert "b.png" in page.locator("#dupList").input_value()
            assert "lager" in page.locator("#dupList").input_value()
            page.get_by_role("button", name="Haal die opname uit de bronmap").click()
            page.locator("#status").get_by_text("1 opname verhuisd").wait_for()
            page.locator("#inputCount").get_by_text("3 frames in deze map").wait_for()
            assert not (source / "b.png").exists()
            assert (source / "dubbel" / "b.png").is_file()
            assert (source / "a.png").is_file()
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_the_perforation_window_can_move_onto_a_cut_off_hole(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    source = tmp_path / "scans"
    source.mkdir()
    image, _ = make_scan()
    Image.fromarray(image[:, 140:], mode="RGB").save(source / "a.png")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.get_by_text("Geen perforatie gemeten.").wait_for()
            before = page.evaluate("() => window.__framesnede.state().perforation.y")
            page.evaluate(
                """() => {
                  document.getElementById('perfTop').value = '-400';
                  const bottom = document.getElementById('perfBottom');
                  bottom.value = '400';
                  bottom.dispatchEvent(new Event('change', { bubbles: true }));
                }"""
            )
            page.wait_for_function("() => window.__framesnede.state().perfPad.top === -400")
            after = page.evaluate("() => window.__framesnede.state().perforation.y")
            assert after == before + 400
            page.locator("#perfRight").fill("800")
            page.locator("#perfRight").press("Enter")
            page.wait_for_function("() => window.__framesnede.state().perfPad.right === 800")
            width = page.evaluate("() => window.__framesnede.state().perforation.width")
            assert width > 800
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_close_project_and_a_locked_crop_stays_on_the_perforation(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    from framesnede import __version__

    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            assert page.locator("#appVersion").inner_text() == __version__
            title = page.locator("h1").bounding_box()
            version = page.locator("#appVersion").bounding_box()
            assert version["x"] > title["x"]
            assert version["x"] < title["x"] + title["width"]
            page.locator("#closeProject").scroll_into_view_if_needed()
            opened = page.locator("#loadProject").bounding_box()
            closed = page.locator("#closeProject").bounding_box()
            assert abs(opened["y"] - closed["y"]) < 4
            assert closed["x"] > opened["x"]
            assert page.locator("#closeProject").inner_text() == "Close project"
            color = page.locator("#closeProject").evaluate(
                "node => getComputedStyle(node).backgroundColor"
            )
            assert color == "rgb(142, 182, 255)"
            page.locator("#loadDemo").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            before = page.evaluate("() => window.__framesnede.state()")
            page.locator('.offset[data-line="left"] label').click()
            page.locator("#cropLock").check()
            page.locator("#stage").press("ArrowRight")
            page.locator("#stage").press("ArrowDown")
            moved = page.evaluate("() => window.__framesnede.state()")
            assert moved["cropLocked"] is True
            assert moved["offsets"]["right"] - moved["offsets"]["left"] == before["offsets"]["right"] - before["offsets"]["left"]
            assert moved["offsets"]["bottom"] - moved["offsets"]["top"] == before["offsets"]["bottom"] - before["offsets"]["top"]
            assert moved["offsets"]["left"] == before["offsets"]["left"] + 1
            assert moved["offsets"]["top"] == before["offsets"]["top"] + 1
            page.locator("#next").click()
            page.wait_for_function(
                "(anchor) => { const state = window.__framesnede.state(); return state.perforation && state.perforation.anchor_x !== anchor; }",
                arg=before["perforation"]["anchor_x"],
            )
            later = page.evaluate("() => window.__framesnede.state()")
            assert later["offsets"]["left"] == moved["offsets"]["left"]
            assert later["offsets"]["top"] == moved["offsets"]["top"]
            assert later["perforation"]["anchor_x"] - before["perforation"]["anchor_x"] == DEMO_SHIFTS[1][0]
            assert later["perforation"]["anchor_y"] - before["perforation"]["anchor_y"] == DEMO_SHIFTS[1][1]
            page.locator("#closeProject").click()
            page.locator("#status").get_by_text("Project gesloten.").wait_for()
            assert page.locator("#empty").is_visible()
            assert page.locator("#inputPath").input_value() == ""
            assert page.evaluate("() => window.__framesnede.state().inputDir") == ""
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_save_project_confirms_on_the_button(tmp_path: Path, monkeypatch):
    from playwright.sync_api import sync_playwright

    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#loadDemo").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            page.locator("#outputPath").fill(str(tmp_path / "uit"))
            page.locator("#saveProject").click()
            page.locator("#projectResult").get_by_text("bewaard").wait_for()
            assert page.locator("#saveProject").inner_text() == "Bewaard"
            assert page.locator("#projectResult").is_visible()
            assert "error" not in (page.locator("#projectResult").get_attribute("class") or "")
            assert "ok" in (page.locator("#status").get_attribute("class") or "")
            button = page.locator("#saveProject").bounding_box()
            note = page.locator("#projectResult").bounding_box()
            assert note["y"] >= button["y"] + button["height"] - 1
            page.locator("#resetDetection").click()
            page.locator("#perfResult").get_by_text("Standaardwaarden gezet").wait_for()
            assert page.locator("#resetDetection").inner_text() == "Terug"
            page.locator("#outputPath").fill("")
            page.locator("#saveProject").click()
            page.locator("#projectResult.error").get_by_text("Kies een doelmap.").wait_for()
            assert page.locator("#saveProject").inner_text() == "Bewaar project"
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_go_to_a_frame_and_step_through_skipped_frames(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    source = tmp_path / "scans"
    source.mkdir()
    good, _ = make_scan()
    pale, _ = make_scan(border=90)
    Image.fromarray(good, mode="RGB").save(source / "a.png")
    Image.fromarray(pale, mode="RGB").save(source / "b.png")
    Image.fromarray(good, mode="RGB").save(source / "c.png")
    output = tmp_path / "uitsnede"
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            page.locator("#gotoFrame").fill("3")
            page.locator("#gotoButton").click()
            page.wait_for_function("() => window.__framesnede.state().index === 2")
            assert "c.png" in page.locator("#frameMeta").inner_text()
            assert page.locator("#frameLabel").inner_text() == "3 / 3"
            page.locator("#gotoFrame").fill("9")
            page.locator("#gotoButton").click()
            page.locator("#transportHint").get_by_text("Kies een frame tussen 1 en 3.").wait_for()
            assert page.evaluate("() => window.__framesnede.state().index") == 2
            page.locator("#outputPath").fill(str(output))
            page.get_by_role("button", name="Verwerk de map").click()
            page.locator("#retrySkipped").wait_for(state="visible", timeout=20000)
            page.locator("#frameLabel").get_by_text("2 / 2").wait_for()
            assert not (source / "b.png").exists()
            assert (source / "overgeslagen" / "b.png").is_file()
            assert (source / "a.png").is_file()
            assert (source / "c.png").is_file()
            page.locator("#gotoFrame").fill("2")
            page.locator("#gotoButton").click()
            page.wait_for_function("() => window.__framesnede.state().index === 1")
            assert "c.png" in page.locator("#frameMeta").inner_text()
            assert page.locator("#frameLabel").inner_text() == "2 / 2"
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_a_scan_steps_through_the_faulty_frames(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    source = tmp_path / "scans"
    source.mkdir()
    good, _ = make_scan()
    pale, _ = make_scan(border=90)
    Image.fromarray(good, mode="RGB").save(source / "a.png")
    Image.fromarray(pale, mode="RGB").save(source / "b.png")
    Image.fromarray(pale, mode="RGB").save(source / "c.png")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.get_by_text("Perforatie gevonden").wait_for()
            page.wait_for_function("() => !document.getElementById('scanErrors').disabled")
            color = page.locator("#scanErrors").evaluate(
                "node => getComputedStyle(node).backgroundColor"
            )
            assert color == "rgb(225, 91, 76)"
            page.set_viewport_size({"width": 390, "height": 800})
            page.locator("#scanErrors").scroll_into_view_if_needed()
            narrow = page.locator("#scanErrors").bounding_box()
            assert narrow is not None and narrow["width"] > 40
            page.set_viewport_size({"width": 1280, "height": 900})
            page.locator("#scanErrors").click()
            assert page.locator("#scanErrors").inner_text() == "Ja, scan"
            assert page.locator("#scanCancel").is_hidden()
            page.locator("#status").get_by_text("Klik nogmaals").wait_for()
            page.locator("#scanErrors").click()
            page.locator("#scanCancel").wait_for(state="visible")
            page.locator("#scanSummary").get_by_text("2 van").wait_for(timeout=30000)
            page.wait_for_function(
                "() => window.__framesnede.state().skippedOnly "
                "&& window.__framesnede.state().index === 1"
            )
            assert page.locator("#skippedOnly").is_checked()
            assert "b.png" in page.locator("#frameMeta").inner_text()
            assert page.locator("#frameLabel").inner_text().startswith("Overgeslagen 1 / 2")
            assert page.locator("#prev").is_disabled()
            page.locator("#next").click()
            page.wait_for_function("() => window.__framesnede.state().index === 2")
            assert "c.png" in page.locator("#frameMeta").inner_text()
            assert page.locator("#next").is_disabled()
            page.locator("#prev").click()
            page.wait_for_function("() => window.__framesnede.state().index === 1")
            page.locator("#gotoFrame").fill("1")
            page.locator("#gotoButton").click()
            page.locator("#transportHint").get_by_text("hoort niet bij de foute frames").wait_for()
            assert page.evaluate("() => window.__framesnede.state().index") == 1
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_the_visible_frame_can_be_removed_replaced_and_bridged(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    source = tmp_path / "scans"
    source.mkdir()
    for name, color in (("a.png", 20), ("b.png", 80), ("c.png", 160)):
        image = np.full((32, 48, 3), color, dtype=np.uint8)
        Image.fromarray(image, mode="RGB").save(source / name)
    corrected = tmp_path / "rechtgezet"
    corrected.mkdir()
    Image.fromarray(np.full((32, 48, 3), 220, dtype=np.uint8), mode="RGB").save(corrected / "extra.png")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.locator("#inputCount").get_by_text("3 frames in deze map").wait_for()
            assert page.locator("#removeFrame").inner_text() == "Verwijder frame"
            assert page.locator("#insertBefore").inner_text() == "Frame -"
            assert page.locator("#insertAfter").inner_text() == "Frame +"
            assert page.locator("#tweenSpan").get_attribute("max") == "4"
            assert page.locator("#tweenCount").get_attribute("max") == "4"
            page.locator("#removeFrame").click()
            page.locator("#removeFrame", has_text="Ja, haal weg").wait_for()
            page.locator("#transportHint").get_by_text("map verwijderd").wait_for()
            page.locator("#removeFrame").click()
            page.locator("#status").get_by_text("a.png staat nu in de map verwijderd.").wait_for()
            assert (source / "verwijderd" / "a.png").is_file()
            assert not (source / "a.png").exists()
            page.locator("#inputCount").get_by_text("2 frames in deze map").wait_for()
            page.locator("#insertAfter").click()
            page.locator("#modal").wait_for(state="visible")
            assert page.locator("#modalTitle").inner_text() == "Frame +"
            page.get_by_role("button", name="↑ Omhoog").click()
            page.locator("#dirList").get_by_role("button", name="rechtgezet", exact=True).click()
            page.locator("#dirList button.file-pick", has_text="extra.png").click()
            page.locator("#status").get_by_text("staat na").wait_for()
            assert (corrected / "extra.png").is_file()
            page.locator("#inputCount").get_by_text("3 frames in deze map").wait_for()
            added = page.evaluate("() => window.__framesnede.state()")
            assert added["index"] == 1
            page.locator("#makeTween").click()
            page.locator("#status").get_by_text("schatting van de beweging").wait_for()
            page.locator("#inputCount").get_by_text("4 frames in deze map").wait_for()
            assert page.evaluate("() => window.__framesnede.state().index") == 2
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_saved_faults_open_on_those_frames_and_imprints_stay(tmp_path: Path, monkeypatch):
    import json
    import urllib.request

    from playwright.sync_api import sync_playwright

    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    source = tmp_path / "scans"
    source.mkdir()
    image, _ = make_scan()
    Image.fromarray(image, mode="RGB").save(source / "a.png")
    Image.fromarray(image, mode="RGB").save(source / "b.png")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"

    def post(path: str, payload: dict) -> dict:
        request = urllib.request.Request(
            base + path,
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json"},
        )
        with urllib.request.urlopen(request) as response:
            return json.loads(response.read().decode("utf-8"))

    try:
        post("/api/open", {"path": str(source)})
        with urllib.request.urlopen(base + "/api/frame?index=0&side=left&band=0.36") as response:
            first = json.loads(response.read().decode("utf-8"))
        perf = first["perforation"]
        box = first["suggestion"]
        post(
            "/api/project",
            {
                "name": "rol",
                "input_dir": str(source),
                "output_dir": str(tmp_path / "uit"),
                "side": "left",
                "band": 0.36,
                "sensitivity": 50,
                "offsets": {
                    "left": box["left"] - perf["anchor_x"],
                    "right": box["right"] - perf["anchor_x"],
                    "top": box["top"] - perf["anchor_y"],
                    "bottom": box["bottom"] - perf["anchor_y"],
                },
                "reference_size": {"width": first["width"], "height": first["height"]},
                "faults": ["b.png", "weg.png"],
                "imprints": [
                    {
                        "text": "TITEL",
                        "place": "top-left",
                        "shift": 0,
                        "start": 1,
                        "end": 2,
                        "transparency": 0,
                        "color": "#00ff00",
                        "size": 48,
                    }
                ],
            },
        )
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.wait_for_function(
                "() => [...document.getElementById('projectList').options].some((option) => option.value === 'rol')"
            )
            page.locator("#projectList").select_option("rol")
            page.locator("#loadProject").click()
            page.wait_for_function(
                "() => window.__framesnede.state().skippedOnly && window.__framesnede.state().index === 1"
            )
            assert page.locator("#skippedOnly").is_checked()
            assert "b.png" in page.locator("#frameMeta").inner_text()
            assert page.locator("#frameLabel").inner_text().startswith("Overgeslagen 1 / 1")
            assert page.locator("#next").is_disabled()
            title = page.locator("#overlay text", has_text="TITEL")
            title.wait_for()
            assert title.get_attribute("fill") == "#00ff00"
            assert page.locator(".imprint-place").first.locator("option").count() == 9
            assert page.locator(".imprint-text").first.input_value() == "TITEL"
            page.set_viewport_size({"width": 390, "height": 800})
            page.locator("#addImprint").scroll_into_view_if_needed()
            narrow = page.locator("#addImprint").bounding_box()
            assert narrow is not None and narrow["width"] > 40
            page.set_viewport_size({"width": 1280, "height": 900})
            before = float(title.get_attribute("y"))
            page.get_by_role("button", name="Inprint 1 een pixel omlaag").click()
            page.wait_for_function(
                "(before) => Number(document.querySelector('#overlay text').getAttribute('y')) > before",
                arg=before,
            )
            page.locator("#addImprint").click()
            page.locator(".imprint-text").nth(1).fill("TWEE")
            page.locator("#overlay text", has_text="TWEE").wait_for()
            page.locator(".imprint-start").first.fill("1")
            page.locator(".imprint-end").first.fill("1")
            page.locator("#overlay text", has_text="TITEL").wait_for(state="detached")
            assert page.locator("#overlay text", has_text="TWEE").count() == 1
            page.locator(".imprint-transparency").nth(1).fill("100")
            page.locator("#overlay text", has_text="TWEE").wait_for(state="detached")
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_rescan_checks_only_the_saved_fault(tmp_path: Path, monkeypatch):
    import json
    import urllib.request

    from playwright.sync_api import sync_playwright

    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    source = tmp_path / "scans"
    source.mkdir()
    good, _ = make_scan()
    pale, _ = make_scan(border=90)
    Image.fromarray(good, mode="RGB").save(source / "a.png")
    Image.fromarray(pale, mode="RGB").save(source / "b.png")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"

    def post(path: str, payload: dict) -> dict:
        request = urllib.request.Request(
            base + path,
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json"},
        )
        with urllib.request.urlopen(request) as response:
            return json.loads(response.read().decode("utf-8"))

    try:
        post("/api/open", {"path": str(source)})
        with urllib.request.urlopen(base + "/api/frame?index=0&side=left&band=0.36") as response:
            first = json.loads(response.read().decode("utf-8"))
        perf = first["perforation"]
        box = first["suggestion"]
        post(
            "/api/project",
            {
                "name": "rol",
                "input_dir": str(source),
                "output_dir": str(tmp_path / "uit"),
                "side": "left",
                "band": 0.36,
                "sensitivity": 50,
                "offsets": {
                    "left": box["left"] - perf["anchor_x"],
                    "right": box["right"] - perf["anchor_x"],
                    "top": box["top"] - perf["anchor_y"],
                    "bottom": box["bottom"] - perf["anchor_y"],
                },
                "reference_size": {"width": first["width"], "height": first["height"]},
                "faults": ["b.png"],
            },
        )
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.wait_for_function(
                "() => [...document.getElementById('projectList').options].some((option) => option.value === 'rol')"
            )
            page.locator("#projectList").select_option("rol")
            page.locator("#loadProject").click()
            page.locator("#rescanFaults").wait_for(state="visible")
            page.wait_for_function("() => !document.getElementById('rescanFaults').disabled")
            page.set_viewport_size({"width": 390, "height": 800})
            page.locator("#rescanFaults").scroll_into_view_if_needed()
            narrow = page.locator("#rescanFaults").bounding_box()
            assert narrow is not None and narrow["width"] > 200
            page.set_viewport_size({"width": 1280, "height": 900})
            assert page.locator("#rescanFaults").inner_text() == "Her-scan het foute frame"
            page.locator("#rescanFaults").click()
            assert page.locator("#rescanFaults").inner_text() == "Ja, her-scan"
            assert page.locator("#scanCancel").is_hidden()
            page.locator("#rescanFaults").click()
            page.locator("#scanSummary").get_by_text("1 van 1 nog fout").wait_for(timeout=30000)
            assert page.locator("#rescanFaults").inner_text() == "Her-scan het foute frame"
            page.locator("#sensitivity").fill("100")
            page.wait_for_function("() => window.__framesnede.state().sensitivity === 100")
            page.locator("#rescanFaults").click()
            page.locator("#rescanFaults", has_text="Ja, her-scan").click()
            page.locator("#scanSummary").get_by_text("nu goed").wait_for(timeout=30000)
            page.locator("#rescanFaults").wait_for(state="hidden")
            assert page.locator("#skippedOnly").is_checked() is False
            page.locator("#restoreFaults").wait_for(state="visible")
            assert page.locator("#restoreFaults").inner_text() == "Zet het vorige foute frame terug"
            page.locator("#rescanFolder").wait_for(state="visible")
            page.set_viewport_size({"width": 390, "height": 800})
            page.locator("#restoreFaults").scroll_into_view_if_needed()
            restore_box = page.locator("#restoreFaults").bounding_box()
            folder_box = page.locator("#rescanFolder").bounding_box()
            assert restore_box is not None and restore_box["width"] > 200
            assert folder_box is not None and folder_box["width"] > 200
            page.set_viewport_size({"width": 1280, "height": 900})
            page.locator("#restoreFaults").click()
            page.locator("#frameLabel").get_by_text("Overgeslagen").wait_for()
            assert page.locator("#skippedOnly").is_checked()
            assert page.locator("#rescanFaults").inner_text() == "Her-scan het foute frame"
            page.locator("#restoreFaults").wait_for(state="hidden")
            page.locator("#sensitivity").fill("50")
            page.wait_for_function("() => window.__framesnede.state().sensitivity === 50")
            page.locator("#rescanFolder").click()
            assert page.locator("#rescanFolder").inner_text() == "Ja, hele map"
            assert page.locator("#scanCancel").is_hidden()
            page.locator("#rescanFolder", has_text="Ja, hele map").click()
            page.locator("#scanSummary").get_by_text("1 van 2").wait_for(timeout=30000)
            assert "b.png" in page.locator("#scanList").input_value()
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_a_failed_remeasure_keeps_the_perforation_and_the_lines(tmp_path: Path):
    from playwright.sync_api import sync_playwright

    source = tmp_path / "scans"
    source.mkdir()
    image, _ = make_scan()
    Image.fromarray(image, mode="RGB").save(source / "a.png")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=["--no-sandbox", "--disable-dev-shm-usage"],
            )
            page = browser.new_page(viewport={"width": 1280, "height": 900})
            page.goto(base)
            page.wait_for_function("() => window.__framesnede")
            page.locator("#inputPath").fill(str(source))
            page.locator("#openInput").click()
            page.wait_for_function(
                "() => window.__framesnede.state().perforation && window.__framesnede.state().offsets"
            )
            before = page.evaluate(
                """() => {
                  const state = window.__framesnede.state();
                  return {
                    x: state.perforation.x,
                    y: state.perforation.y,
                    left: state.offsets.left,
                    top: state.offsets.top,
                  };
                }"""
            )
            blank = Image.new("RGB", image.shape[1::-1], (40, 40, 40))
            blank.save(source / "a.png")
            page.locator("#band").fill("20")
            page.locator("#status").get_by_text("niet opnieuw gemeten").wait_for()
            after = page.evaluate(
                """() => {
                  const state = window.__framesnede.state();
                  return {
                    x: state.perforation.x,
                    y: state.perforation.y,
                    left: state.offsets.left,
                    top: state.offsets.top,
                  };
                }"""
            )
            assert after == before
            browser.close()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()
