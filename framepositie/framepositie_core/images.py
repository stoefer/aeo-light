"""Laad een filmframe en maak er een verticaal helderheidsprofiel van.

JPG, PNG, TIFF, BMP, WEBP en TGA lopen via Pillow. DPX (8-bit, 16-bit en
10-bit RGB) wordt zelf gelezen, rij voor rij, zodat een map met duizenden
scans niet telkens een volledig beeld in het geheugen hoeft te houden.
"""

from __future__ import annotations

from collections.abc import Sequence
from dataclasses import dataclass
import math
import struct
from pathlib import Path

from PIL import Image, ImageOps

from framepositie_core.detect import normalize_perforation_mode


Image.MAX_IMAGE_PIXELS = 500_000_000

STILL_EXTENSIONS = {".jpg", ".jpeg", ".png", ".tif", ".tiff", ".bmp", ".webp", ".tga"}
DPX_EXTENSION = ".dpx"
FRAME_EXTENSIONS = STILL_EXTENSIONS | {DPX_EXTENSION}

PROFILE_COLUMNS = 96
_BOTTOM_UP = {2, 3}


@dataclass(frozen=True)
class FrameData:
    width: int
    height: int
    profile: list[float]
    perforations: list[float] | None = None


@dataclass(frozen=True)
class DpxInfo:
    endian: str
    offset: int
    width: int
    height: int
    orientation: int
    descriptor: int
    bit_size: int
    packing: int
    encoding: int
    components: int


def load_profile(
    path: Path,
    sample_columns: int = PROFILE_COLUMNS,
    perforation_mode: str = "donker",
    perforation_span: tuple[int, int] | None = None,
) -> FrameData:
    suffix = path.suffix.lower()
    mode = normalize_perforation_mode(perforation_mode)
    if suffix == DPX_EXTENSION:
        return _load_dpx_profile(path, sample_columns, mode, perforation_span)
    if suffix not in STILL_EXTENSIONS:
        raise ValueError(f"Bestandstype niet ondersteund: {path.name}")
    with Image.open(path) as image:
        image = ImageOps.exif_transpose(image)
        image.load()
        gray = image.convert("L")
        return FrameData(
            gray.width,
            gray.height,
            _profile_from_luma(gray, sample_columns),
            _perforation_profile(gray, mode, perforation_span),
        )


def frame_thumbnail(path: Path, width: int) -> Image.Image:
    """A fixed-width preview. The height follows the frame's own aspect ratio."""
    width = int(width)
    if width < 64 or width > 512:
        raise ValueError("De thumbnailgrootte loopt van 64 tot 512 px.")
    image, original_width, original_height = preview_image(path, max_edge=width)
    if original_width < 1 or original_height < 1:
        raise ValueError("Het frame heeft geen afmeting.")
    height = max(1, round(width * original_height / original_width))
    if image.size != (width, height):
        image = image.resize((width, height), Image.Resampling.LANCZOS)
    return image.convert("RGB")


def preview_image(path: Path, max_edge: int = 1400) -> tuple[Image.Image, int, int]:
    """Return a preview image plus the original width and height."""
    suffix = path.suffix.lower()
    if suffix == DPX_EXTENSION:
        return _dpx_preview(path, max_edge)
    if suffix not in STILL_EXTENSIONS:
        raise ValueError(f"Bestandstype niet ondersteund: {path.name}")
    with Image.open(path) as image:
        image = ImageOps.exif_transpose(image)
        image.load()
        original_width, original_height = image.size
        preview = image.convert("RGB")
        preview.thumbnail((max_edge, max_edge), Image.Resampling.LANCZOS)
        return preview.copy(), original_width, original_height


