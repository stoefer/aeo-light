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


def default_template_half(height: int) -> int:
    """Half-height of the reference window, in rows."""
    if height <= 0:
        return 1
    return max(8, min(32, height // 10))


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
) -> tuple[int | None, float]:
    """Find how far the reference feature moved in the candidate profile.

    Returns ``(shift, correlation)``. ``shift`` is None when the template
    does not fit inside the candidate at any allowed offset. A positive
    shift means the feature sits lower than on the reference line.
    """
    if len(reference) == 0 or len(candidate) == 0:
        return None, 0.0

    height = len(reference)
    line_y = min(max(int(reference_y), 0), height - 1)
    half = default_template_half(height) if template_half is None else max(1, int(template_half))
    start = line_y - half
    end = line_y + half + 1
    if start < 0:
        end -= start
        start = 0
    if end > height:
        start -= end - height
        end = height
    start = max(0, start)
    if end - start < 3:
        return None, 0.0

    template = list(reference[start:end])
    radius = max(0, int(search_radius))
    best_shift: int | None = None
    best_correlation = -2.0
    for shift in range(-radius, radius + 1):
        candidate_start = start + shift
        candidate_end = end + shift
        if candidate_start < 0 or candidate_end > len(candidate):
            continue
        correlation = normalized_cross_correlation(
                template, candidate[candidate_start:candidate_end])
        if _prefer(shift, correlation, best_shift, best_correlation, tie_margin):
            best_shift = shift
            best_correlation = correlation

    if best_shift is None:
        return None, 0.0
    return best_shift, best_correlation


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
