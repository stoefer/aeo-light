"""Zoek frames waarvan het beeldkenmerk buiten de referentielijn valt."""

from __future__ import annotations

from collections.abc import Callable, Sequence
from dataclasses import dataclass, field
import os
from pathlib import Path
import shutil

from framepositie_core.detect import (
    DEFAULT_SENSITIVITY,
    classify_shift,
    clamp_search_radius,
    clamp_sensitivity,
    default_template_half,
    match_vertical_shift,
    min_correlation_for,
)
from framepositie_core.images import FRAME_EXTENSIONS, load_profile


class ScanError(Exception):
    """Een scan kan niet starten of een frame kan niet worden verplaatst."""


@dataclass
class FrameDecision:
    name: str
    action: str
    shift: int | None
    correlation: float | None
    detail: str
    destination: str | None = None


@dataclass
class ScanSummary:
    start_frames: int
    moved: int
    kept: int
    unreadable: int
    outside: int
    move_failed: int
    cancelled: bool
    destination: str
    report: str | None = None
    decisions: list[FrameDecision] = field(default_factory=list)


ProgressCallback = Callable[[int, int, "ScanSummary"], None]
CancelCheck = Callable[[], bool]


def natural_key(path: Path) -> list[object]:
    parts: list[object] = []
    token = ""
    for character in path.name.casefold():
        if character.isdigit():
            token += character
            continue
        if token:
            parts.append(int(token))
            token = ""
        parts.append(character)
    if token:
        parts.append(int(token))
    return parts


def list_frames(folder: Path) -> list[Path]:
    if not folder.is_dir():
        raise ScanError(f"Bronmap bestaat niet: {folder}")
    frames = [
        entry
        for entry in folder.iterdir()
        if entry.is_file() and entry.suffix.lower() in FRAME_EXTENSIONS
    ]
    frames.sort(key=natural_key)
    return frames


def assert_destination_ok(source: Path, destination: Path) -> Path:
    source_resolved = source.resolve()
    destination_resolved = destination.expanduser().absolute()
    if destination_resolved.exists() and not destination_resolved.is_dir():
        raise ScanError("De bestemming bestaat al en is geen map.")
    if destination_resolved.resolve() == source_resolved:
        raise ScanError("De bestemmingsmap mag niet dezelfde map zijn als de bronmap.")
    return destination_resolved


def move_frame(source: Path, destination_dir: Path) -> Path:
    destination_dir.mkdir(parents=True, exist_ok=True)
    target = _unique_destination(destination_dir, source.name)
    try:
        os.rename(source, target)
    except OSError:
        shutil.move(str(source), str(target))
    return target


def run_scan(
    folder: Path,
    destination: Path,
    reference_name: str,
    line_y: int,
    tolerance: int,
    search_radius: int,
    sensitivity: int = DEFAULT_SENSITIVITY,
    move: bool = True,
    progress: ProgressCallback | None = None,
    cancel: CancelCheck | None = None,
) -> ScanSummary:
    frames = list_frames(folder)
    summary = ScanSummary(
        start_frames=len(frames),
        moved=0,
        kept=0,
        unreadable=0,
        outside=0,
        move_failed=0,
        cancelled=False,
        destination=str(destination),
    )
    if not frames:
        raise ScanError("Geen filmframes in deze map gevonden.")
    if tolerance < 0:
        raise ScanError("De tolerantie moet 0 of groter zijn.")

    reference_path = _find_reference(frames, reference_name)
    try:
        reference = load_profile(reference_path)
    except (OSError, ValueError) as error:
        raise ScanError(
            f"Het referentieframe kan niet worden gelezen: {reference_path.name}. {error}"
        ) from error

    line = min(max(int(line_y), 0), len(reference.profile) - 1)
    radius = clamp_search_radius(search_radius, tolerance, len(reference.profile))
    contrast = clamp_sensitivity(sensitivity)
    half = default_template_half(len(reference.profile))
    destination_dir = assert_destination_ok(folder, destination) if move else destination

    total = len(frames)
    for index, path in enumerate(frames):
        if cancel is not None and cancel():
            summary.cancelled = True
            break
        decision = _judge_frame(
            path,
            reference.profile,
            line,
            radius,
            half,
            tolerance,
            contrast,
            is_reference=path == reference_path,
        )
        if decision.action == "move":
            summary.outside += 1
            if move:
                try:
                    target = move_frame(path, destination_dir)
                except OSError as error:
                    decision.action = "move_failed"
                    decision.detail = f"verplaatsen mislukt: {error}"
                    summary.move_failed += 1
                else:
                    decision.destination = str(target)
                    summary.moved += 1
        elif decision.action == "keep":
            summary.kept += 1
        elif decision.action == "unreadable":
            summary.unreadable += 1
        summary.decisions.append(decision)
        if progress is not None:
            progress(index + 1, total, summary)

    if move and summary.moved > 0:
        summary.report = str(
            _write_report(destination_dir, summary, line, tolerance, radius, contrast)
        )
        summary.destination = str(destination_dir)
    return summary


