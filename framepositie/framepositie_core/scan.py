"""Zoek frames waarvan het beeldkenmerk buiten de referentielijn valt."""

from __future__ import annotations

from collections.abc import Callable, Sequence
from dataclasses import dataclass, field
import os
from pathlib import Path
import shutil

from framepositie_core.detect import (
    DEFAULT_SENSITIVITY,
    HOLE_REACH,
    PERF_MIN_CORRELATION,
    classify_shift,
    clamp_search_radius,
    clamp_sensitivity,
    frame_bar_usable,
    hole_centers,
    normalize_perforation_mode,
    opening_against_region,
    match_frame_bar,
    match_hole_positions,
    match_perforation_shift,
    match_vertical_shift,
    min_correlation_for,
    resolve_shift,
)
from framepositie_core.images import FRAME_EXTENSIONS, load_profile


REPORT_NAME = "framepositie-rapport.txt"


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
    range_label: str | None = None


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
    first: int | None = None,
    last: int | None = None,
    frames: Sequence[Path] | None = None,
    write_report: bool = True,
    top_line_y: int | None = None,
    perforation_mode: str = "donker",
    perforation_region: dict[str, object] | None = None,
) -> ScanSummary:
    ordered = list(frames) if frames is not None else list_frames(folder)
    summary = ScanSummary(
        start_frames=0,
        moved=0,
        kept=0,
        unreadable=0,
        outside=0,
        move_failed=0,
        cancelled=False,
        destination=str(destination),
    )
    if not ordered:
        raise ScanError("Geen filmframes in deze map gevonden.")
    if tolerance < 0:
        raise ScanError("De tolerantie moet 0 of groter zijn.")
    start, end = _range_bounds(first, last, len(ordered))
    chosen = ordered[start:end]
    summary.start_frames = len(chosen)
    range_label = None
    if first is not None or last is not None:
        range_label = (
            f"{start + 1}-{end} · gevoeligheid {clamp_sensitivity(sensitivity)}"
            f" · afwijking {int(tolerance)} px · lijn {int(line_y)} px"
        )

    reference_path = _find_reference(ordered, reference_name)
    background = normalize_perforation_mode(perforation_mode)
    try:
        reference = load_profile(reference_path, perforation_mode=background)
    except (OSError, ValueError) as error:
        raise ScanError(
            f"Het referentieframe kan niet worden gelezen: {reference_path.name}. {error}"
        ) from error

    line = min(max(int(line_y), 0), len(reference.profile) - 1)
    height = len(reference.profile)
    region = _clip_region(perforation_region, reference.width, height)
    top_line = _optional_line(top_line_y, height, line)
    radius = clamp_search_radius(max(int(search_radius), height // 3), tolerance, height)
    contrast = clamp_sensitivity(sensitivity)
    destination_dir = assert_destination_ok(folder, destination) if move else destination

    total = len(chosen)
    for index, path in enumerate(chosen):
        if cancel is not None and cancel():
            summary.cancelled = True
            break
        if not path.exists():
            summary.decisions.append(
                FrameDecision(
                    name=path.name,
                    action="skipped",
                    shift=None,
                    correlation=None,
                    detail="al verplaatst in een eerdere range",
                    range_label=range_label,
                )
            )
            if progress is not None:
                progress(index + 1, total, summary)
            continue
        decision = _judge_frame(
            path,
            reference.profile,
            line,
            radius,
            tolerance,
            contrast,
            is_reference=path == reference_path,
            top_line_y=top_line,
            reference_perforations=reference.perforations,
            perforation_mode=background,
            perforation_region=region,
        )
        decision.range_label = range_label
        if decision.action == "move":
            summary.outside += 1
        elif decision.action == "keep":
            summary.kept += 1
        elif decision.action == "unreadable":
            summary.unreadable += 1
        summary.decisions.append(decision)
        if progress is not None:
            progress(index + 1, total, summary)

    if not summary.cancelled:
        _keep_shared_shifts(summary.decisions, tolerance)
        summary.kept = sum(1 for item in summary.decisions if item.action == "keep")
        summary.outside = sum(1 for item in summary.decisions if item.action == "move")
        summary.unreadable = sum(1 for item in summary.decisions if item.action == "unreadable")
        paths = {path.name: path for path in chosen}
        if move:
            for decision in summary.decisions:
                if decision.action != "move":
                    continue
                path = paths.get(decision.name)
                if path is None or not path.exists():
                    continue
                try:
                    target = move_frame(path, destination_dir)
                except OSError as error:
                    decision.action = "move_failed"
                    decision.detail = f"verplaatsen mislukt: {error}"
                    summary.move_failed += 1
                else:
                    decision.destination = str(target)
                    summary.moved += 1
            summary.outside = sum(
                1 for item in summary.decisions if item.action in ("move", "move_failed")
            )
        if progress is not None:
            progress(total, total, summary)

    if write_report and move and summary.moved > 0:
        summary.report = str(
            _write_report(
                destination_dir, summary, line, tolerance, radius, contrast, top_line, background, region
            )
        )
        summary.destination = str(destination_dir)
    return summary


def run_batch(
    folder: Path,
    destination: Path,
    ranges: Sequence[object],
    move: bool = True,
    progress: ProgressCallback | None = None,
    cancel: CancelCheck | None = None,
    perforation_mode: str = "donker",
    perforation_region: dict[str, object] | None = None,
) -> ScanSummary:
    """Run each range with the settings stored on that range."""
    ordered = list_frames(folder)
    if not ordered:
        raise ScanError("Geen filmframes in deze map gevonden.")
    specs = [_range_spec(item, len(ordered)) for item in ranges]
    if not specs:
        raise ScanError("Selecteer minstens één range.")
    for spec in specs:
        _find_reference(ordered, spec["referenceName"])

    total = sum(spec["toFrame"] - spec["fromFrame"] + 1 for spec in specs)
    combined = ScanSummary(
        start_frames=total,
        moved=0,
        kept=0,
        unreadable=0,
        outside=0,
        move_failed=0,
        cancelled=False,
        destination=str(destination),
    )
    destination_dir = assert_destination_ok(folder, destination) if move else destination
    background = normalize_perforation_mode(perforation_mode)
    done = 0
    for spec in specs:
        finished = _copy_summary(combined)

        def on_progress(
            processed: int,
            _total: int,
            summary: ScanSummary,
            finished: ScanSummary = finished,
            done: int = done,
        ) -> None:
            if progress is None:
                return
            live = _combine(finished, summary)
            live.start_frames = total
            progress(done + processed, total, live)

        part = run_scan(
            folder,
            destination_dir,
            spec["referenceName"],
            spec["lineY"],
            spec["tolerance"],
            spec["searchRadius"],
            spec["sensitivity"],
            move=move,
            top_line_y=spec["topLineY"],
            progress=on_progress,
            cancel=cancel,
            first=spec["fromFrame"],
            last=spec["toFrame"],
            frames=ordered,
            write_report=False,
            perforation_mode=str(spec.get("perforationMode") or background),
            perforation_region=spec.get("perforationRegion") or perforation_region,
        )
        combined = _combine(combined, part)
        combined.start_frames = total
        combined.destination = str(destination_dir)
        done += spec["toFrame"] - spec["fromFrame"] + 1
        if part.cancelled:
            combined.cancelled = True
            break

    if move and combined.moved > 0:
        combined.report = str(_write_batch_report(destination_dir, combined))
        combined.destination = str(destination_dir)
    return combined


def _optional_line(top_line_y: int | None, height: int, frame_line: int) -> int | None:
    if top_line_y is None:
        return None
    top = min(max(int(top_line_y), 0), height - 1)
    if abs(top - frame_line) < 8:
        return None
    return top


def _top_radius(frame_line: int, top_line: int, tolerance: int) -> int:
    """Keep the top edge local so it cannot lock onto the frame line."""
    gap = abs(int(frame_line) - int(top_line))
    return min(220, max(int(tolerance) * 3, 80, gap // 5))


def _measure(reference_profile, candidate_profile, line_y, search_radius, sensitivity, follow=True):
    return match_vertical_shift(
        reference_profile,
        candidate_profile,
        line_y,
        search_radius,
        sensitivity=sensitivity,
        follow=follow,
    )


def _judge_frame(
    path: Path,
    reference_profile: Sequence[float],
    line_y: int,
    search_radius: int,
    tolerance: int,
    sensitivity: int,
    is_reference: bool,
    top_line_y: int | None = None,
    reference_perforations: Sequence[float] | None = None,
    perforation_mode: str = "donker",
    perforation_region: tuple[int, int, int, int] | None = None,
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
        span = None if perforation_region is None else (perforation_region[0], perforation_region[2])
        candidate = load_profile(path, perforation_mode=perforation_mode, perforation_span=span)
    except (OSError, ValueError) as error:
        return FrameDecision(
            name=path.name,
            action="unreadable",
            shift=None,
            correlation=None,
            detail=str(error),
        )
    if perforation_region is not None:
        centers = hole_centers(candidate.perforations, perforation_mode) if candidate.perforations else []
        inside, region_shift = opening_against_region(
            centers, perforation_region[1], perforation_region[3]
        )
        if inside:
            return FrameDecision(
                name=path.name,
                action="keep",
                shift=int(region_shift or 0),
                correlation=1.0,
                detail=f"perforatie binnen het gebied ({int(region_shift or 0):+d} px)",
            )
        if region_shift is None:
            detail = "geen perforatie in het gebied"
        else:
            detail = f"perforatie buiten het gebied ({int(region_shift):+d} px)"
        return FrameDecision(
            name=path.name,
            action="move",
            shift=None if region_shift is None else int(region_shift),
            correlation=1.0,
            detail=detail,
        )
    floor = min_correlation_for(sensitivity)
    hole_reach = max(HOLE_REACH, int(tolerance) + 40)
    perf_shift, perf_correlation = match_hole_positions(
        reference_perforations,
        candidate.perforations,
        line_y,
        hole_reach,
        background=perforation_mode,
    )
    if perf_shift is None:
        # Openings were found, but they do not share one shift. The sliding
        # strip match must not replace that: it walks onto another bright row.
        ref_open = hole_centers(reference_perforations, perforation_mode) if reference_perforations else []
        cand_open = hole_centers(candidate.perforations, perforation_mode) if candidate.perforations else []
        if not (ref_open and cand_open):
            perf_shift, perf_correlation = match_perforation_shift(
                reference_perforations,
                candidate.perforations,
                min(int(search_radius), hole_reach),
            )
            if perf_shift is not None and abs(int(perf_shift)) > hole_reach:
                perf_shift = None
        perf_clear = perf_shift is not None and perf_correlation >= PERF_MIN_CORRELATION
    else:
        perf_clear = True
    # A caption on a black card is not a frame line. The sprocket holes are
    # the position; the lettering must not move the frame.
    bar_shift = None
    if frame_bar_usable(reference_profile) and frame_bar_usable(candidate.profile):
        bar_shift = match_frame_bar(
            reference_profile, candidate.profile, line_y, search_radius
        )
    allowance = int(tolerance)
    perf_outside = perf_clear and abs(int(perf_shift)) > allowance
    bar_inside = bar_shift is not None and abs(int(bar_shift)) <= allowance
    bar_outside = bar_shift is not None and abs(int(bar_shift)) > allowance
    # The hole and the frame bar describe one jump when they sit on the same
    # side of the allowance and within one allowance of each other.
    agreed = (
        perf_outside
        and bar_outside
        and abs(int(perf_shift) - int(bar_shift)) <= allowance
    )
    if agreed:
        return FrameDecision(
            name=path.name,
            action="move",
            shift=int(perf_shift),
            correlation=perf_correlation,
            detail=f"perforaties {int(perf_shift):+d} px, beeldovergang {int(bar_shift):+d} px",
        )
    # A hole that jumps while the frame bar stays has locked onto another
    # bright patch. The bar is the position of the film, so the frame stays.
    if perf_outside and bar_inside:
        return FrameDecision(
            name=path.name,
            action="keep",
            shift=int(bar_shift),
            correlation=1.0,
            detail=f"beeldovergang {int(bar_shift):+d} px, perforaties {int(perf_shift):+d} px",
        )
    # The frame bar is the second measurement. It catches a bad scan whose
    # holes stayed inside the allowance, including an upward jump whose
    # picture match locks onto a nearby edge. A scene change leaves the bar.
    if bar_outside:
        perf_note = "" if not perf_clear else f", perforaties {int(perf_shift):+d} px"
        return FrameDecision(
            name=path.name,
            action="move",
            shift=int(bar_shift),
            correlation=1.0,
            detail=f"beeldovergang {int(bar_shift):+d} px{perf_note}",
        )
    if perf_outside:
        return FrameDecision(
            name=path.name,
            action="move",
            shift=int(perf_shift),
            correlation=perf_correlation,
            detail=f"perforaties {int(perf_shift):+d} px",
        )
    if perf_clear:
        bar_note = "" if bar_shift is None else f", beeldovergang {int(bar_shift):+d} px"
        return FrameDecision(
            name=path.name,
            action="keep",
            shift=int(perf_shift),
            correlation=perf_correlation,
            detail=f"perforaties {int(perf_shift):+d} px{bar_note}",
        )
    if bar_inside:
        perf_note = "" if not perf_clear else f", perforaties {int(perf_shift):+d} px"
        return FrameDecision(
            name=path.name,
            action="keep",
            shift=int(bar_shift),
            correlation=1.0,
            detail=f"beeldovergang {int(bar_shift):+d} px{perf_note}",
        )
    if not frame_bar_usable(candidate.profile):
        return FrameDecision(
            name=path.name,
            action="keep",
            shift=0 if not perf_clear else int(perf_shift),
            correlation=1.0,
            detail="zwart beeld, geen beeldovergang",
        )
    frame_shift, correlation, _on_edge = _measure(
        reference_profile, candidate.profile, line_y, search_radius, sensitivity
    )
    top_shift = None
    top_correlation = 0.0
    source = "framelijn"
    top_usable = False
    shift = frame_shift
    if top_line_y is not None:
        top_limit = _top_radius(line_y, top_line_y, tolerance)
        top_shift, top_correlation, top_edge = _measure(
            reference_profile,
            candidate.profile,
            top_line_y,
            top_limit,
            sensitivity,
            follow=False,
        )
        # A match on the image border can be a real zero shift. A match parked
        # on the search limit is the feature leaving the window, not a position.
        parked = top_edge and top_shift is not None and abs(int(top_shift)) >= top_limit - 1
        top_usable = top_shift is not None and top_correlation >= floor and not parked
        frame_usable = frame_shift is not None and correlation >= floor
        if top_usable and frame_usable:
            shift, source = resolve_shift(frame_shift, top_shift, tolerance)
            if source == "oneens":
                correlation = 1.0
            elif source == "bovenrand":
                correlation = top_correlation
        elif top_usable and abs(int(top_shift)) <= int(tolerance):
            shift, correlation, source = top_shift, top_correlation, "bovenrand"
        elif top_usable:
            shift, correlation, source = 0, 1.0, "oneens"
    action = classify_shift(shift, correlation, tolerance, floor)
    if action == "unreadable":
        detail = "geen meting mogelijk binnen het zoekbereik"
    elif action == "move" and (correlation < floor or shift is None):
        detail = f"lage overeenkomst ({correlation:.2f})"
    elif action == "move" and top_line_y is not None and not top_usable and shift is not None:
        detail = f"afwijking {int(shift):+d} px, bovenrand niet op zijn plaats"
    elif source == "oneens":
        if top_shift is None or frame_shift is None:
            detail = "bovenrand en framelijn wijzen niet dezelfde sprong aan"
        else:
            detail = (
                f"bovenrand {int(top_shift):+d} px en framelijn {int(frame_shift):+d} px"
                " wijzen niet dezelfde sprong aan"
            )
    elif source == "bovenrand" and top_shift is not None:
        frame_note = "" if frame_shift is None else f", framelijn {int(frame_shift):+d} px"
        if action == "keep":
            detail = f"bovenrand {int(top_shift):+d} px bevestigt de scan{frame_note}"
        else:
            detail = f"bovenrand {int(top_shift):+d} px{frame_note}"
    else:
        detail = f"afwijking {int(shift):+d} px"
    return FrameDecision(
        name=path.name,
        action=action,
        shift=shift,
        correlation=correlation,
        detail=detail,
    )


def _film_measurement(detail: str) -> bool:
    return detail.startswith("perforaties") or detail.startswith("beeldovergang")


def _keep_shared_shifts(decisions: list[FrameDecision], tolerance: int) -> None:
    """Keep a modest shift that repeats on three frames in a row.

    A bad scan is one frame that jumps while its neighbours stay on the
    reference. The same shift on a run of frames is the measurement, not a
    shock. A jump larger than 120 px still goes, even when several frames
    share it.
    """
    allowance = max(0, int(tolerance))
    modest = 120
    slack = max(12, allowance // 2)
    group: list[int] = []

    def close_group() -> None:
        if len(group) >= 3:
            for index in group:
                decision = decisions[index]
                decision.action = "keep"
                decision.detail = (
                    f"zelfde verschuiving als de omliggende frames ({int(decision.shift):+d} px)"
                )
        group.clear()

    for index, decision in enumerate(decisions):
        shift = decision.shift
        in_run = (
            decision.action == "move"
            and shift is not None
            and _film_measurement(decision.detail)
            and allowance < abs(int(shift)) <= modest
        )
        if not in_run:
            close_group()
            continue
        if group:
            previous = decisions[group[-1]].shift
            if previous is None or abs(int(shift) - int(previous)) > slack:
                close_group()
        group.append(index)
    close_group()


def _range_bounds(first: int | None, last: int | None, count: int) -> tuple[int, int]:
    start = 1 if first is None else int(first)
    end = count if last is None else int(last)
    if start < 1 or end < start or end > count:
        raise ScanError(f"Range {start} tot {end} valt buiten de {count} frames.")
    return start - 1, end


def _range_spec(item: object, count: int) -> dict[str, object]:
    if not isinstance(item, dict):
        raise ScanError("Een range is ongeldig.")
    try:
        first = int(item["fromFrame"])
        last = int(item["toFrame"])
        line_y = int(item.get("lineY", 0))
        tolerance = int(item.get("tolerance", 8))
        search_radius = int(item.get("searchRadius", 200))
        sensitivity = int(item.get("sensitivity", DEFAULT_SENSITIVITY))
    except (KeyError, TypeError, ValueError) as error:
        raise ScanError("Een range mist een geldig framenummer of instelling.") from error
    for value in (item["fromFrame"], item["toFrame"], item.get("lineY", 0), item.get("tolerance", 8)):
        if isinstance(value, bool):
            raise ScanError("Een range mist een geldig framenummer of instelling.")
    _range_bounds(first, last, count)
    reference = str(item.get("referenceName", "")).strip()
    if not reference:
        raise ScanError("Een range heeft geen referentieframe.")
    if tolerance < 0 or search_radius < 0 or line_y < 0:
        raise ScanError("Een range heeft een ongeldige instelling.")
    top_line = _optional_top_line(item.get("topLineY", None))
    return {
        "fromFrame": first,
        "toFrame": last,
        "referenceName": reference,
        "lineY": line_y,
        "topLineY": top_line,
        "tolerance": tolerance,
        "searchRadius": search_radius,
        "sensitivity": clamp_sensitivity(sensitivity),
        "perforationMode": item.get("perforationMode") if item.get("perforationMode") in ("donker", "grijs", "transparant") else "",
        "perforationRegion": _region_dict(item.get("perforationRegion")),
    }


def _region_dict(value: object) -> dict[str, int] | None:
    if not isinstance(value, dict):
        return None
    try:
        left = int(value["left"])
        top = int(value["top"])
        right = int(value["right"])
        bottom = int(value["bottom"])
    except (KeyError, TypeError, ValueError):
        return None
    if isinstance(value["left"], bool):
        return None
    if left > right:
        left, right = right, left
    if top > bottom:
        top, bottom = bottom, top
    if right - left < 4 or bottom - top < 4:
        return None
    return {"left": left, "top": top, "right": right, "bottom": bottom}


def _clip_region(
    value: object,
    width: int,
    height: int,
) -> tuple[int, int, int, int] | None:
    """Return left, top, right, bottom inside the image, or nothing."""
    parsed = _region_dict(value)
    if parsed is None or width < 8 or height < 8:
        return None
    left = max(0, min(width - 1, parsed["left"]))
    right = max(0, min(width, parsed["right"]))
    top = max(0, min(height - 1, parsed["top"]))
    bottom = max(0, min(height, parsed["bottom"]))
    if left > right:
        left, right = right, left
    if top > bottom:
        top, bottom = bottom, top
    if right - left < 4 or bottom - top < 4:
        return None
    return left, top, right, bottom


def _optional_top_line(value: object) -> int | None:
    if value is None or value == "":
        return None
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        raise ScanError("Een range heeft een ongeldige bovenrand.")
    return value


def _copy_summary(summary: ScanSummary) -> ScanSummary:
    return ScanSummary(
        start_frames=summary.start_frames,
        moved=summary.moved,
        kept=summary.kept,
        unreadable=summary.unreadable,
        outside=summary.outside,
        move_failed=summary.move_failed,
        cancelled=summary.cancelled,
        destination=summary.destination,
        decisions=list(summary.decisions),
    )


def _combine(base: ScanSummary, extra: ScanSummary) -> ScanSummary:
    return ScanSummary(
        start_frames=base.start_frames + extra.start_frames,
        moved=base.moved + extra.moved,
        kept=base.kept + extra.kept,
        unreadable=base.unreadable + extra.unreadable,
        outside=base.outside + extra.outside,
        move_failed=base.move_failed + extra.move_failed,
        cancelled=base.cancelled or extra.cancelled,
        destination=extra.destination or base.destination,
        decisions=[*base.decisions, *extra.decisions],
    )


def _find_reference(frames: Sequence[Path], reference_name: str) -> Path:
    for path in frames:
        if path.name == reference_name:
            return path
    raise ScanError(
        f"Het referentieframe '{reference_name}' staat niet meer in de map. "
        "Open de map opnieuw."
    )


def clean_prefix(value: object, default: str = "Frame") -> str:
    """A file-name prefix. An empty value uses the default."""
    if value is None or value == "":
        return default
    if not isinstance(value, str):
        raise ScanError("Het voorvoegsel is ongeldig.")
    prefix = value.strip()
    if not prefix:
        return default
    if len(prefix) > 40:
        raise ScanError("Het voorvoegsel is te lang.")
    if prefix.endswith(".") or prefix.endswith(" "):
        raise ScanError("Het voorvoegsel mag niet op een punt of spatie eindigen.")
    forbidden = set('<>:"/\\|?*')
    if any(ord(char) < 32 or char in forbidden for char in prefix):
        raise ScanError("Het voorvoegsel mag geen tekens bevatten die in een bestandsnaam niet mogen.")
    return prefix


def rename_frames(folder: Path, prefix: str = "Frame") -> "RenameSummary":
    """Renumber the frames that remain in the source folder.

    This is a separate step. Scanning and restoring never call it, because
    frames that were moved by mistake still have to come back first. The
    order stays the current order. Each file keeps its own extension.
    """
    source = folder.expanduser().resolve()
    if not source.is_dir():
        raise ScanError(f"Bronmap bestaat niet: {folder}")
    stem = clean_prefix(prefix)
    frames = list_frames(source)
    if not frames:
        raise ScanError("Er staan geen frames in de bronmap.")
    width = max(4, len(str(len(frames))))
    plan = [
        (path, f"{stem}{index:0{width}d}{path.suffix}")
        for index, path in enumerate(frames, start=1)
    ]
    names = [(path.name, target) for path, target in plan]
    if all(old == new for old, new in names):
        return RenameSummary(renamed=0, prefix=stem, names=names)
    seen: set[str] = set()
    for _path, target in plan:
        key = target.casefold()
        if key in seen:
            raise ScanError(f"{target} zou twee keer voorkomen.")
        seen.add(key)
    owned = {path.name.casefold() for path, _target in plan}
    for _path, target in plan:
        existing = source / target
        if existing.exists() and existing.name.casefold() not in owned:
            raise ScanError(f"{target} bestaat al en hoort niet bij deze reeks.")
    token = f".framepositie-rename-{os.getpid()}"
    originals: list[tuple[Path, Path]] = []
    finished: list[tuple[Path, Path]] = []
    try:
        temps: list[tuple[Path, str]] = []
        for index, (path, target) in enumerate(plan):
            temporary = source / f"{token}-{index}.framepositie-tmp"
            _rename_file(path, temporary)
            originals.append((temporary, path))
            temps.append((temporary, target))
        for temporary, target in temps:
            final = source / target
            _rename_file(temporary, final)
            finished.append((final, temporary))
    except OSError as error:
        for current, previous in reversed(finished):
            if current.exists() and not previous.exists():
                try:
                    _rename_file(current, previous)
                except OSError:
                    pass
        for current, previous in reversed(originals):
            if current.exists() and not previous.exists():
                try:
                    _rename_file(current, previous)
                except OSError:
                    pass
        raise ScanError(f"Hernoemen mislukt: {error}") from error
    return RenameSummary(renamed=len(names), prefix=stem, names=names)


def _rename_file(source: Path, target: Path) -> None:
    try:
        os.rename(source, target)
    except OSError:
        shutil.move(str(source), str(target))


@dataclass
class RenameSummary:
    renamed: int
    prefix: str
    names: list[tuple[str, str]] = field(default_factory=list)


@dataclass
class TransferSummary:
    moved: list[tuple[str, str]] = field(default_factory=list)
    missing: list[str] = field(default_factory=list)


def transfer_frames(origin: Path, target: Path, names: Sequence[str]) -> TransferSummary:
    """Move the named frames from one folder to the other.

    Either direction is allowed: from the kept frames to the rejected folder,
    or back. Only the chosen file names move. A name that is already taken in
    the target gets a numeric suffix, so nothing is overwritten.
    """
    source = origin.expanduser().resolve()
    if not source.is_dir():
        raise ScanError(f"Bronmap bestaat niet: {origin}")
    destination = assert_destination_ok(source, target)
    if isinstance(names, str) or not isinstance(names, Sequence) or not names:
        raise ScanError("Kies eerst een of meer frames.")
    summary = TransferSummary()
    for name in names:
        if (
            not isinstance(name, str)
            or not name
            or name in {".", ".."}
            or "/" in name
            or "\\" in name
        ):
            raise ScanError("Een framenaam is ongeldig.")
        path = (source / name).resolve()
        if path.parent != source or not path.is_file() or path.suffix.lower() not in FRAME_EXTENSIONS:
            summary.missing.append(name)
            continue
        landed = move_frame(path, destination)
        summary.moved.append((name, landed.name))
    if not summary.moved and summary.missing:
        raise ScanError("Geen van de gekozen frames staat nog in die map.")
    return summary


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


def restore_moved(source: Path, destination: Path) -> "RestoreSummary":
    """Move frames back from the destination and delete the report.

    Every frame file in the destination returns to the source under the same
    name. A file that is already in the source stays where it is. The report
    is removed so the same folder can be scanned again.
    """
    source_dir = source.expanduser().resolve()
    destination_dir = destination.expanduser().absolute()
    if not source_dir.is_dir():
        raise ScanError(f"Bronmap bestaat niet: {source}")
    if not destination_dir.is_dir():
        raise ScanError(f"Bestemmingsmap bestaat niet: {destination}")
    if destination_dir.resolve() == source_dir:
        raise ScanError("De bestemmingsmap mag niet dezelfde map zijn als de bronmap.")

    restored: list[str] = []
    blocked: list[str] = []
    for entry in sorted(destination_dir.iterdir(), key=natural_key):
        if not entry.is_file() or entry.suffix.lower() not in FRAME_EXTENSIONS:
            continue
        target = source_dir / entry.name
        if target.exists():
            blocked.append(entry.name)
            continue
        try:
            os.rename(entry, target)
        except OSError:
            shutil.move(str(entry), str(target))
        restored.append(entry.name)

    report = destination_dir / REPORT_NAME
    report_removed = False
    if report.is_file():
        report.unlink()
        report_removed = True
    if not restored and not blocked and not report_removed:
        raise ScanError("Er staan geen verplaatste frames of een rapport in de bestemmingsmap.")
    return RestoreSummary(
        restored=len(restored),
        blocked=len(blocked),
        report_removed=report_removed,
        names=restored,
    )


@dataclass
class RestoreSummary:
    restored: int
    blocked: int
    report_removed: bool
    names: list[str] = field(default_factory=list)


def _write_report(
    destination: Path,
    summary: ScanSummary,
    line_y: int,
    tolerance: int,
    search_radius: int,
    sensitivity: int = DEFAULT_SENSITIVITY,
    top_line_y: int | None = None,
    perforation_mode: str = "donker",
    perforation_region: tuple[int, int, int, int] | None = None,
) -> Path:
    lines = [
        f"Gevonden startframes: {summary.start_frames}",
        f"Verplaatste frames: {summary.moved}",
        f"Buiten tolerantie: {summary.outside}",
        f"Binnen tolerantie: {summary.kept}",
        f"Niet leesbaar: {summary.unreadable}",
        f"Verplaatsen mislukt: {summary.move_failed}",
        f"Referentielijn: {line_y} px",
    ]
    if top_line_y is not None:
        lines.append(f"Bovenrand: {top_line_y} px")
        lines.append(f"Framehoogte: {abs(line_y - top_line_y)} px")
        lines.append("Bij twijfel beslist de bovenrand.")
    lines.extend([
        f"Wegfilteren boven: {tolerance} px",
        f"Tolerantie: {tolerance} px",
        f"Zoekbereik: {search_radius} px",
        "De zoekafstand wordt verbreed tot de framelijn een top heeft.",
        "Wegfilteren gebeurt alleen boven de toegestane afwijking.",
        "Perforaties zijn de primaire meting.",
        f"Perforatie-achtergrond: {normalize_perforation_mode(perforation_mode)}",
        "Het gat is de positie van de heldere opening.",
    ])
    if perforation_region is not None:
        left, top, right, bottom = perforation_region
        lines.extend([
            f"Perforatiegebied: links {left} px, rechts {right} px, boven {top} px, onder {bottom} px",
            "Een perforatie binnen dat gebied blijft. Een perforatie daarbuiten gaat weg.",
        ])
    lines.extend([
        "De beeldovergang is de tweede meting.",
        "Een frame gaat weg wanneer gat en beeldovergang dezelfde sprong aangeven.",
        "Een gat telt alleen wanneer de openingen samen schuiven.",
        "Een gat dat verspringt terwijl de lijn blijft liggen, blijft.",
        "Een sprong van die lijn gaat weg, ook als het beeld binnen de pixelafwijking lijkt te blijven.",
        "Bovenrand en framelijn verplaatsen een frame alleen wanneer ze dezelfde sprong aangeven.",
        "Dezelfde verschuiving op drie opeenvolgende frames blijft liggen.",
        f"Gevoeligheid: {sensitivity}",
        "",
    ])
    for decision in summary.decisions:
        if decision.action == "keep":
            continue
        shift = "" if decision.shift is None else str(decision.shift)
        lines.append(f"{decision.action}\t{decision.name}\t{shift}\t{decision.detail}")
    report = destination / REPORT_NAME
    report.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return report


def _write_batch_report(destination: Path, summary: ScanSummary) -> Path:
    lines = [
        f"Gevonden startframes: {summary.start_frames}",
        f"Verplaatste frames: {summary.moved}",
        f"Buiten tolerantie: {summary.outside}",
        f"Binnen tolerantie: {summary.kept}",
        f"Niet leesbaar: {summary.unreadable}",
        f"Verplaatsen mislukt: {summary.move_failed}",
        "Elke range gebruikt zijn eigen instellingen.",
        "De zoekafstand wordt verbreed tot de framelijn een top heeft.",
        "Wegfilteren gebeurt alleen boven de toegestane afwijking.",
        "Perforaties zijn de primaire meting.",
        "De perforatie-achtergrond staat op de range.",
        "Het gat is de positie van de heldere opening.",
        "De beeldovergang is de tweede meting.",
        "Een frame gaat weg wanneer gat en beeldovergang dezelfde sprong aangeven.",
        "Een gat telt alleen wanneer de openingen samen schuiven.",
        "Een gat dat verspringt terwijl de lijn blijft liggen, blijft.",
        "Een sprong van die lijn gaat weg, ook als het beeld binnen de pixelafwijking lijkt te blijven.",
        "Bovenrand en framelijn verplaatsen een frame alleen wanneer ze dezelfde sprong aangeven.",
        "Dezelfde verschuiving op drie opeenvolgende frames blijft liggen.",
        "",
    ]
    current = None
    for decision in summary.decisions:
        if decision.range_label != current:
            current = decision.range_label
            lines.append(f"Range: {current}")
        if decision.action == "keep":
            continue
        shift = "" if decision.shift is None else str(decision.shift)
        lines.append(f"{decision.action}\t{decision.name}\t{shift}\t{decision.detail}")
    report = destination / REPORT_NAME
    report.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return report
