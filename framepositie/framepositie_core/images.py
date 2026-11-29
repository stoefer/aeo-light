"""Laad een filmframe en maak er een verticaal helderheidsprofiel van.

JPG, PNG, TIFF, BMP, WEBP en TGA lopen via Pillow. DPX (8-bit, 16-bit en
10-bit RGB) wordt zelf gelezen, rij voor rij, zodat een map met duizenden
scans niet telkens een volledig beeld in het geheugen hoeft te houden.
"""

from __future__ import annotations

from dataclasses import dataclass
import struct
from pathlib import Path

from PIL import Image, ImageOps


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


def load_profile(path: Path, sample_columns: int = PROFILE_COLUMNS) -> FrameData:
    suffix = path.suffix.lower()
    if suffix == DPX_EXTENSION:
        return _load_dpx_profile(path, sample_columns)
    if suffix not in STILL_EXTENSIONS:
        raise ValueError(f"Bestandstype niet ondersteund: {path.name}")
    with Image.open(path) as image:
        image = ImageOps.exif_transpose(image)
        image.load()
        gray = image.convert("L")
        return FrameData(gray.width, gray.height, _profile_from_luma(gray, sample_columns))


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


def _load_dpx_profile(path: Path, sample_columns: int) -> FrameData:
    with path.open("rb") as handle:
        info = read_dpx_info(handle.read(2048))
        stride = row_stride_bytes(info)
        columns = _profile_columns(info.width, sample_columns)
        handle.seek(info.offset)
        profile = [0.0] * info.height
        scale = 1.0 / len(columns)
        for y in range(info.height):
            row = handle.read(stride)
            if len(row) != stride:
                raise ValueError("DPX-beeld stopt voortijdig.")
            total = 0.0
            for x in columns:
                total += _sample_luma(row, info, x)
            profile[y] = total * scale
    if info.orientation in _BOTTOM_UP:
        profile.reverse()
    return FrameData(info.width, info.height, profile)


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
