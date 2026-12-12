"""Tussenframes zijn een schatting van de beweging, geen nieuwe scan."""

from __future__ import annotations

import numpy as np

from framesnede.tween import frames_between


def test_one_step_between_black_and_white_is_gray():
    left = np.zeros((24, 32, 3), dtype=np.uint8)
    right = np.full((24, 32, 3), 255, dtype=np.uint8)
    made = frames_between(left, right, 1)
    assert len(made) == 1
    assert made[0].shape == left.shape
    assert 90 < float(made[0].mean()) < 165


def test_three_steps_move_from_the_left_toward_the_right():
    left = np.zeros((24, 32, 3), dtype=np.uint8)
    right = np.full((24, 32, 3), 255, dtype=np.uint8)
    made = frames_between(left, right, 3)
    means = [float(frame.mean()) for frame in made]
    assert means[0] < means[1] < means[2]


def test_a_different_size_is_refused():
    left = np.zeros((8, 8, 3), dtype=np.uint8)
    right = np.zeros((9, 8, 3), dtype=np.uint8)
    try:
        frames_between(left, right, 1)
    except ValueError as error:
        assert "afmeting" in str(error)
    else:
        raise AssertionError("verschillende maten moeten geweigerd worden")
