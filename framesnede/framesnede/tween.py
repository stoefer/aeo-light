"""Schat frames tussen twee buren. Dit is een benadering, geen nieuwe scan."""

from __future__ import annotations

import cv2
import numpy as np

_FLOW_SIDE = 720


def frames_between(left: np.ndarray, right: np.ndarray, count: int) -> list[np.ndarray]:
    """Geef `count` beelden strikt tussen left en right. Beide zijn RGB uint8."""

    if count < 1 or count > 8:
        raise ValueError("Kies 1 tot 8 tussenframes.")
    if left.ndim != 3 or left.shape[-1] != 3 or left.shape != right.shape:
        raise ValueError("De twee frames hebben niet dezelfde afmeting.")
    if left.dtype != np.uint8 or right.dtype != np.uint8:
        raise ValueError("De twee frames moeten gewone beelden zijn.")
    flow_forward = _flow(left, right)
    flow_back = _flow(right, left)
    height, width = left.shape[:2]
    grid_x, grid_y = np.meshgrid(np.arange(width, dtype=np.float32), np.arange(height, dtype=np.float32))
    made: list[np.ndarray] = []
    for step in range(1, count + 1):
        portion = step / (count + 1)
        from_left = cv2.remap(
            left,
            grid_x + flow_forward[..., 0] * portion,
            grid_y + flow_forward[..., 1] * portion,
            cv2.INTER_LINEAR,
            borderMode=cv2.BORDER_REPLICATE,
        )
        from_right = cv2.remap(
            right,
            grid_x + flow_back[..., 0] * (1 - portion),
            grid_y + flow_back[..., 1] * (1 - portion),
            cv2.INTER_LINEAR,
            borderMode=cv2.BORDER_REPLICATE,
        )
        blended = from_left.astype(np.float32) * (1 - portion) + from_right.astype(np.float32) * portion
        made.append(np.clip(blended, 0, 255).astype(np.uint8))
    return made


def _flow(origin: np.ndarray, target: np.ndarray) -> np.ndarray:
    height, width = origin.shape[:2]
    scale = min(1.0, _FLOW_SIDE / max(height, width))
    small_w = max(16, int(round(width * scale)))
    small_h = max(16, int(round(height * scale)))
    origin_gray = cv2.cvtColor(origin, cv2.COLOR_RGB2GRAY)
    target_gray = cv2.cvtColor(target, cv2.COLOR_RGB2GRAY)
    origin_small = cv2.resize(origin_gray, (small_w, small_h), interpolation=cv2.INTER_AREA)
    target_small = cv2.resize(target_gray, (small_w, small_h), interpolation=cv2.INTER_AREA)
    flow = cv2.calcOpticalFlowFarneback(
        origin_small, target_small, None, 0.5, 3, 21, 3, 5, 1.2, 0
    )
    flow = cv2.resize(flow, (width, height), interpolation=cv2.INTER_LINEAR)
    flow = flow.astype(np.float32)
    flow[..., 0] *= width / small_w
    flow[..., 1] *= height / small_h
    return flow
