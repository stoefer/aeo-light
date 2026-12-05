"""Verwerk een hele map met dezelfde afstanden tot de perforatierand."""

from __future__ import annotations

import json
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

from .crop import ANCHOR_TEXT, SIDE_NL, CropOffsets, resolve_crop
from .detect import find_perforation
from .images import list_frames, load_frame, save_frame, to_rgb8

ProgressFn = Callable[[int, int, str], None]
ResultFn = Callable[["FrameResult", int, int], None]
CancelFn = Callable[[], bool]


@dataclass
class FrameResult:
    name: str
    ok: bool
    message: str
    perforation: dict | None = None
    crop: dict | None = None

    def to_dict(self) -> dict:
        return {
            "name": self.name,
            "ok": self.ok,
            "message": self.message,
            "perforation": self.perforation,
            "crop": self.crop,
        }


@dataclass
class BatchResult:
    total: int
    succeeded: int
    failed: int
    cancelled: bool
    output_dir: str
    report_path: str
    frames: list[FrameResult] = field(default_factory=list)

    def to_dict(self) -> dict:
        return {
            "total": self.total,
            "succeeded": self.succeeded,
            "failed": self.failed,
            "cancelled": self.cancelled,
            "output_dir": self.output_dir,
            "report_path": self.report_path,
            "frames": [frame.to_dict() for frame in self.frames],
        }


def process_folder(
    input_dir: Path,
    output_dir: Path,
    offsets: CropOffsets,
    *,
    side: str,
    band_fraction: float = 0.36,
    reference_size: tuple[int, int] | None = None,
    on_progress: ProgressFn | None = None,
    on_result: ResultFn | None = None,
    should_cancel: CancelFn | None = None,
) -> BatchResult:
    if side == "auto":
        raise ValueError("Zet de kant vast voordat de map verwerkt wordt.")
    input_dir = input_dir.resolve()
    output_dir = output_dir.resolve()
    if input_dir == output_dir:
        raise ValueError("De doelmap moet een andere map zijn dan de bronmap.")
    if not input_dir.is_dir():
        raise ValueError("De bronmap bestaat niet.")

    frames = list_frames(input_dir)
    if not frames:
        raise ValueError("De bronmap bevat geen beelden.")
    output_dir.mkdir(parents=True, exist_ok=True)

    locked = offsets.normalized()
    results: list[FrameResult] = []
    cancelled = False
    for index, path in enumerate(frames, start=1):
        if should_cancel and should_cancel():
            cancelled = True
            break
        if on_progress:
            on_progress(index, len(frames), path.name)
        outcome = _process_one(
            path,
            output_dir / path.name,
            locked,
            side=side,
            band_fraction=band_fraction,
            reference_size=reference_size,
        )
        results.append(outcome)
        if on_result:
            on_result(outcome, index, len(frames))

    succeeded = sum(1 for item in results if item.ok)
    report = {
        "model": "zwarte-rand-lichte-perforatie",
        "side": side,
        "side_label": SIDE_NL.get(side, side),
        "anchor": ANCHOR_TEXT.get(side, ""),
        "band_fraction": band_fraction,
        "offsets": locked.to_dict(),
        "reference_size": (
            {"width": reference_size[0], "height": reference_size[1]}
            if reference_size
            else None
        ),
        "cancelled": cancelled,
        "total": len(frames),
        "processed": len(results),
        "succeeded": succeeded,
        "failed": len(results) - succeeded,
        "frames": [item.to_dict() for item in results],
    }
    report_path = output_dir / "framesnede-rapport.json"
    report_path.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return BatchResult(
        total=len(frames),
        succeeded=succeeded,
        failed=len(results) - succeeded,
        cancelled=cancelled,
        output_dir=str(output_dir),
        report_path=str(report_path),
        frames=results,
    )


def _process_one(
    source: Path,
    dest: Path,
    offsets: CropOffsets,
    *,
    side: str,
    band_fraction: float,
    reference_size: tuple[int, int] | None,
) -> FrameResult:
    try:
        image = load_frame(source)
    except Exception as error:  # een kapot bestand mag de rest niet stoppen
        return FrameResult(source.name, False, f"Kan het beeld niet openen: {error}")

    width, height = image.size
    if reference_size and (width, height) != reference_size:
        return FrameResult(
            source.name,
            False,
            f"Andere afmeting ({width}×{height}) dan het referentieframe "
            f"({reference_size[0]}×{reference_size[1]}).",
        )
    try:
        perforation = find_perforation(to_rgb8(image), side=side, band_fraction=band_fraction)
    except Exception as error:
        return FrameResult(source.name, False, f"Detectie mislukt: {error}")
    if perforation is None:
        return FrameResult(
            source.name,
            False,
            "Geen lichte perforatie in de donkere rand gevonden.",
        )
    if perforation.side != side:
        return FrameResult(
            source.name,
            False,
            "De perforatie zit niet aan de vastgezette kant.",
            perforation=perforation.to_dict(),
        )

    box, problem = resolve_crop(perforation, offsets, width, height)
    if problem:
        return FrameResult(
            source.name,
            False,
            problem,
            perforation=perforation.to_dict(),
            crop=box.to_dict(),
        )
    cropped = image.crop((box.left, box.top, box.right, box.bottom))
    try:
        save_frame(cropped, dest)
    except Exception as error:
        return FrameResult(source.name, False, f"Opslaan mislukt: {error}")
    return FrameResult(
        source.name,
        True,
        "Uitgesneden.",
        perforation=perforation.to_dict(),
        crop=box.to_dict(),
    )