def _judge_frame(
    path: Path,
    reference_profile: Sequence[float],
    line_y: int,
    search_radius: int,
    template_half: int,
    tolerance: int,
    sensitivity: int,
    is_reference: bool,
) -> FrameDecision:
    if is_reference:
        return FrameDecision(
            name=path.name,
            action="keep",
            shift=0,
            correlation=1.0,
            detail="referentieframe",
        )
    try:
        candidate = load_profile(path)
    except (OSError, ValueError) as error:
        return FrameDecision(
            name=path.name,
            action="unreadable",
            shift=None,
            correlation=None,
            detail=str(error),
        )
    floor = min_correlation_for(sensitivity)
    shift, correlation = match_vertical_shift(
        reference_profile,
        candidate.profile,
        line_y,
        search_radius,
        template_half,
        sensitivity=sensitivity,
    )
    action = classify_shift(shift, correlation, tolerance, floor)
    if action == "unreadable":
        detail = "geen meting mogelijk binnen het zoekbereik"
    elif action == "move" and (correlation < floor or shift is None):
        detail = f"lage overeenkomst ({correlation:.2f})"
    else:
        detail = f"afwijking {int(shift):+d} px"
    return FrameDecision(
        name=path.name,
        action=action,
        shift=shift,
        correlation=correlation,
        detail=detail,
    )


def _find_reference(frames: Sequence[Path], reference_name: str) -> Path:
    for path in frames:
        if path.name == reference_name:
            return path
    raise ScanError(
        f"Het referentieframe '{reference_name}' staat niet meer in de map. "
        "Open de map opnieuw."
    )


def _unique_destination(directory: Path, name: str) -> Path:
    candidate = directory / name
    if not candidate.exists():
        return candidate
    stem = Path(name).stem
    suffix = Path(name).suffix
    number = 1
    while True:
        candidate = directory / f"{stem}-{number}{suffix}"
        if not candidate.exists():
            return candidate
        number += 1


def _write_report(
    destination: Path,
    summary: ScanSummary,
    line_y: int,
    tolerance: int,
    search_radius: int,
    sensitivity: int = DEFAULT_SENSITIVITY,
) -> Path:
    lines = [
        f"Gevonden startframes: {summary.start_frames}",
        f"Verplaatste frames: {summary.moved}",
        f"Buiten tolerantie: {summary.outside}",
        f"Binnen tolerantie: {summary.kept}",
        f"Niet leesbaar: {summary.unreadable}",
        f"Verplaatsen mislukt: {summary.move_failed}",
        f"Referentielijn: {line_y} px",
        f"Wegfilteren boven: {tolerance} px",
        f"Tolerantie: {tolerance} px",
        f"Zoekbereik: {search_radius} px",
        "Zoekbereik filtert niets weg.",
        f"Gevoeligheid: {sensitivity}",
        "",
    ]
    for decision in summary.decisions:
        if decision.action == "keep":
            continue
        shift = "" if decision.shift is None else str(decision.shift)
        lines.append(f"{decision.action}\t{decision.name}\t{shift}\t{decision.detail}")
    report = destination / "framepositie-rapport.txt"
    report.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return report
