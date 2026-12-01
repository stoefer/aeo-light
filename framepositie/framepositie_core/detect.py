"""Verticale registratie van filmframes tegen een horizontale referentielijn.

De lijn wijst een vast beeldkenmerk aan (meestal de framelijn). Van het
referentieframe wordt een smalle verticale handtekening rond die lijn
genomen. In elk ander frame zoekt dezelfde handtekening via genormaliseerde
kruiscorrelatie. De beste verschuiving is de afwijking in beeldrijen:
positief betekent dat het kenmerk lager in het beeld staat.
"""

from __future__ import annotations

from collections.abc import Sequence
import math


MIN_CORRELATION = 0.35
TIE_MARGIN = 0.01
DEFAULT_SENSITIVITY = 50
PERFORATION_MODES = ("donker", "grijs", "transparant")
PERFORATION_PRESETS = {
    "donker": {
        "tolerance": 50,
        "sensitivity": 55,
        "hint": "Zwarte film. De gaten zijn helder in een donkere rand.",
    },
    "grijs": {
        "tolerance": 60,
        "sensitivity": 40,
        "hint": "Grijze film. De gaten liggen boven een gemiddelde grijswaarde.",
    },
    "transparant": {
        "tolerance": 80,
        "sensitivity": 30,
        "hint": "Heldere rand. De gaten liggen in het transparante deel.",
    },
}
PERF_MIN_CORRELATION = 0.72
PERF_SAMPLE = 4
HOLE_REACH = 320
HOLE_MATCH_SLACK = 12
HOLE_SPLINTER = 80
HOLE_SPLINTER_GAP = 56


