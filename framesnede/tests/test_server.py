"""De lokale bediening houdt de afstand tot de perforatie gelijk over een map."""

from __future__ import annotations

import json
import threading
import time
import urllib.parse
import urllib.request
from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.server import _browse, reset_state, serve
from framesnede.synthetic import DEMO_SHIFTS, make_scan


def _request(base: str, path: str, payload: dict | None = None) -> dict:
    data = None if payload is None else json.dumps(payload).encode("utf-8")
    request = urllib.request.Request(
        base + path,
        data=data,
        headers={"Content-Type": "application/json"} if data else {},
    )
    with urllib.request.urlopen(request) as response:
        body = response.read()
    if path.startswith("/api/preview/"):
        return {"bytes": len(body)}
    return json.loads(body.decode("utf-8"))


def test_folder_is_cut_from_the_locked_perforation(tmp_path: Path):
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        source = tmp_path / "scans"
        source.mkdir()
        for index, shift in enumerate(DEMO_SHIFTS, start=1):
            image, _ = make_scan(shift=shift)
            Image.fromarray(image, mode="RGB").save(source / f"frame_{index:04d}.png")

        opened = _request(base, "/api/open", {"path": str(source)})
        assert opened["count"] == len(DEMO_SHIFTS)

        first = _request(base, "/api/frame?index=0&side=auto&band=0.36")
        second = _request(base, "/api/frame?index=1&side=left&band=0.36")
        assert first["perforation"]["side"] == "left"
        assert "preview_bytes" not in first
        assert second["perforation"]["anchor_x"] - first["perforation"]["anchor_x"] == DEMO_SHIFTS[1][0]
        assert second["perforation"]["anchor_y"] - first["perforation"]["anchor_y"] == DEMO_SHIFTS[1][1]

        preview = _request(base, first["preview_url"])
        assert preview["bytes"] > 1000

        perf = first["perforation"]
        box = first["suggestion"]
        offsets = {
            "left": box["left"] - perf["anchor_x"],
            "right": box["right"] - perf["anchor_x"],
            "top": box["top"] - perf["anchor_y"],
            "bottom": box["bottom"] - perf["anchor_y"],
        }
        target = tmp_path / "uitsnede"
        _request(
            base,
            "/api/process",
            {
                "output_dir": str(target),
                "side": "left",
                "band": 0.36,
                "offsets": offsets,
                "reference_size": {"width": first["width"], "height": first["height"]},
            },
        )
        deadline = time.time() + 30
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job["done"] is True
        assert job["failed"] == 0
        assert job["succeeded"] == len(DEMO_SHIFTS)

        saved = [np.asarray(Image.open(target / f"frame_{i:04d}.png")) for i in range(1, len(DEMO_SHIFTS) + 1)]
        assert all(np.array_equal(image, saved[0]) for image in saved[1:])
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_browse_skips_a_folder_windows_will_not_open(tmp_path: Path, monkeypatch):
    (tmp_path / "scans").mkdir()
    (tmp_path / "locked").mkdir()
    (tmp_path / "frame.JPG").write_bytes(b"")
    real_is_dir = Path.is_dir
    real_is_file = Path.is_file

    def is_dir(self):
        if self.name == "locked":
            raise PermissionError("denied")
        return real_is_dir(self)

    def is_file(self):
        if self.name == "locked":
            raise PermissionError("denied")
        return real_is_file(self)

    monkeypatch.setattr(Path, "is_dir", is_dir)
    monkeypatch.setattr(Path, "is_file", is_file)
    listed = _browse(str(tmp_path))
    assert "scans" in listed["directories"]
    assert "locked" not in listed["directories"]
    assert listed["images"] == 1
    assert listed["drives"] == []


