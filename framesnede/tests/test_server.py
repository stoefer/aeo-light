"""De lokale bediening houdt de afstand tot de perforatie gelijk over een map."""

from __future__ import annotations

import json
import threading
import time
import urllib.request
from pathlib import Path

import numpy as np
from PIL import Image

from framesnede.server import reset_state, serve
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