def default_template_half(height: int) -> int:
    """Half-height of the reference window, in rows."""
    if height <= 0:
        return 1
    return max(8, min(32, height // 10))


def normalize_perforation_mode(mode: str | None) -> str:
    """Return a known perforation background, or the dark-film default."""
    if mode in PERFORATION_MODES:
        return str(mode)
    return "donker"


def clamp_sensitivity(sensitivity: int) -> int:
    """0 is weinig contrast, 100 is hoog contrast."""
    return min(100, max(0, int(sensitivity)))


def min_correlation_for(sensitivity: int = DEFAULT_SENSITIVITY) -> float:
    """Acceptance floor. Faint frames may match more loosely than sharp ones."""
    level = clamp_sensitivity(sensitivity) / 100
    return 0.15 + level * 0.40


def prepare_profile(profile: Sequence[float], sensitivity: int = DEFAULT_SENSITIVITY) -> list[float]:
    """Shape a row profile for the chosen contrast.

    The middle setting leaves the profile unchanged. Toward weinig contrast,
    a percentile stretch lifts a faint step out of a crushed range. Toward
    hoog contrast, the profile becomes edge strength so only a sharp feature
    remains.
    """
    samples = [float(value) for value in profile]
    level = clamp_sensitivity(sensitivity) / 100
    if not samples or abs(level - 0.5) < 1e-9:
        return samples
    if level < 0.5:
        amount = (0.5 - level) / 0.5
        lifted = _stretch_faint(samples)
        return [
            (1.0 - amount) * value + amount * shaped
            for value, shaped in zip(samples, lifted)
        ]
    amount = (level - 0.5) / 0.5
    edges = _edge_strength(samples)
    return [
        (1.0 - amount) * value + amount * shaped
        for value, shaped in zip(samples, edges)
    ]


def _stretch_faint(samples: list[float]) -> list[float]:
    ordered = sorted(samples)
    last = len(ordered) - 1
    low = ordered[int(round(0.05 * last))]
    high = ordered[int(round(0.95 * last))]
    span = high - low
    if span < 1e-8:
        return list(samples)
    return [min(1.0, max(0.0, (value - low) / span)) for value in samples]


def _edge_strength(samples: list[float]) -> list[float]:
    if len(samples) < 2:
        return [0.0 for _ in samples]
    edges: list[float] = []
    for index, value in enumerate(samples):
        previous = samples[index - 1] if index else value
        following = samples[index + 1] if index + 1 < len(samples) else value
        edges.append(abs(value - previous) * 0.5 + abs(following - value) * 0.5)
    peak = max(edges)
    if peak < 1e-8:
        return edges
    return [value / peak for value in edges]


def clamp_search_radius(search_radius: int, tolerance: int, height: int) -> int:
    radius = max(int(search_radius), max(int(tolerance), 0))
    limit = max(0, int(height) - 1)
    return min(radius, limit)


def normalized_cross_correlation(left: Sequence[float], right: Sequence[float]) -> float:
    count = len(left)
    if count == 0 or len(right) != count:
        return 0.0
    mean_left = sum(left) / count
    mean_right = sum(right) / count
    numerator = 0.0
    energy_left = 0.0
    energy_right = 0.0
    for sample_left, sample_right in zip(left, right):
        delta_left = sample_left - mean_left
        delta_right = sample_right - mean_right
        numerator += delta_left * delta_right
        energy_left += delta_left * delta_left
        energy_right += delta_right * delta_right
    if energy_left < 1e-8 or energy_right < 1e-8:
        return 0.0
    return numerator / math.sqrt(energy_left * energy_right)


def match_vertical_shift(
        reference: Sequence[float],
        candidate: Sequence[float],
        reference_y: int,
        search_radius: int,
        template_half: int | None = None,
        tie_margin: float = TIE_MARGIN,
        sensitivity: int = DEFAULT_SENSITIVITY,
        follow: bool = True,
) -> tuple[int | None, float, bool]:
    """Find how far the reference feature moved in the candidate profile.

    Returns ``(shift, correlation, on_edge)``. ``shift`` is None when the
    template does not fit. A positive shift means the feature sits lower
    than on the reference line. The window follows the band under the line
    (the frame line, or a bright spike). If the best match sits on the
    search boundary, the search continues outward until the peak is passed,
    so the reported shift is the real one.
    """
    if len(reference) == 0 or len(candidate) == 0:
        return None, 0.0, False

    height = len(reference)
    line_y = min(max(int(reference_y), 0), height - 1)
    start, end = _template_bounds(reference, line_y, template_half)
    if end - start < 3:
        return None, 0.0, False
    if clamp_sensitivity(sensitivity) != DEFAULT_SENSITIVITY:
        reference = prepare_profile(reference, sensitivity)
        candidate = prepare_profile(candidate, sensitivity)

    template = list(reference[start:end])
    radius = max(0, int(search_radius))
    best_shift, best_correlation, on_edge = _best_shift(
        template, candidate, start, end, -radius, radius, tie_margin
    )
    if best_shift is None:
        return None, 0.0, False
    # A weak peak inside a short search is often the wrong edge. Look further
    # for the frame line, but keep a strong peak so a second frame line in
    # the same scan does not take over.
    reach = min(len(candidate) - 1, max(radius, len(reference) // 3))
    if follow and reach > radius and (on_edge or best_correlation < 0.85):
        wide_shift, wide_correlation, wide_edge = _best_shift(
            template, candidate, start, end, -reach, reach, tie_margin
        )
        if wide_shift is not None and _prefer(
            wide_shift, wide_correlation, best_shift, best_correlation, tie_margin
        ):
            best_shift, best_correlation, on_edge = wide_shift, wide_correlation, wide_edge
    if follow and on_edge:
        best_shift, best_correlation, on_edge = _follow_past_edge(
            template,
            candidate,
            start,
            end,
            best_shift,
            best_correlation,
            radius,
            tie_margin,
        )
    return best_shift, best_correlation, on_edge


def _template_bounds(
        profile: Sequence[float],
        line_y: int,
        template_half: int | None,
) -> tuple[int, int]:
    height = len(profile)
    if template_half is not None:
        half = max(1, int(template_half))
        start = line_y - half
        end = line_y + half + 1
        if start < 0:
            end -= start
            start = 0
        if end > height:
            start -= end - height
            end = height
        return max(0, start), min(height, end)
    return _feature_bounds(profile, line_y)


def _feature_bounds(profile: Sequence[float], line_y: int) -> tuple[int, int]:
    """Cover the dark or bright band that contains the reference line.

    A frame line is a wide dark band. Taking that whole band, plus its
    edges, keeps the match on the line instead of on a horizon in the picture.
    """
    height = len(profile)
    line = min(max(int(line_y), 0), height - 1)
    context = max(24, height // 8)
    low = max(0, line - context)
    high = min(height, line + context + 1)
    window = sorted(profile[low:high])
    median = window[len(window) // 2]
    value = float(profile[line])
    if abs(value - median) < 0.04:
        return _edge_bounds(profile, line)
    dark = value < median
    midpoint = (value + median) / 2.0
    start = line
    while start > 0 and _same_side(float(profile[start - 1]), midpoint, dark):
        start -= 1
    end = line + 1
    while end < height and _same_side(float(profile[end]), midpoint, dark):
        end += 1
    margin = max(6, (end - start) // 4)
    return max(0, start - margin), min(height, end + margin)


def _same_side(value: float, midpoint: float, dark: bool) -> bool:
    return value < midpoint if dark else value > midpoint


def _edge_bounds(profile: Sequence[float], line: int) -> tuple[int, int]:
    height = len(profile)
    best = line
    best_score = -1.0
    span = 12
    first = max(1, line - span)
    last = min(height - 1, line + span)
    for index in range(first, last + 1):
        score = abs(float(profile[index]) - float(profile[index - 1]))
        if score > best_score:
            best_score = score
            best = index
    return max(0, min(line, best) - 8), min(height, max(line, best) + 9)


def _correlation_at(
        template: Sequence[float],
        candidate: Sequence[float],
        start: int,
        shift: int,
) -> float | None:
    candidate_start = start + shift
    candidate_end = candidate_start + len(template)
    if candidate_start < 0 or candidate_end > len(candidate):
        return None
    return normalized_cross_correlation(template, candidate[candidate_start:candidate_end])


def _best_shift(
        template: Sequence[float],
        candidate: Sequence[float],
        start: int,
        end: int,
        low: int,
        high: int,
        tie_margin: float,
) -> tuple[int | None, float, bool]:
    del end
    best_shift: int | None = None
    best_correlation = -2.0
    lowest: int | None = None
    highest: int | None = None
    for shift in range(low, high + 1):
        correlation = _correlation_at(template, candidate, start, shift)
        if correlation is None:
            continue
        lowest = shift if lowest is None else min(lowest, shift)
        highest = shift if highest is None else max(highest, shift)
        if _prefer(shift, correlation, best_shift, best_correlation, tie_margin):
            best_shift = shift
            best_correlation = correlation
    if best_shift is None:
        return None, 0.0, False
    on_edge = lowest is not None and highest is not None and lowest != highest and (
        best_shift == lowest or best_shift == highest
    )
    return best_shift, best_correlation, on_edge


def _follow_past_edge(
        template: Sequence[float],
        candidate: Sequence[float],
        start: int,
        end: int,
        edge_shift: int,
        edge_correlation: float,
        search_radius: int,
        tie_margin: float,
) -> tuple[int, float, bool]:
    """Walk outward from a search-boundary peak until the correlation falls.

    The next frame line is left alone: the walk stops at the first real peak
    and never further than a third of the image.
    """
    del end
    direction = 1 if edge_shift > 0 else -1
    limit = max(abs(edge_shift), min(len(candidate) - 1, max(search_radius * 4, len(candidate) // 3)))
    best_shift = edge_shift
    best_correlation = edge_correlation
    falling = 0
    shift = edge_shift
    while abs(shift) < limit:
        shift += direction
        correlation = _correlation_at(template, candidate, start, shift)
        if correlation is None:
            break
        if correlation > best_correlation + tie_margin:
            best_shift = shift
            best_correlation = correlation
            falling = 0
            continue
        if correlation < best_correlation - 0.01:
            falling += 1
            if falling >= 4:
                break
            continue
        falling = 0
    on_edge = abs(best_shift) >= limit
    return best_shift, best_correlation, on_edge


def _prefer(
        shift: int,
        correlation: float,
        best_shift: int | None,
        best_correlation: float,
        tie_margin: float,
) -> bool:
    if best_shift is None:
        return True
    if correlation > best_correlation + tie_margin:
        return True
    if abs(correlation - best_correlation) <= tie_margin and abs(shift) < abs(best_shift):
        return True
    return False


def _box_downsample(profile: Sequence[float], factor: int) -> list[float]:
    count = len(profile) // factor
    return [
        sum(profile[index * factor:(index + 1) * factor]) / factor
        for index in range(count)
    ]


def match_perforation_shift(
        reference: Sequence[float] | None,
        candidate: Sequence[float] | None,
        search_radius: int,
) -> tuple[int | None, float]:
    """Shift of the sprocket holes, in full-resolution rows.

    The holes are reduced before the search. A clear match is exact enough
    for the pixel allowance and stays clear of the next hole in the strip.
    """
    if not reference or not candidate:
        return None, 0.0
    factor = PERF_SAMPLE
    if len(reference) < factor * 16 or len(candidate) < factor * 16:
        return None, 0.0
    reduced_reference = _box_downsample(reference, factor)
    reduced_candidate = _box_downsample(candidate, factor)
    peak = max(range(len(reduced_reference)), key=reduced_reference.__getitem__)
    radius = max(8, int(search_radius) // factor)
    shift, correlation, on_edge = match_vertical_shift(
        reduced_reference,
        reduced_candidate,
        peak,
        radius,
        follow=True,
    )
    if shift is None:
        return None, 0.0
    full_shift = int(shift) * factor
    parked = on_edge and abs(full_shift) >= max(0, int(search_radius) - factor)
    if correlation < PERF_MIN_CORRELATION or parked:
        return None, correlation
    refined = _refine_shift(reference, candidate, full_shift, factor)
    return refined, correlation


def opening_against_region(
    centers: Sequence[int],
    top: int,
    bottom: int,
) -> tuple[bool, int | None]:
    """Whether a sprocket opening sits inside the vertical part of the region.

    Inside, the shift is the offset from the middle of the region. Outside,
    it is the signed distance past the nearest edge. Negative means the
    opening sits higher than the region.
    """
    low, high = (int(top), int(bottom)) if int(top) <= int(bottom) else (int(bottom), int(top))
    rows = [int(center) for center in centers]
    inside = [row for row in rows if low <= row <= high]
    if inside:
        middle = (low + high) // 2
        nearest = min(inside, key=lambda row: (abs(row - middle), row))
        return True, nearest - middle
    if not rows:
        return False, None
    nearest = min(rows, key=lambda row: (min(abs(row - low), abs(row - high)), row))
    if nearest < low:
        return False, nearest - low
    return False, nearest - high


def hole_centers(profile: Sequence[float], background: str = "donker") -> list[int]:
    """Row of each bright sprocket opening in a perforation profile.

    The center is the brightness-weighted middle of the opening. A speck
    narrower than six rows is left out, and a one-pixel gap does not split
    one hole into two. A short bright splinter beside a tall opening is part
    of that opening: the rebate inside a 16mm hole is not evenly bright.
    """
    samples = [float(value) for value in profile]
    count = len(samples)
    if count < 16:
        return []
    median = sorted(samples)[count // 2]
    kind = normalize_perforation_mode(background)
    if kind == "grijs":
        threshold = max(0.30, median + 0.14)
    elif kind == "transparant":
        threshold = max(0.42, median + 0.10)
    else:
        threshold = max(0.35, median + 0.18)
    runs: list[tuple[int, int]] = []
    start: int | None = None
    for index, value in enumerate(samples):
        if value >= threshold:
            if start is None:
                start = index
        elif start is not None:
            runs.append((start, index))
            start = None
    if start is not None:
        runs.append((start, count))
    merged: list[tuple[int, int]] = []
    for run_start, run_end in runs:
        if merged and run_start - merged[-1][1] <= 2:
            merged[-1] = (merged[-1][0], run_end)
        else:
            merged.append((run_start, run_end))
    merged = _join_close_runs(merged)
    merged = _absorb_splinters(merged)
    centers: list[int] = []
    for run_start, run_end in merged:
        if run_end - run_start < 6:
            continue
        centers.append(_weighted_center(samples, run_start, run_end))
    return centers


def _join_close_runs(runs: list[tuple[int, int]]) -> list[tuple[int, int]]:
    """Join two substantial bright parts when only a short gap separates them."""
    if not runs:
        return []
    joined = [runs[0]]
    for start, end in runs[1:]:
        previous_start, previous_end = joined[-1]
        close = (
            end - start >= 40
            and previous_end - previous_start >= 40
            and start - previous_end <= 40
        )
        if close:
            joined[-1] = (previous_start, end)
        else:
            joined.append((start, end))
    return joined


def _absorb_splinters(runs: list[tuple[int, int]]) -> list[tuple[int, int]]:
    """Fold a short bright fragment into the tall opening next to it."""
    pending = list(runs)
    changed = True
    while changed and len(pending) > 1:
        changed = False
        for index, (start, end) in enumerate(pending):
            if end - start >= HOLE_SPLINTER:
                continue
            host: int | None = None
            host_gap = HOLE_SPLINTER_GAP + 1
            if index > 0:
                prev_start, prev_end = pending[index - 1]
                gap = start - prev_end
                if prev_end - prev_start >= HOLE_SPLINTER and gap <= HOLE_SPLINTER_GAP:
                    host = index - 1
                    host_gap = gap
            if index + 1 < len(pending):
                next_start, next_end = pending[index + 1]
                gap = next_start - end
                if next_end - next_start >= HOLE_SPLINTER and gap <= HOLE_SPLINTER_GAP and gap < host_gap:
                    host = index + 1
            if host is None:
                continue
            left, right = sorted((index, host))
            pending = (
                pending[:left]
                + [(pending[left][0], pending[right][1])]
                + pending[right + 1:]
            )
            changed = True
            break
    return pending


def _weighted_center(samples: Sequence[float], start: int, end: int) -> int:
    total = 0.0
    weight = 0.0
    for index in range(start, end):
        value = float(samples[index])
        total += index * value
        weight += value
    if weight <= 0.0:
        return (start + end - 1) // 2
    return int(round(total / weight))


def match_hole_positions(
        reference: Sequence[float] | None,
        candidate: Sequence[float] | None,
        line_y: int,
        reach: int = HOLE_REACH,
        background: str = "donker",
) -> tuple[int | None, float]:
    """Shift of the sprocket opening nearest the reference line.

    Each hole is a position, not a sliding copy of the whole strip. The
    shift that lines up the most openings wins. When the strip shows two
    openings, both have to move by that same shift: one opening on its own
    is a bright patch inside the hole, not a jump. A patch outside the
    reach cannot become the match.
    """
    if not reference or not candidate:
        return None, 0.0
    ref = hole_centers(reference, background)
    cand = hole_centers(candidate, background)
    if not ref or not cand:
        return None, 0.0
    anchor = min(ref, key=lambda row: (abs(row - int(line_y)), row))
    limit = max(80, int(reach))
    shifts = {0}
    for center in cand:
        shift = int(center) - int(anchor)
        if abs(shift) <= limit:
            shifts.add(shift)

    def ranked(shift: int) -> tuple[int, int, int]:
        matched = 0
        error = 0
        for row in ref:
            target = row + shift
            nearest = min(cand, key=lambda other: abs(other - target))
            delta = abs(int(nearest) - int(target))
            if delta <= HOLE_MATCH_SLACK:
                matched += 1
                error += delta
        return matched, -abs(int(shift)), -error

    best_shift = max(shifts, key=ranked)
    matched, _prefer_small, _prefer_tight = ranked(best_shift)
    if matched < 1 or matched * 2 < len(ref):
        return None, 0.0
    if len(ref) >= 2 and matched < 2:
        return None, 0.0
    deltas = []
    for row in ref:
        target = row + best_shift
        nearest = min(cand, key=lambda other: abs(other - target))
        if abs(int(nearest) - int(target)) <= HOLE_MATCH_SLACK:
            deltas.append(int(nearest) - int(row))
    deltas.sort()
    refined = deltas[len(deltas) // 2]
    return int(refined), matched / len(ref)


def _refine_shift(
        reference: Sequence[float],
        candidate: Sequence[float],
        coarse: int,
        factor: int,
) -> int:
    """Check the rows around a coarse perforation shift and keep the best one."""
    peak = max(range(len(reference)), key=reference.__getitem__)
    half = max(6, factor * 4)
    start = max(0, peak - half)
    end = min(len(reference), peak + half + 1)
    template = list(reference[start:end])
    best_shift = coarse
    best_correlation = -2.0
    for shift in range(coarse - factor, coarse + factor + 1):
        correlation = _correlation_at(template, candidate, start, shift)
        if correlation is None:
            continue
        if correlation > best_correlation:
            best_correlation = correlation
            best_shift = shift
    return best_shift


def _dark_bar(profile: Sequence[float], center: int, radius: int) -> tuple[int | None, float]:
    """Row of the thin dark frame bar in the window, and how deep it is.

    The bar is a dip with picture on both sides. A wide dark coat scores
    low, because the shoulders a short distance away are still dark. The
    depth is measured against those shoulders, not against the whole window,
    so a bright reference and a darker scan can still be compared.
    """
    height = len(profile)
    half = 40
    if height < half * 2 + 4:
        return None, 0.0
    inner = max(8, half // 3)
    start = max(half, int(center) - int(radius))
    end = min(height - half, int(center) + int(radius) + 1)
    if end - start < 8:
        return None, 0.0
    best_row: int | None = None
    best_score = 0.0
    for row in range(start, end):
        value = float(profile[row])
        if value > float(profile[row - 1]) or value > float(profile[row + 1]):
            continue
        above = max(float(sample) for sample in profile[row - half: row - inner])
        below = max(float(sample) for sample in profile[row + inner: row + half + 1])
        score = min(above, below) - value
        if score > best_score:
            best_score = score
            best_row = row
    if best_row is None or best_score < 0.05:
        return None, 0.0
    return best_row, best_score


def frame_bar_usable(profile: Sequence[float]) -> bool:
    """True when the picture can hold a real frame line.

    A black title card is dark except for one short caption. The gap between
    those lines looks like a frame bar and moves with the lettering. A real
    frame line has picture across a large part of the height.
    """
    samples = [float(value) for value in profile]
    count = len(samples)
    if count < 32:
        return False
    bright = [index for index, value in enumerate(samples) if value >= 0.08]
    if len(bright) < count * 0.12:
        return False
    span = bright[-1] - bright[0] + 1
    return span >= count * 0.30


def match_frame_bar(
        reference: Sequence[float],
        candidate: Sequence[float],
        line_y: int,
        search_radius: int,
) -> int | None:
    """How far the dark bar between two frames moved.

    This is the beeldovergang. It is independent of the picture above it,
    so a scene change does not move it and a bad scan does. The reference
    search is wide enough that the line may sit a little below the bar.
    A shallower dip on a darker scan still counts: rejecting it when the
    reference picture was brighter kept upward jumps of about 150 px.
    """
    reach = max(int(search_radius), 240)
    reference_row, _reference_score = _dark_bar(reference, line_y, 240)
    if reference_row is None:
        return None
    candidate_row, _candidate_score = _dark_bar(candidate, line_y, reach)
    if candidate_row is None:
        return None
    return int(candidate_row) - int(reference_row)


def resolve_shift(
        bottom_shift: int | None,
        top_shift: int | None,
        tolerance: int,
) -> tuple[int | None, str]:
    """Pick the shift that decides, and which line it came from.

    The frame line and the top edge normally move together. A frame line
    inside the allowance is kept: a scene change can move the top edge
    without moving the film. A small disagreement still lets the top edge
    decide. Opposite directions, or a gap larger than both the allowance
    and 120 px, are two different picture locks, so neither moves the frame.
    """
    if top_shift is None:
        return bottom_shift, "framelijn"
    if bottom_shift is None:
        return int(top_shift), "bovenrand"
    allowance = int(tolerance)
    bottom = int(bottom_shift)
    top = int(top_shift)
    bottom_out = abs(bottom) > allowance
    if not bottom_out:
        return bottom, "framelijn"
    top_out = abs(top) > allowance
    gap = abs(bottom - top)
    if top_out and (bottom * top < 0 or gap > max(allowance * 2, 120)):
        return 0, "oneens"
    if top_out != bottom_out or gap > allowance:
        return top, "bovenrand"
    return bottom, "framelijn"


def classify_shift(
        shift: int | None,
        correlation: float,
        tolerance: int,
        min_correlation: float = MIN_CORRELATION,
) -> str:
    """Return ``keep``, ``move`` or ``unreadable``.

    A deviation equal to the tolerance stays. Only frames strictly outside
    the tolerance, or without a credible match, are moved.
    """
    if shift is None:
        return "unreadable"
    if correlation < min_correlation or abs(int(shift)) > int(tolerance):
        return "move"
    return "keep"