def test_pick_folder_stays_in_the_browser_outside_windows(tmp_path: Path):
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        picked = _request(base, "/api/pick-folder", {"purpose": "input", "initial": str(tmp_path)})
        assert picked == {"available": False}
        listed = _request(base, "/api/browse?path=" + urllib.parse.quote(str(tmp_path)))
        assert listed["drives"] == []
        assert listed["images"] == 0
        assert Path(listed["path"]) == tmp_path.resolve()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_count_reports_images_in_a_folder(tmp_path: Path):
    folder = tmp_path / "scans"
    folder.mkdir()
    Image.fromarray(make_scan()[0], mode="RGB").save(folder / "a.png")
    Image.fromarray(make_scan()[0], mode="RGB").save(folder / "b.JPG")
    (folder / "notes.txt").write_text("geen beeld")
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        counted = _request(base, "/api/count?path=" + urllib.parse.quote(str(folder)))
        assert counted == {"exists": True, "images": 2}
        missing = _request(base, "/api/count?path=" + urllib.parse.quote(str(tmp_path / "nee")))
        assert missing == {"exists": False, "images": 0}
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_cancel_stops_after_the_frame_in_progress(tmp_path: Path, monkeypatch):
    import framesnede.batch as batch

    source = tmp_path / "scans"
    source.mkdir()
    for index, shift in enumerate(DEMO_SHIFTS, start=1):
        image, _ = make_scan(shift=shift)
        Image.fromarray(image, mode="RGB").save(source / f"frame_{index:04d}.png")
    output = tmp_path / "uit"
    entered = threading.Event()
    release = threading.Event()
    real = batch._process_one

    def blocked(*args, **kwargs):
        entered.set()
        assert release.wait(5)
        return real(*args, **kwargs)

    monkeypatch.setattr(batch, "_process_one", blocked)
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        _request(base, "/api/open", {"path": str(source)})
        first = _request(base, "/api/frame?index=0&side=left&band=0.36")
        perf = first["perforation"]
        box = first["suggestion"]
        _request(
            base,
            "/api/process",
            {
                "output_dir": str(output),
                "side": "left",
                "band": 0.36,
                "offsets": {
                    "left": box["left"] - perf["anchor_x"],
                    "right": box["right"] - perf["anchor_x"],
                    "top": box["top"] - perf["anchor_y"],
                    "bottom": box["bottom"] - perf["anchor_y"],
                },
                "reference_size": {"width": first["width"], "height": first["height"]},
            },
        )
        assert entered.wait(10)
        assert _request(base, "/api/cancel", {})["ok"] is True
        assert _request(base, "/api/job")["stopping"] is True
        release.set()
        deadline = time.time() + 20
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job["cancelled"] is True
        assert job["succeeded"] < len(DEMO_SHIFTS)
    finally:
        release.set()
        server.shutdown()
        server.server_close()
        reset_state()


def test_pause_saves_the_project_and_resume_finishes_the_rest(tmp_path: Path, monkeypatch):
    import framesnede.batch as batch

    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    source = tmp_path / "scans"
    source.mkdir()
    for index, shift in enumerate(DEMO_SHIFTS, start=1):
        image, _ = make_scan(shift=shift)
        Image.fromarray(image, mode="RGB").save(source / f"frame_{index:04d}.png")
    output = tmp_path / "uit"
    entered = threading.Event()
    release = threading.Event()
    real = batch._process_one

    def blocked(*args, **kwargs):
        entered.set()
        assert release.wait(5)
        return real(*args, **kwargs)

    monkeypatch.setattr(batch, "_process_one", blocked)
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        _request(base, "/api/open", {"path": str(source)})
        first = _request(base, "/api/frame?index=0&side=left&band=0.36")
        perf = first["perforation"]
        box = first["suggestion"]
        offsets = {
            "left": box["left"] - perf["anchor_x"],
            "right": box["right"] - perf["anchor_x"],
            "top": box["top"] - perf["anchor_y"],
            "bottom": box["bottom"] - perf["anchor_y"],
        }
        body = {
            "name": "",
            "input_dir": str(source),
            "output_dir": str(output),
            "side": "left",
            "band": 0.36,
            "sensitivity": 50,
            "offsets": offsets,
            "reference_size": {"width": first["width"], "height": first["height"]},
        }
        saved = _request(base, "/api/project", body)
        assert saved["name"] == "scans"
        assert saved["remaining"] == len(DEMO_SHIFTS)
        assert _request(base, "/api/projects")["projects"][0]["name"] == "scans"
        _request(
            base,
            "/api/process",
            {
                "output_dir": str(output),
                "side": "left",
                "band": 0.36,
                "offsets": offsets,
                "reference_size": body["reference_size"],
            },
        )
        assert entered.wait(10)
        assert _request(base, "/api/pause", body)["pausing"] is True
        release.set()
        deadline = time.time() + 20
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job["paused"] is True
        assert job["project_name"] == "scans"
        assert job["succeeded"] < len(DEMO_SHIFTS)
        assert job["remaining"] == len(DEMO_SHIFTS) - job["succeeded"]
        kept = (output / "frame_0001.png").read_bytes()
        monkeypatch.setattr(batch, "_process_one", real)
        _request(
            base,
            "/api/process",
            {
                "output_dir": str(output),
                "side": "left",
                "band": 0.36,
                "offsets": offsets,
                "reference_size": body["reference_size"],
                "resume": True,
                "project": "scans",
            },
        )
        deadline = time.time() + 30
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job["paused"] is False
        assert job["failed"] == 0
        assert job["succeeded"] == len(DEMO_SHIFTS) - 1
        assert job["remaining"] == 0
        assert (output / "frame_0001.png").read_bytes() == kept
        assert len(list(output.glob("frame_*.png"))) == len(DEMO_SHIFTS)
    finally:
        release.set()
        server.shutdown()
        server.server_close()
        reset_state()