def _profile_columns(width: int, sample_columns: int) -> list[int]:
    """Columns through the picture, leaving the perforation bands out.

    Sprocket holes sit on the left and right and barely move. Counting them
    in the profile pulls the measurement toward zero and hides a real shift
    of the frame line.
    """
    if width <= 1:
        return [0]
    margin = max(0, int(width * 0.22))
    if width - 2 * margin < 8:
        margin = 0
    start = margin
    end = max(start + 1, width - margin)
    step = max(1, (end - start) // max(1, sample_columns))
    columns = list(range(start, end, step))
    return columns or [width // 2]


def _largest_bands(columns: list[int], gap: int, minimum: int) -> list[int]:
    """Keep runs of neighbouring columns and drop stray pixels."""
    if not columns:
        return []
    groups: list[list[int]] = [[columns[0]]]
    for column in columns[1:]:
        if column - groups[-1][-1] <= gap:
            groups[-1].append(column)
        else:
            groups.append([column])
    kept: list[int] = []
    for group in groups:
        if len(group) >= minimum:
            kept.extend(group)
    return kept


def _column_is_hole(samples: Sequence[int], mode: str) -> bool:
    """True when this edge column is a sprocket strip for the chosen background.

    Donker: bright openings in black film. Grijs: openings above a mid-gray
    base. Transparant: openings in a clear rebate, and also the darker hole
    column that sits just inside that rebate.
    """
    count = len(samples)
    if count < 8:
        return False
    kind = normalize_perforation_mode(mode)
    if kind == "grijs":
        median = sorted(samples)[count // 2]
        if not 70 <= median <= 175:
            return False
        bright = sum(1 for value in samples if value > median + 36)
        return 0.03 < bright / count < 0.40
    if kind == "transparant":
        dark_black = sum(1 for value in samples if value < 80)
        bright_hole = sum(1 for value in samples if value > 140)
        classic = dark_black / count > 0.45 and 0.03 < bright_hole / count < 0.55
        median = sorted(samples)[count // 2]
        peaks = sum(1 for value in samples if value > max(175, median + 20))
        clear_peaks = median >= 150 and 0.03 < peaks / count < 0.45
        bright = sum(1 for value in samples if value > 170)
        dark = sum(1 for value in samples if value < 120)
        clear_gaps = bright / count > 0.35 and 0.05 < dark / count < 0.55
        return classic or clear_peaks or clear_gaps
    dark = sum(1 for value in samples if value < 80)
    bright = sum(1 for value in samples if value > 140)
    return dark / count > 0.45 and 0.03 < bright / count < 0.55


def _span_columns(width: int, span: tuple[int, int] | None) -> tuple[list[int], bool]:
    """Columns to inspect, and whether the user marked that horizontal span."""
    if span is None:
        margin = int(width * 0.20)
        if margin < 8:
            return [], False
        step = 4
        return list(range(0, margin, step)) + list(range(width - margin, width, step)), False
    left = max(0, min(width, int(span[0])))
    right = max(0, min(width, int(span[1])))
    if right < left:
        left, right = right, left
    if right - left < 4:
        return [], True
    return list(range(left, right, 2)), True


def _perforation_profile(
    gray: Image.Image,
    mode: str = "donker",
    span: tuple[int, int] | None = None,
) -> list[float] | None:
    """Mean brightness of the sprocket holes along the left and right edge.

    A hole column is mostly dark film with a few bright openings. The picture
    in the middle is left out, so a scene change does not move this profile.
    The band reaches past the clear outer edge: on 16mm the holes sit further
    in, in the transparent rebate, just before the picture.
    """
    width, height = gray.size
    if height < 16:
        return None
    columns, marked = _span_columns(width, span)
    if len(columns) < 2:
        return None
    pixels = gray.tobytes()
    chosen: list[int] = []
    for x in columns:
        samples = [pixels[y * width + x] for y in range(0, height, 8)]
        if _column_is_hole(samples, mode):
            chosen.append(x)
    gap = 4 if marked else 8
    minimum = 2 if marked else 3
    chosen = _largest_bands(chosen, gap, minimum)
    if marked and len(chosen) < 2:
        chosen = columns
    elif len(chosen) < 3:
        return None
    scale = 1.0 / (255.0 * len(chosen))
    profile = [0.0] * height
    for y in range(height):
        row = y * width
        total = 0
        for x in chosen:
            total += pixels[row + x]
        profile[y] = total * scale
    # A full-width stripe lights the margin and the picture together.
    # A wide sprocket band does not, so that profile stays usable.
    if not marked and len(chosen) > 0.8 * len(columns):
        center = _profile_from_luma(gray, PROFILE_COLUMNS)
        if _tracks_center(profile, center):
            return None
    return profile


def _profile_from_luma(gray: Image.Image, sample_columns: int) -> list[float]:
    width, height = gray.size
    columns = _profile_columns(width, sample_columns)
    if not columns:
        raise ValueError("Beeld heeft geen pixels.")
    pixels = gray.tobytes()
    scale = 1.0 / (255.0 * len(columns))
    profile = [0.0] * height
    for y in range(height):
        row = y * width
        total = 0
        for x in columns:
            total += pixels[row + x]
        profile[y] = total * scale
    return profile


def read_dpx_info(header: bytes) -> DpxInfo:
    if len(header) < 852:
        raise ValueError("DPX-header is te kort.")
    magic = header[0:4]
    if magic == b"SDPX":
        endian = ">"
    elif magic == b"XPDS":
        endian = "<"
    else:
        raise ValueError("Geen DPX-bestand.")
    offset = struct.unpack_from(endian + "I", header, 4)[0]
    orientation = struct.unpack_from(endian + "H", header, 768)[0]
    elements = struct.unpack_from(endian + "H", header, 770)[0]
    width = struct.unpack_from(endian + "I", header, 772)[0]
    height = struct.unpack_from(endian + "I", header, 776)[0]
    descriptor = header[800]
    bit_size = header[803]
    packing = struct.unpack_from(endian + "H", header, 804)[0]
    encoding = struct.unpack_from(endian + "H", header, 806)[0]
    element_offset = struct.unpack_from(endian + "I", header, 808)[0]
    if element_offset:
        offset = element_offset
    if elements < 1:
        raise ValueError("DPX bevat geen beeldelement.")
    if orientation >= 4:
        raise ValueError("Gedraaide DPX-oriëntatie wordt niet ondersteund.")
    if encoding not in (0,):
        raise ValueError("Gecomprimeerde DPX wordt niet ondersteund.")
    if width < 1 or height < 1 or width > 20000 or height > 20000:
        raise ValueError("DPX-afmeting valt buiten het bereik van deze tool.")
    components = {6: 1, 50: 3, 51: 4}.get(descriptor)
    if components is None:
        raise ValueError(f"DPX-descriptor {descriptor} wordt niet ondersteund.")
    if bit_size not in (8, 16) and not (bit_size == 10 and components == 3):
        raise ValueError(
            f"DPX {bit_size}-bit met {components} kanalen wordt niet ondersteund."
        )
    return DpxInfo(
        endian=endian,
        offset=offset,
        width=width,
        height=height,
        orientation=orientation,
        descriptor=descriptor,
        bit_size=bit_size,
        packing=packing,
        encoding=encoding,
        components=components,
    )


def row_stride_bytes(info: DpxInfo) -> int:
    if info.bit_size == 8:
        return info.width * info.components
    if info.bit_size == 16:
        return info.width * info.components * 2
    if info.bit_size == 10 and info.components == 3:
        return info.width * 4
    raise ValueError("DPX-rijgrootte kan niet worden bepaald.")


def _load_dpx_profile(
    path: Path,
    sample_columns: int,
    mode: str = "donker",
    span: tuple[int, int] | None = None,
) -> FrameData:
    with path.open("rb") as handle:
        info = read_dpx_info(handle.read(2048))
        stride = row_stride_bytes(info)
        columns = _profile_columns(info.width, sample_columns)
        perf_columns, marked = _span_columns(info.width, span)
        handle.seek(info.offset)
        profile = [0.0] * info.height
        scale = 1.0 / len(columns)
        perf_samples = [bytearray(info.height) for _ in perf_columns]
        for y in range(info.height):
            row = handle.read(stride)
            if len(row) != stride:
                raise ValueError("DPX-beeld stopt voortijdig.")
            total = 0.0
            for x in columns:
                total += _sample_luma(row, info, x)
            profile[y] = total * scale
            for index, x in enumerate(perf_columns):
                value = _sample_luma(row, info, x)
                perf_samples[index][y] = int(max(0.0, min(1.0, value)) * 255)
        perforations = _perforation_from_samples(perf_columns, perf_samples, profile, mode, marked)
    if info.orientation in _BOTTOM_UP:
        profile.reverse()
        if perforations is not None:
            perforations.reverse()
    return FrameData(info.width, info.height, profile, perforations)


def _tracks_center(edge: list[float], center: list[float]) -> bool:
    """True when the margin profile is the same stripe as the picture."""
    count = min(len(edge), len(center))
    if count < 16:
        return True
    mean_edge = sum(edge[:count]) / count
    mean_center = sum(center[:count]) / count
    numerator = 0.0
    energy_edge = 0.0
    energy_center = 0.0
    for edge_value, center_value in zip(edge[:count], center[:count]):
        delta_edge = edge_value - mean_edge
        delta_center = center_value - mean_center
        numerator += delta_edge * delta_center
        energy_edge += delta_edge * delta_edge
        energy_center += delta_center * delta_center
    if energy_edge < 1e-8 or energy_center < 1e-8:
        return True
    return numerator / math.sqrt(energy_edge * energy_center) > 0.8


def _perforation_from_samples(
    columns: list[int],
    samples: list[bytearray],
    center: list[float] | None = None,
    mode: str = "donker",
    marked: bool = False,
) -> list[float] | None:
    if not columns or not samples or not samples[0]:
        return None
    chosen_index = [
        index
        for index in range(len(columns))
        if _column_is_hole(list(samples[index][::8]), mode)
    ]
    chosen_columns = [columns[index] for index in chosen_index]
    minimum = 2 if marked else 3
    kept = set(_largest_bands(chosen_columns, 4 if marked else 8, minimum))
    selected = [index for index in chosen_index if columns[index] in kept]
    if marked and len(selected) < 2:
        selected = list(range(len(columns)))
    elif len(selected) < 3:
        return None
    height = len(samples[0])
    scale = 1.0 / (255.0 * len(selected))
    profile = [0.0] * height
    for y in range(height):
        total = 0
        for index in selected:
            total += samples[index][y]
        profile[y] = total * scale
    if not marked and len(selected) > 0.8 * len(columns) and (center is None or _tracks_center(profile, center)):
        return None
    return profile


def _dpx_preview(path: Path, max_edge: int) -> tuple[Image.Image, int, int]:
    with path.open("rb") as handle:
        info = read_dpx_info(handle.read(2048))
        stride = row_stride_bytes(info)
        edge = max(1, int(max_edge))
        sample_step = max(1, -(-info.width // edge), -(-info.height // edge))
        preview_width = (info.width + sample_step - 1) // sample_step
        preview_height = (info.height + sample_step - 1) // sample_step
        buffer = bytearray(preview_width * preview_height * 3)
        handle.seek(info.offset)
        target_y = 0
        for y in range(info.height):
            row = handle.read(stride)
            if len(row) != stride:
                raise ValueError("DPX-beeld stopt voortijdig.")
            if y % sample_step != 0:
                continue
            destination = target_y * preview_width * 3
            target_x = 0
            for x in range(0, info.width, sample_step):
                red, green, blue = _sample_rgb8(row, info, x)
                buffer[destination + target_x * 3] = red
                buffer[destination + target_x * 3 + 1] = green
                buffer[destination + target_x * 3 + 2] = blue
                target_x += 1
            target_y += 1
    preview = Image.frombytes("RGB", (preview_width, preview_height), bytes(buffer))
    if info.orientation in _BOTTOM_UP:
        preview = preview.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    return preview, info.width, info.height


def _sample_luma(row: bytes, info: DpxInfo, x: int) -> float:
    red, green, blue = _sample_rgb(row, info, x)
    return (red + green + blue) / 3.0


def _sample_rgb8(row: bytes, info: DpxInfo, x: int) -> tuple[int, int, int]:
    red, green, blue = _sample_rgb(row, info, x)
    return (
        max(0, min(255, int(round(red * 255)))),
        max(0, min(255, int(round(green * 255)))),
        max(0, min(255, int(round(blue * 255)))),
    )


def _sample_rgb(row: bytes, info: DpxInfo, x: int) -> tuple[float, float, float]:
    if info.bit_size == 8:
        base = x * info.components
        channels = [row[base + channel] / 255.0 for channel in range(info.components)]
    elif info.bit_size == 16:
        base = x * info.components * 2
        channels = []
        for channel in range(info.components):
            offset = base + channel * 2
            value = struct.unpack_from(info.endian + "H", row, offset)[0]
            channels.append(value / 65535.0)
    elif info.bit_size == 10:
        word = struct.unpack_from(info.endian + "I", row, x * 4)[0]
        channels = [
            ((word >> 22) & 0x3FF) / 1023.0,
            ((word >> 12) & 0x3FF) / 1023.0,
            ((word >> 2) & 0x3FF) / 1023.0,
        ]
    else:
        raise ValueError("Onbekende DPX-bitdiepte.")
    if len(channels) == 1:
        return channels[0], channels[0], channels[0]
    return channels[0], channels[1], channels[2]