def test_retry_skipped_uses_the_new_sensitivity(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    source = tmp_path / "scans"
    source.mkdir()
    good, _ = make_scan()
    pale, _ = make_scan(border=90)
    Image.fromarray(good, mode="RGB").save(source / "a.png")
    Image.fromarray(pale, mode="RGB").save(source / "b.png")
    output = tmp_path / "uit"
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"

    def wait_job() -> dict:
        deadline = time.time() + 30
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        return job

    try:
        _request(base, "/api/open", {"path": str(source)})
        first = _request(base, "/api/frame?index=0&side=left&band=0.36&sensitivity=50")
        perf = first["perforation"]
        box = first["suggestion"]
        offsets = {
            "left": box["left"] - perf["anchor_x"],
            "right": box["right"] - perf["anchor_x"],
            "top": box["top"] - perf["anchor_y"],
            "bottom": box["bottom"] - perf["anchor_y"],
        }
        body = {
            "name": "scans",
            "input_dir": str(source),
            "output_dir": str(output),
            "side": "left",
            "band": 0.36,
            "sensitivity": 50,
            "offsets": offsets,
            "reference_size": {"width": first["width"], "height": first["height"]},
        }
        _request(base, "/api/project", body)
        _request(base, "/api/process", {**body, "project": "scans"})
        job = wait_job()
        assert job["failed"] == 1
        assert job["skipped"] == ["b.png"]
        assert (output / "a.png").is_file()
        assert not (output / "b.png").exists()
        assert not (source / "b.png").exists()
        assert (source / "overgeslagen" / "b.png").is_file()
        kept = (output / "a.png").read_bytes()
        _request(
            base,
            "/api/process",
            {**body, "project": "scans", "sensitivity": 100, "retry_skipped": True, "skipped": ["b.png"]},
        )
        job = wait_job()
        assert job["error"] is None
        assert job["retry"] is True
        assert job["succeeded"] == 1
        assert job["skipped"] == []
        assert (output / "a.png").read_bytes() == kept
        assert (output / "b.png").is_file()
        assert (source / "b.png").is_file()
        assert not (source / "overgeslagen" / "b.png").exists()
        stored = _request(base, "/api/project?name=scans")
        assert stored["skipped"] == []
        assert stored["sensitivity"] == 100
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_collect_skipped_moves_an_earlier_report(tmp_path: Path):
    source = tmp_path / "scans"
    source.mkdir()
    (source / "a.png").write_bytes(b"a")
    (source / "b.png").write_bytes(b"b")
    output = tmp_path / "uit"
    output.mkdir()
    (output / "a.png").write_bytes(b"crop")
    (output / "framesnede-rapport.json").write_text(
        json.dumps({"skipped": ["b.png"], "frames": [{"name": "a.png", "ok": True}, {"name": "b.png", "ok": False}]}),
        encoding="utf-8",
    )
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        opened = _request(base, "/api/open", {"path": str(source)})
        assert opened["frames"] == ["a.png", "b.png"]
        collected = _request(base, "/api/collect-skipped", {"output_dir": str(output)})
        assert collected["moved"] == ["b.png"]
        assert collected["frames"] == ["a.png"]
        assert collected["folder"] == "overgeslagen"
        assert not (source / "b.png").exists()
        assert (source / "overgeslagen" / "b.png").is_file()
        again = _request(base, "/api/open", {"path": str(source)})
        assert again["frames"] == ["a.png"]
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_running_status_does_not_carry_the_whole_failure_list():
    from framesnede import server

    server.reset_state()
    server.STATE.job["running"] = True
    server.STATE.job["current"] = 727
    server.STATE.job["total"] = 2091
    server.STATE.job["succeeded"] = 700
    server.STATE.job["failures"] = [
        {"name": f"frame_{index:04d}.png", "message": "overgeslagen"} for index in range(80)
    ]
    running = server._job_payload()
    assert running["current"] == 727
    assert running["total"] == 2091
    assert len(running["failures"]) == 20
    server.STATE.job["running"] = False
    finished = server._job_payload()
    assert len(finished["failures"]) == 80


def test_a_short_span_replaces_the_frames_between(tmp_path: Path):
    import urllib.error

    from framesnede.images import natural_key

    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    source = tmp_path / "scans"
    source.mkdir()
    try:
        for name, color in (("a.png", 10), ("b.png", 40), ("c.png", 90), ("d.png", 200)):
            Image.fromarray(np.full((24, 32, 3), color, dtype=np.uint8), mode="RGB").save(source / name)
        opened = _request(base, "/api/open", {"path": str(source)})
        assert opened["count"] == 4
        try:
            _request(base, "/api/frame/tween", {"index": 0, "span": 5, "count": 1})
        except urllib.error.HTTPError as error:
            assert error.code == 400
            assert "1 tot 4" in json.loads(error.read().decode("utf-8"))["error"]
        else:
            raise AssertionError("een bereik boven 4 moet geweigerd worden")
        result = _request(base, "/api/frame/tween", {"index": 0, "span": 3, "count": 2})
        assert (source / "verwijderd" / "b.png").is_file()
        assert (source / "verwijderd" / "c.png").is_file()
        assert not (source / "b.png").exists()
        assert not (source / "c.png").exists()
        assert result["frames"][0] == "a.png"
        assert result["frames"][-1] == "d.png"
        assert result["frames"][1:3] == result["names"]
        assert len(result["names"]) == 2
        assert "verwijderd" in result["message"]
        assert [natural_key(name) for name in result["frames"]] == sorted(
            natural_key(name) for name in result["frames"]
        )
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_close_drops_the_open_folder_and_the_version_is_shown(tmp_path: Path):
    import urllib.error

    from framesnede import __version__

    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with urllib.request.urlopen(base + "/") as response:
            html = response.read().decode("utf-8")
        assert f"Frame crop <span id=\"appVersion\" class=\"version\">{__version__}</span>" in html
        source = tmp_path / "scans"
        source.mkdir()
        image, _ = make_scan()
        Image.fromarray(image, mode="RGB").save(source / "a.png")
        opened = _request(base, "/api/open", {"path": str(source)})
        assert opened["count"] == 1
        closed = _request(base, "/api/close", {})
        assert closed["ok"] is True
        try:
            _request(base, "/api/frame?index=0&side=auto&band=0.36")
        except urllib.error.HTTPError as error:
            assert error.code == 400
        else:
            raise AssertionError("een gesloten project mag geen frame meer geven")
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_faults_stay_in_the_project_until_the_file_is_gone(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    source = tmp_path / "scans"
    source.mkdir()
    for name in ("a.png", "b.png"):
        Image.fromarray(np.full((24, 32, 3), 20, dtype=np.uint8), mode="RGB").save(source / name)
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    body = {
        "name": "rol",
        "input_dir": str(source),
        "output_dir": str(tmp_path / "uit"),
        "side": "left",
        "band": 0.36,
        "sensitivity": 50,
        "offsets": {"left": 0, "right": 20, "top": 0, "bottom": 20},
        "faults": ["b.png", "weg.png", "b.png"],
        "imprints": [
            {
                "text": "TITEL",
                "place": "top-left",
                "shift": -4,
                "start": 1,
                "end": 2,
                "transparency": 30,
                "color": "#00ff00",
                "size": 40,
            },
            *({"text": f"extra {index}", "place": "middle-center"} for index in range(9)),
        ],
    }
    try:
        saved = _request(base, "/api/project", body)
        assert saved["faults"] == ["b.png"]
        assert len(saved["imprints"]) == 9
        assert saved["imprints"][0]["color"] == "#00ff00"
        assert saved["imprints"][0]["transparency"] == 30
        assert saved["imprints"][0]["shift"] == -4
        kept = _request(base, "/api/project", {**body, "sensitivity": 60})
        assert kept["faults"] == ["b.png"]
        without_key = {key: value for key, value in body.items() if key != "faults"}
        without_key["sensitivity"] = 70
        again = _request(base, "/api/project", without_key)
        assert again["faults"] == ["b.png"]
        stored = _request(base, "/api/project?name=rol")
        assert stored["faults"] == ["b.png"]
        assert stored["sensitivity"] == 70
        (source / "b.png").unlink()
        dropped = _request(base, "/api/project", {**body, "faults": ["a.png", "b.png"]})
        assert dropped["faults"] == ["a.png"]
        loaded = _request(base, "/api/project?name=rol")
        assert loaded["faults"] == ["a.png"]
        assert loaded["imprints"][0]["text"] == "TITEL"
        saved_selection = _request(
            base,
            "/api/project",
            {
                **body,
                "crop_selections": [
                    {"from": 4, "to": 2, "processed": "22-12-2026 19:40"},
                    {"from": 0, "to": 3},
                    "weg",
                ],
            },
        )
        assert saved_selection["ok"] is True
        stored_selection = _request(base, "/api/project?name=rol")
        assert stored_selection["crop_selections"] == [
            {"from": 2, "to": 4, "processed": "22-12-2026 19:40"}
        ]
        kept_settings = _request(
            base,
            "/api/project",
            {
                **body,
                "crop_selections": [
                    {
                        "from": 1,
                        "to": 2,
                        "processed": "",
                        "settings": {"sensitivity": 40},
                        "job": {"filters": [{"id": "greyscale"}]},
                    }
                ],
            },
        )
        assert kept_settings["ok"] is True
        stored_settings = _request(base, "/api/project?name=rol")
        assert stored_settings["crop_selections"][0]["job"]["filters"] == [{"id": "greyscale"}]
        assert stored_settings["crop_selections"][0]["settings"]["sensitivity"] == 40
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_rescan_measures_only_the_faulty_frames(tmp_path: Path):
    import urllib.error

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

    def wait_job() -> dict:
        deadline = time.time() + 30
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        return job

    try:
        _request(base, "/api/open", {"path": str(source)})
        first = _request(base, "/api/frame?index=0&side=left&band=0.36&sensitivity=50")
        perf = first["perforation"]
        box = first["suggestion"]
        body = {
            "side": "left",
            "band": 0.36,
            "sensitivity": 50,
            "offsets": {
                "left": box["left"] - perf["anchor_x"],
                "right": box["right"] - perf["anchor_x"],
                "top": box["top"] - perf["anchor_y"],
                "bottom": box["bottom"] - perf["anchor_y"],
            },
            "only": ["b.png", "weg.png"],
        }
        _request(base, "/api/scan", body)
        job = wait_job()
        assert job["rescan"] is True
        assert job["total"] == 1
        assert job["failed"] == 1
        assert job["checked"] == ["b.png"]
        assert job["failures"] == [{"name": "b.png", "message": job["failures"][0]["message"]}]
        assert "b.png" == job["failures"][0]["name"]
        _request(base, "/api/scan", {**body, "sensitivity": 100})
        job = wait_job()
        assert job["rescan"] is True
        assert job["total"] == 1
        assert job["failed"] == 0
        assert job["succeeded"] == 1
        assert job["checked"] == ["b.png"]
        assert job["failures"] == []
        try:
            _request(base, "/api/scan", {**body, "only": ["weg.png"]})
        except urllib.error.HTTPError as error:
            assert error.code == 400
            assert "niet meer in de bronmap" in json.loads(error.read().decode("utf-8"))["error"]
        else:
            raise AssertionError("een onbekende naam moet geweigerd worden")
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_previous_faults_stay_when_the_new_list_is_empty(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    source = tmp_path / "scans"
    source.mkdir()
    for name in ("a.png", "b.png"):
        Image.fromarray(np.full((24, 32, 3), 20, dtype=np.uint8), mode="RGB").save(source / name)
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    body = {
        "name": "rol",
        "input_dir": str(source),
        "output_dir": str(tmp_path / "uit"),
        "side": "left",
        "band": 0.36,
        "sensitivity": 50,
        "offsets": {"left": 0, "right": 20, "top": 0, "bottom": 20},
        "faults": ["b.png"],
        "kept_faults": ["a.png", "b.png"],
    }
    try:
        saved = _request(base, "/api/project", body)
        assert saved["faults"] == ["b.png"]
        assert saved["kept_faults"] == ["a.png", "b.png"]
        cleared = {key: value for key, value in body.items() if key != "kept_faults"}
        cleared["faults"] = []
        again = _request(base, "/api/project", cleared)
        assert again["faults"] == []
        assert again["kept_faults"] == ["a.png", "b.png"]
        replaced = _request(base, "/api/project", {**body, "kept_faults": ["weg.png", "a.png"]})
        assert replaced["kept_faults"] == ["a.png"]
        loaded = _request(base, "/api/project?name=rol")
        assert loaded["kept_faults"] == ["a.png"]
        assert loaded["faults"] == ["b.png"]
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_remove_can_move_named_frames_into_foute_frames(tmp_path: Path):
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    source = tmp_path / "scans"
    source.mkdir()
    image = np.zeros((8, 8, 3), dtype=np.uint8)
    for name in ("a.png", "b.png", "c.png"):
        Image.fromarray(image, mode="RGB").save(source / name)
    try:
        _request(base, "/api/open", {"path": str(source)})
        result = _request(
            base,
            "/api/frame/remove",
            {"names": ["c.png", "a.png"], "folder": "Foute frames"},
        )
        assert result["frames"] == ["b.png"]
        assert result["moved"] == ["c.png", "a.png"]
        assert "Foute frames" in result["message"]
        assert (source / "Foute frames" / "a.png").is_file()
        assert (source / "Foute frames" / "c.png").is_file()
        assert not (source / "a.png").exists()
        import urllib.error

        blocked = None
        try:
            _request(
                base,
                "/api/frame/renumber",
                {"prefix": "FR", "start": 1, "end": 1, "faults": ["b.png"]},
            )
        except urllib.error.HTTPError as error:
            blocked = json.loads(error.read().decode("utf-8"))["error"]
        assert blocked and "foute frames" in blocked
        assert (source / "b.png").is_file()
        renamed = _request(
            base,
            "/api/frame/renumber",
            {"prefix": "FR", "start": 1, "end": 1, "faults": []},
        )
        assert renamed["frames"] == ["FR1.png"]
        assert (source / "FR1.png").is_file()
        assert not (source / "b.png").exists()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_second_perforation_area_is_returned_and_saved(tmp_path: Path):
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    source = tmp_path / "scans"
    source.mkdir()
    image = np.full((768, 1024, 3), 12, dtype=np.uint8)
    image[170:540, 170:800] = (90, 120, 70)
    image[70:152, 40:160] = 246
    image[548:630, 40:160] = 246
    image[72:154, 830:950] = 246
    image[550:632, 830:950] = 246
    Image.fromarray(image, mode="RGB").save(source / "frame_0001.png")
    output = tmp_path / "uitsnede"
    try:
        _request(base, "/api/open", {"path": str(source)})
        plain = _request(base, "/api/frame?index=0&side=left&band=0.36&sensitivity=50")
        assert plain["second"] is None
        shown = _request(base, "/api/frame?index=0&side=left&band=0.36&sensitivity=50&second=right")
        assert shown["second"]["side"] == "right"
        assert shown["second"]["x"] > 800
        perf = shown["perforation"]
        box = shown["suggestion"]
        _request(
            base,
            "/api/project",
            {
                "name": "tweede",
                "input_dir": str(source),
                "output_dir": str(output),
                "side": "left",
                "band": 0.36,
                "sensitivity": 50,
                "offsets": {
                    "left": box["left"] - perf["anchor_x"],
                    "right": box["right"] - perf["anchor_x"],
                    "top": box["top"] - perf["anchor_y"],
                    "bottom": box["bottom"] - perf["anchor_y"],
                },
                "second_side": "right",
                "second_pad": {"left": 2, "top": 0, "right": 1, "bottom": 0},
            },
        )
        loaded = _request(base, "/api/project?name=tweede")
        assert loaded["second_side"] == "right"
        assert loaded["second_pad"]["left"] == 2
        assert loaded["second_pad"]["right"] == 1
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_each_selection_batch_keeps_its_own_filters(tmp_path: Path):
    source = tmp_path / "scans"
    source.mkdir()
    for name in ("een.png", "twee.png"):
        image, _ = make_scan()
        Image.fromarray(image, mode="RGB").save(source / name)
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        _request(base, "/api/open", {"path": str(source)})
        first = _request(base, "/api/frame?index=0&side=left&band=0.36")
        perf = first["perforation"]
        box = first["suggestion"]
        offsets = {
            "left": box["left"] - perf["anchor_x"],
            "right": box["right"] - perf["anchor_x"],
            "top": box["top"] - perf["anchor_y"],
            "bottom": box["bottom"] - perf["anchor_y"],
        }
        target = tmp_path / "uitsnede"
        shared = {
            "output_dir": str(target),
            "side": "left",
            "band": 0.36,
            "offsets": offsets,
            "reference_size": {"width": first["width"], "height": first["height"]},
        }
        _request(
            base,
            "/api/process",
            {
                **shared,
                "selection_batches": [
                    {**shared, "names": ["een.png"], "filters": []},
                    {**shared, "names": ["twee.png"], "filters": [{"id": "greyscale"}]},
                ],
            },
        )
        deadline = time.time() + 30
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job.get("error") in (None, "")
        assert job["succeeded"] == 2
        colour = np.asarray(Image.open(target / "een.png"))
        grey = np.asarray(Image.open(target / "twee.png"))
        assert not np.array_equal(colour[:, :, 0], colour[:, :, 1])
        assert np.array_equal(grey[:, :, 0], grey[:, :, 1])
        assert np.array_equal(grey[:, :, 1], grey[:, :, 2])
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_each_selection_batch_keeps_its_own_frame_and_perforation(tmp_path: Path):
    source = tmp_path / "scans"
    source.mkdir()
    for name in ("een.png", "twee.png"):
        image, _ = make_scan()
        Image.fromarray(image, mode="RGB").save(source / name)
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        _request(base, "/api/open", {"path": str(source)})
        first = _request(base, "/api/frame?index=0&side=left&band=0.36")
        perf = first["perforation"]
        box = first["suggestion"]
        offsets = {
            "left": box["left"] - perf["anchor_x"],
            "right": box["right"] - perf["anchor_x"],
            "top": box["top"] - perf["anchor_y"],
            "bottom": box["bottom"] - perf["anchor_y"],
        }
        wide = {
            "crop": {
                "left": box["left"],
                "top": box["top"],
                "right": box["right"],
                "bottom": box["bottom"],
            },
            "perforation": {
                "x": perf["x"],
                "y": perf["y"],
                "width": perf["width"],
                "height": perf["height"],
                "side": perf["side"],
            },
        }
        narrow_box = dict(wide["crop"])
        narrow_box["right"] = narrow_box["left"] + max(40, (narrow_box["right"] - narrow_box["left"]) // 2)
        narrow = {"crop": narrow_box, "perforation": wide["perforation"]}
        target = tmp_path / "uitsnede"
        shared = {
            "output_dir": str(target),
            "side": "left",
            "band": 0.36,
            "offsets": offsets,
            "reference_size": {"width": first["width"], "height": first["height"]},
        }
        _request(
            base,
            "/api/process",
            {
                **shared,
                "selection_batches": [
                    {**shared, "names": ["een.png"], "fixed_reference": wide},
                    {**shared, "names": ["twee.png"], "fixed_reference": narrow},
                ],
            },
        )
        deadline = time.time() + 30
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job.get("error") in (None, "")
        assert job["succeeded"] == 2
        first_crop = Image.open(target / "een.png")
        second_crop = Image.open(target / "twee.png")
        assert first_crop.size[0] == wide["crop"]["right"] - wide["crop"]["left"]
        assert second_crop.size[0] == narrow["crop"]["right"] - narrow["crop"]["left"]
        assert first_crop.size[0] != second_crop.size[0]
    finally:
        server.shutdown()
        server.server_close()
        reset_state()


def test_approved_restored_frame_is_cropped_into_the_output(tmp_path: Path):
    reset_state()
    server = serve(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        source = tmp_path / "scans"
        source.mkdir()
        for index, shift in enumerate(DEMO_SHIFTS[:3], start=1):
            image, _ = make_scan(shift=shift)
            Image.fromarray(image, mode="RGB").save(source / f"frame_{index:04d}.png")

        opened = _request(base, "/api/open", {"path": str(source)})
        assert opened["count"] == 3
        first = _request(base, "/api/frame?index=0&side=left&band=0.36")
        perf = first["perforation"]
        box = first["suggestion"]
        offsets = {
            "left": box["left"] - perf["anchor_x"],
            "right": box["right"] - perf["anchor_x"],
            "top": box["top"] - perf["anchor_y"],
            "bottom": box["bottom"] - perf["anchor_y"],
        }
        target = tmp_path / "uitsnede"
        job_body = {
            "output_dir": str(target),
            "side": "left",
            "band": 0.36,
            "offsets": offsets,
            "reference_size": {"width": first["width"], "height": first["height"]},
        }
        _request(base, "/api/process", job_body)
        deadline = time.time() + 30
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job["succeeded"] == 3
        previous = (target / "frame_0002.png").read_bytes()
        Image.new("RGB", (12, 12), (1, 2, 3)).save(target / "frame_0002.png")
        stale = (target / "frame_0002.png").read_bytes()

        fixed = _request(
            base,
            "/api/frame/fix",
            {
                "name": "frame_0002.png",
                "patches": [{"neighbor": "frame_0001.png", "left": 40, "top": 40, "right": 80, "bottom": 80}],
            },
        )
        assert "frame_0002.png" not in fixed["frames"]
        assert "frame_0002.png" in fixed["fixed"]
        restored = source / "fixed frames" / "frame_0002.png"
        picture = Image.open(restored).convert("RGB")
        mark = (220, 30, 40)
        for x in range(picture.size[0] // 2 - 4, picture.size[0] // 2 + 4):
            for y in range(picture.size[1] // 2 - 4, picture.size[1] // 2 + 4):
                picture.putpixel((x, y), mark)
        picture.save(restored)

        _request(base, "/api/process", {**job_body, "place_fixed": True})
        deadline = time.time() + 30
        job = {}
        while time.time() < deadline:
            job = _request(base, "/api/job")
            if not job["running"]:
                break
            time.sleep(0.05)
        assert job.get("error") in (None, "")
        assert job["succeeded"] == 1
        assert "frame_0002.png" in job["frames"]
        assert job["fixed"] == []
        assert (source / "frame_0002.png").is_file()
        assert not (source / "fixed frames" / "frame_0002.png").exists()
        assert (source / "Beschadigde frames" / "frame_0002.png").is_file()
        cropped = Image.open(target / "frame_0002.png").convert("RGB")
        assert (target / "frame_0002.png").read_bytes() != stale
        assert (target / "frame_0002.png").read_bytes() != previous
        colors = {cropped.getpixel((x, y)) for x in range(cropped.size[0]) for y in range(cropped.size[1])}
        assert mark in colors
        assert (target / "frame_0001.png").is_file()
    finally:
        server.shutdown()
        server.server_close()
        reset_state()
