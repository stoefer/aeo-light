"""Verwerk een hele map met dezelfde afstanden tot de perforatierand."""

from __future__ import annotations

import json
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

import numpy as np

from .crop import (
    ANCHOR_TEXT,
    SIDE_NL,
    CropBox,
    CropOffsets,
    resolve_crop,
    resolve_soundtrack,
    opposite_holes,
    second_hole,
    side_inners,
)

from .detect import (
    DEFAULT_SENSITIVITY,
    _perforation,
    adjust_perforation,
    find_perforations,
    manual_perforation,
    pad_values,
)
from .pair import choose_reference
from .images import list_frames, load_frame, save_frame, to_rgb8
from .imprint import apply_imprints, clean_imprints
from .watermark import apply_watermark, clean_watermark
from .filters import apply_filters, clean_filters
from .repair import clean_repair, cover_holes, repair_crop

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
    soundtrack: dict | None = None

    def to_dict(self) -> dict:
        data = {
            "name": self.name,
            "ok": self.ok,
            "message": self.message,
            "perforation": self.perforation,
            "crop": self.crop,
        }
        if self.soundtrack is not None:
            data["soundtrack"] = self.soundtrack
        return data


@dataclass
class ScanResult:
    total: int
    succeeded: int
    failed: int
    cancelled: bool
    sensitivity: float
    band_fraction: float
    failures: list[FrameResult] = field(default_factory=list)
    checked: list[str] = field(default_factory=list)

    def to_dict(self) -> dict:
        return {
            "total": self.total,
            "succeeded": self.succeeded,
            "failed": self.failed,
            "cancelled": self.cancelled,
            "sensitivity": self.sensitivity,
            "band_fraction": self.band_fraction,
            "failures": [
                {"name": item.name, "message": item.message} for item in self.failures
            ],
            "checked": list(self.checked),
        }


@dataclass
class BatchResult:
    total: int
    succeeded: int
    failed: int
    cancelled: bool
    output_dir: str
    report_path: str
    geluid_dir: str | None = None
    frames: list[FrameResult] = field(default_factory=list)
    skipped: int = 0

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
    sensitivity: float = DEFAULT_SENSITIVITY,
    edge: str = "dark",
    reference_size: tuple[int, int] | None = None,
    on_progress: ProgressFn | None = None,
    on_result: ResultFn | None = None,
    should_cancel: CancelFn | None = None,
    skip_names: set[str] | None = None,
    only_names: set[str] | None = None,
    perf_pad: tuple[int, int, int, int] | dict | None = None,
    second_side: str = "",
    second_pad: tuple[int, int, int, int] | dict | None = None,
    manual_window: bool = False,
    imprints: list | None = None,
    repair: dict | None = None,
    pair: dict | None = None,
    fixed: dict | None = None,
    fixes: dict | None = None,
    range_names: set[str] | None = None,
    filters: list | None = None,
    watermark: dict | None = None,
    film_format: str = "16mm",
    auto_crop: bool = False,
) -> BatchResult:
    from .film_format import set_film_format

    set_film_format(film_format)
    if side == "auto" and not auto_crop:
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
    if offsets.has_soundtrack and (offsets.sound_left is None or offsets.sound_right is None):
        raise ValueError("Zet beide lijnen van de geluidstrack.")
    output_dir.mkdir(parents=True, exist_ok=True)
    geluid_dir = output_dir / "geluid" if offsets.has_soundtrack else None
    if geluid_dir is not None:
        geluid_dir.mkdir(parents=True, exist_ok=True)

    locked = offsets.normalized()
    texts = clean_imprints(imprints)
    looks = clean_filters(filters)
    mark = clean_watermark(watermark)
    numbers = {path.name: index for index, path in enumerate(frames, start=1)}
    pending = [path for path in frames if not skip_names or path.name not in skip_names]
    if only_names is not None:
        # Alleen de eerder overgeslagen namen. Een bestand dat intussen al
        # in de doelmap staat, is toegevoegd en blijft onaangeroerd.
        pending = [
            path
            for path in pending
            if path.name in only_names and not (output_dir / path.name).is_file()
        ]
        if not pending:
            raise ValueError("Er zijn geen overgeslagen frames om toe te voegen.")
    elif not pending:
        raise ValueError("Alle bestanden zijn al verwerkt.")
    if range_names is not None:
        if not any(path.name in range_names for path in frames):
            raise ValueError("Er zijn geen frames in dit bereik.")
        pending = [path for path in pending if path.name in range_names]
        if not pending:
            raise ValueError("Alle bestanden zijn al verwerkt.")
    results: list[FrameResult] = []
    cancelled = False
    for index, path in enumerate(pending, start=1):
        if should_cancel and should_cancel():
            cancelled = True
            break
        if on_progress:
            on_progress(index, len(pending), path.name)
        outcome = _process_one(
            path,
            output_dir / path.name,
            locked,
            side=side,
            band_fraction=band_fraction,
            sensitivity=sensitivity,
            edge=edge,
            reference_size=reference_size,
            geluid_dir=geluid_dir,
            perf_pad=perf_pad,
            second_side=second_side,
            second_pad=second_pad,
            manual_window=manual_window,
            imprints=texts,
            repair=clean_repair(repair),
            frame_number=numbers[path.name],
            pair=pair,
            fixed=_fix_for(path.name, fixes, fixed),
            filters=looks,
            watermark=mark,
            auto_crop=auto_crop,
        )
        results.append(outcome)
        if on_result:
            on_result(outcome, index, len(pending))

    succeeded = sum(1 for item in results if item.ok)
    report_path = output_dir / "framesnede-rapport.json"
    merged = _merged_report_frames(report_path, frames, results, input_dir / SKIPPED_FOLDER)
    report = {
        "model": "zwarte-rand-lichte-perforatie",
        "side": side,
        "side_label": SIDE_NL.get(side, side),
        "anchor": ANCHOR_TEXT.get(side, ""),
        "band_fraction": band_fraction,
        "sensitivity": sensitivity,
        "perf_pad": {
            "left": pad_values(perf_pad)[0],
            "top": pad_values(perf_pad)[1],
            "right": pad_values(perf_pad)[2],
            "bottom": pad_values(perf_pad)[3],
        },
        "offsets": locked.to_dict(),
        "soundtrack": locked.has_soundtrack,
        "geluid_dir": str(geluid_dir) if geluid_dir is not None else None,
        "reference_size": (
            {"width": reference_size[0], "height": reference_size[1]}
            if reference_size
            else None
        ),
        "cancelled": cancelled,
        "total": len(frames),
        "processed": len(results),
        "skipped_done": len(frames) - len(pending),
        "succeeded": sum(1 for item in merged if item.get("ok")),
        "failed": sum(1 for item in merged if not item.get("ok")),
        "skipped": [str(item["name"]) for item in merged if not item.get("ok")],
        "frames": merged,
    }
    report_path.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return BatchResult(
        total=len(pending),
        succeeded=succeeded,
        failed=len(results) - succeeded,
        cancelled=cancelled,
        output_dir=str(output_dir),
        report_path=str(report_path),
        geluid_dir=str(geluid_dir) if geluid_dir is not None else None,
        frames=results,
        skipped=len(frames) - len(pending),
    )


SKIPPED_FOLDER = "overgeslagen"


def park_skipped(input_dir: Path, names: list[str]) -> list[str]:
    """Verplaats overgeslagen bronbeelden naar de map overgeslagen."""

    input_dir = input_dir.resolve()
    destination = input_dir / SKIPPED_FOLDER
    moved: list[str] = []
    for name in names:
        if not name or Path(name).name != name:
            continue
        source = input_dir / name
        if not source.is_file():
            continue
        destination.mkdir(exist_ok=True)
        target = destination / name
        if target.exists():
            stem = Path(name).stem
            suffix = Path(name).suffix
            number = 2
            while target.exists():
                target = destination / f"{stem}-{number}{suffix}"
                number += 1
        source.rename(target)
        moved.append(name)
    return moved


def restore_skipped(input_dir: Path, names: list[str]) -> list[str]:
    """Zet overgeslagen beelden terug in de bronmap, zodat ze opnieuw verwerkt kunnen worden."""

    input_dir = input_dir.resolve()
    folder = input_dir / SKIPPED_FOLDER
    restored: list[str] = []
    for name in names:
        if not name or Path(name).name != name:
            continue
        target = input_dir / name
        if target.is_file():
            restored.append(name)
            continue
        source = folder / name
        if not source.is_file():
            continue
        source.rename(target)
        restored.append(name)
    return restored


def collect_skipped(input_dir: Path, output_dir: Path) -> list[str]:
    """Verplaats de overgeslagen frames uit het rapport naar de map overgeslagen."""

    return park_skipped(input_dir, report_skipped(output_dir))


def report_skipped(output_dir: Path) -> list[str]:
    """Namen uit het rapport die geen uitgesneden beeld in de doelmap hebben."""

    path = output_dir / "framesnede-rapport.json"
    if not path.is_file():
        return []
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return []
    if not isinstance(data, dict):
        return []
    names = data.get("skipped")
    if not isinstance(names, list):
        names = [
            item.get("name")
            for item in data.get("frames") or []
            if isinstance(item, dict) and not item.get("ok")
        ]
    skipped: list[str] = []
    for name in names:
        if not isinstance(name, str) or not name or name in skipped:
            continue
        if (output_dir / name).is_file():
            continue
        skipped.append(name)
    return skipped


def _merged_report_frames(
    report_path: Path,
    frames: list[Path],
    results: list[FrameResult],
    parked_dir: Path | None = None,
) -> list[dict]:
    """Houd eerdere frames in het rapport en vervang wat deze run deed."""

    previous: dict[str, dict] = {}
    if report_path.is_file():
        try:
            data = json.loads(report_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            data = None
        if isinstance(data, dict):
            for item in data.get("frames") or []:
                if isinstance(item, dict) and item.get("name"):
                    previous[str(item["name"])] = item
    for item in results:
        previous[item.name] = item.to_dict()
    merged = [previous[path.name] for path in frames if path.name in previous]
    if parked_dir is not None and parked_dir.is_dir():
        present = {str(item.get("name")) for item in merged}
        for name, item in previous.items():
            if name not in present and (parked_dir / name).is_file():
                merged.append(item)
    return merged


def scan_folder(
    input_dir: Path,
    offsets: CropOffsets,
    *,
    side: str,
    band_fraction: float = 0.36,
    sensitivity: float = DEFAULT_SENSITIVITY,
    edge: str = "dark",
    reference_size: tuple[int, int] | None = None,
    on_progress: ProgressFn | None = None,
    on_result: ResultFn | None = None,
    should_cancel: CancelFn | None = None,
    perf_pad: tuple[int, int, int, int] | dict | None = None,
    second_side: str = "",
    second_pad: tuple[int, int, int, int] | dict | None = None,
    only_names: set[str] | None = None,
    skip_names: set[str] | None = None,
    pair: dict | None = None,
    fixed: dict | None = None,
    fixes: dict | None = None,
    auto_crop: bool = False,
) -> ScanResult:
    """Zelfde oordeel als de verwerking, zonder beelden weg te schrijven."""

    if side == "auto" and not auto_crop:
        raise ValueError("Zet de kant vast voordat de map verwerkt wordt.")
    input_dir = input_dir.resolve()
    if not input_dir.is_dir():
        raise ValueError("De bronmap bestaat niet.")
    frames = list_frames(input_dir)
    if not frames:
        raise ValueError("De bronmap bevat geen beelden.")
    if offsets.has_soundtrack and (offsets.sound_left is None or offsets.sound_right is None):
        raise ValueError("Zet beide lijnen van de geluidstrack.")

    locked = offsets.normalized()
    pending = frames
    if only_names is not None:
        pending = [path for path in frames if path.name in only_names]
        if not pending:
            raise ValueError("De foute frames staan niet meer in de bronmap.")
    if skip_names:
        pending = [path for path in pending if path.name not in skip_names]
        if not pending:
            raise ValueError("Alles is al gemeten.")
    geluid_dir = Path("geluid") if locked.has_soundtrack else None
    failures: list[FrameResult] = []
    checked: list[str] = []
    succeeded = 0
    cancelled = False
    for index, path in enumerate(pending, start=1):
        if should_cancel and should_cancel():
            cancelled = True
            break
        if on_progress:
            on_progress(index, len(pending), path.name)
        outcome = _process_one(
            path,
            path,
            locked,
            side=side,
            band_fraction=band_fraction,
            sensitivity=sensitivity,
            edge=edge,
            reference_size=reference_size,
            geluid_dir=geluid_dir,
            save=False,
            perf_pad=perf_pad,
            second_side=second_side,
            second_pad=second_pad,
            pair=pair,
            fixed=_fix_for(path.name, fixes, fixed),
            auto_crop=auto_crop,
        )
        checked.append(path.name)
        if outcome.ok:
            succeeded += 1
        else:
            failures.append(outcome)
        if on_result:
            on_result(outcome, index, len(pending))
    return ScanResult(
        total=len(pending),
        succeeded=succeeded,
        failed=len(failures),
        cancelled=cancelled,
        sensitivity=float(sensitivity),
        band_fraction=float(band_fraction),
        failures=failures,
        checked=checked,
    )


def _finish_crop(
    cropped,
    box: CropBox,
    repair: dict | None,
    anchor_x: int,
    anchor_y: int,
    left_inner,
    right_inner,
    perf,
    opposite,
    frame_number: int = 1,
    holes=None,
):
    """Dek elk meegenomen gat af en pas daarna het herstelvak toe."""

    from PIL import Image

    feather = 0
    fill_on = True
    sources = {}
    if isinstance(repair, dict):
        try:
            feather = max(0, int(repair.get("feather", 0) or 0))
        except (TypeError, ValueError):
            feather = 0
        if "fill_perforation" in repair:
            fill_on = bool(repair.get("fill_perforation"))
        for side in ("left", "right", "top", "bottom"):
            source = repair.get(f"fill_{side}")
            if isinstance(source, dict):
                sources[side] = source
        for corner in ("left_top", "left_bottom", "right_top", "right_bottom"):
            source = repair.get(f"fill_{corner}")
            if isinstance(source, dict):
                sources[corner.replace("_", "-")] = source
    fill_holes = []
    if fill_on:
        for hole in list(holes or ()) + list(opposite or ()) + ([perf] if perf is not None else []):
            if hole is not None and _hole_overlaps_crop(hole, box):
                fill_holes.append(hole)
    needs_repair = bool(repair) and bool(
        repair.get("patches") or repair.get("spots") or "left" in repair
    )
    if not fill_holes and not needs_repair:
        return cropped
    pixels = np.array(cropped.convert("RGB"))
    if fill_holes:
        pixels = cover_holes(
            pixels,
            box,
            fill_holes,
            anchor_x=perf.anchor_x if perf is not None else 0,
            anchor_y=perf.anchor_y if perf is not None else 0,
            sources=sources,
            feather=feather,
        )
    if needs_repair:
        pixels = repair_crop(
            pixels,
            repair,
            anchor_x=anchor_x,
            anchor_y=anchor_y,
            origin_x=box.left,
            origin_y=box.top,
            frame_number=frame_number,
        )
    return Image.fromarray(pixels, mode="RGB")


def _hole_overlaps_crop(hole, box: CropBox) -> bool:
    if isinstance(hole, dict):
        try:
            left = int(hole.get("x"))
            top = int(hole.get("y"))
            right = left + int(hole.get("width"))
            bottom = top + int(hole.get("height"))
        except (TypeError, ValueError):
            return False
    else:
        try:
            left = int(hole.x)
            top = int(hole.y)
            right = left + int(hole.w)
            bottom = top + int(hole.h)
        except (AttributeError, TypeError, ValueError):
            return False
    return left < box.right and right > box.left and top < box.bottom and bottom > box.top


def _fixed_fill_holes(
    image,
    perf,
    *,
    side: str,
    band_fraction: float,
    sensitivity: float,
    edge: str,
    perf_pad,
    width: int,
    height: int,
):
    """Neem elk gat mee dat in dit vaste kader kan vallen."""

    found = [perf]
    try:
        rgb = to_rgb8(image)
        found.extend(
            find_perforations(
                rgb,
                side=side or perf.side,
                band_fraction=band_fraction,
                sensitivity=sensitivity,
                edge=edge,
            )
        )
        found.extend(
            opposite_holes(
                rgb,
                perf,
                band_fraction=band_fraction,
                sensitivity=sensitivity,
                edge=edge,
            )
        )
    except Exception:
        return [perf]
    return [adjust_perforation(hole, perf_pad, width, height) for hole in found]


def _fix_for(name: str, fixes: dict | None, fixed: dict | None) -> dict | None:
    """Een bewaarde correctie van dit frame gaat voor de gedeelde referentie."""

    if isinstance(fixes, dict):
        own = fixes.get(name)
        if isinstance(own, dict):
            return own
    return fixed


def _apply_fixed_reference(
    source: Path,
    dest: Path,
    image,
    offsets: CropOffsets,
    fixed: dict,
    *,
    geluid_dir: Path | None,
    save: bool,
    imprints: list | None,
    repair: dict | None,
    frame_number: int,
    filters: list | None = None,
    watermark: dict | None = None,
    side: str = "",
    band_fraction: float = 0.36,
    sensitivity: float = DEFAULT_SENSITIVITY,
    edge: str = "dark",
    perf_pad: tuple[int, int, int, int] | dict | None = None,
) -> FrameResult:
    """Gebruik het kader en de perforatie van het beeld in beeld, zonder nieuwe meting."""

    width, height = image.size
    crop = fixed.get("crop") if isinstance(fixed, dict) else None
    hole = fixed.get("perforation") if isinstance(fixed, dict) else None
    if not isinstance(crop, dict) or not isinstance(hole, dict):
        return FrameResult(source.name, False, "Het zichtbare beeld heeft nog geen lijnen en perforatie.")
    try:
        perf = _perforation(
            int(hole["x"]),
            int(hole["y"]),
            int(hole["width"]),
            int(hole["height"]),
            str(hole["side"]),
            1.0,
        )
        box = CropBox(
            int(crop["left"]),
            int(crop["top"]),
            int(crop["right"]),
            int(crop["bottom"]),
        )
    except (KeyError, TypeError, ValueError):
        return FrameResult(source.name, False, "Het zichtbare beeld heeft nog geen lijnen en perforatie.")
    if (
        box.left < 0
        or box.top < 0
        or box.right > width
        or box.bottom > height
        or box.width < 8
        or box.height < 8
    ):
        return FrameResult(source.name, False, "Het referentiekader valt buiten dit beeld.")
    sound_box = None
    if offsets.has_soundtrack:
        sound_box, problem = resolve_soundtrack(perf, offsets, box, width, height)
        if problem:
            return FrameResult(
                source.name,
                False,
                problem,
                perforation=perf.to_dict(),
                crop=box.to_dict(),
            )
    if not save:
        return FrameResult(
            source.name,
            True,
            _done_text(False, False, "off"),
            perforation=perf.to_dict(),
            crop=box.to_dict(),
            soundtrack=None if sound_box is None else sound_box.to_dict(),
        )
    cropped = image.crop((box.left, box.top, box.right, box.bottom))
    cropped = _finish_crop(
        cropped,
        box,
        repair,
        perf.anchor_x,
        perf.anchor_y,
        fixed.get("left_inner") if isinstance(fixed, dict) else None,
        fixed.get("right_inner") if isinstance(fixed, dict) else None,
        perf,
        (),
        frame_number,
        holes=_fixed_fill_holes(
            image,
            perf,
            side=side or perf.side,
            band_fraction=band_fraction,
            sensitivity=sensitivity,
            edge=edge,
            perf_pad=perf_pad,
            width=width,
            height=height,
        ),
    )
    if filters:
        cropped = apply_filters(cropped, filters)
    if imprints:
        cropped = apply_imprints(cropped, imprints, frame_number)
    if watermark:
        cropped = apply_watermark(cropped, watermark)
    sound = None
    if sound_box is not None and geluid_dir is not None:
        sound = image.crop((sound_box.left, sound_box.top, sound_box.right, sound_box.bottom))
    try:
        if sound is not None and geluid_dir is not None:
            save_frame(sound, geluid_dir / source.name)
        save_frame(cropped, dest)
    except Exception as error:
        if geluid_dir is not None:
            leftover = geluid_dir / source.name
            if leftover.exists() and not dest.exists():
                leftover.unlink()
        return FrameResult(source.name, False, f"Opslaan mislukt: {error}")
    return FrameResult(
        source.name,
        True,
        _done_text(True, sound is not None, "off"),
        perforation=perf.to_dict(),
        crop=box.to_dict(),
        soundtrack=None if sound_box is None else sound_box.to_dict(),
    )


def _process_one(
    source: Path,
    dest: Path,
    offsets: CropOffsets,
    *,
    side: str,
    band_fraction: float,
    sensitivity: float = DEFAULT_SENSITIVITY,
    edge: str = "dark",
    reference_size: tuple[int, int] | None = None,
    geluid_dir: Path | None = None,
    save: bool = True,
    perf_pad: tuple[int, int, int, int] | dict | None = None,
    second_side: str = "",
    second_pad: tuple[int, int, int, int] | dict | None = None,
    manual_window: bool = False,
    imprints: list | None = None,
    repair: dict | None = None,
    frame_number: int = 1,
    pair: dict | None = None,
    fixed: dict | None = None,
    filters: list | None = None,
    watermark: dict | None = None,
    auto_crop: bool = False,
) -> FrameResult:
    try:
        image = load_frame(source)
    except Exception as error:  # een kapot bestand mag de rest niet stoppen
        return FrameResult(source.name, False, f"Kan het beeld niet openen: {error}")

    width, height = image.size
    if auto_crop:
        from .autocrop import choose_frame

        choice = choose_frame(
            to_rgb8(image),
            side=side,
            band=band_fraction,
            sensitivity=sensitivity,
            edge=edge,
            offsets=offsets,
        )
        if choice is not None:
            edge = choice.edge
            sensitivity = choice.sensitivity
            side = choice.side
            offsets = choice.offsets
    if reference_size and (width, height) != reference_size:
        return FrameResult(
            source.name,
            False,
            f"Andere afmeting ({width}×{height}) dan het referentieframe "
            f"({reference_size[0]}×{reference_size[1]}).",
        )
    asked = edge
    if edge == "auto":
        from .detect import resolve_edge

        edge = resolve_edge(
            to_rgb8(image), side=side, band_fraction=band_fraction, sensitivity=sensitivity
        )
    if fixed:
        return _apply_fixed_reference(
            source,
            dest,
            image,
            offsets,
            fixed,
            geluid_dir=geluid_dir,
            save=save,
            imprints=imprints,
            repair=repair,
            frame_number=frame_number,
            filters=filters,
            watermark=watermark,
            side=side,
            band_fraction=band_fraction,
            sensitivity=sensitivity,
            edge=edge,
            perf_pad=perf_pad,
        )
    try:
        rgb = to_rgb8(image)
        holes = [
            hole
            for hole in find_perforations(
                rgb,
                side=side,
                band_fraction=band_fraction,
                sensitivity=sensitivity,
                edge=edge,
            )
            if hole.side == side
        ]
        opposite = []
    except Exception as error:
        return FrameResult(source.name, False, f"Detectie mislukt: {error}")
    pair_role = "off"
    fill_holes = list(holes)
    if pair:
        chosen, pair_role = choose_reference(holes, pair, width, height)
        holes = [chosen] if chosen is not None else []
    if not holes:
        if not manual_window:
            return FrameResult(
                source.name,
                False,
                "Geen perforatie op een donkere of doorzichtige rand gevonden."
                if asked == "auto"
                else "Geen perforatie in de doorzichtige rand gevonden."
                if edge == "clear"
                else "Geen lichte perforatie in de donkere rand gevonden.",
            )
        holes = [manual_perforation(width, height, side)]
    holes = [adjust_perforation(hole, perf_pad, width, height) for hole in holes]
    fill_holes = [adjust_perforation(hole, perf_pad, width, height) for hole in fill_holes]
    if not fill_holes:
        fill_holes = list(holes)

    # Het best scorende gat staat vooraan. Een afgesneden gat aan de rand
    # mag het kader niet buiten beeld duwen als een volgend gat wel past.
    perforation = holes[0]
    opposite = opposite_holes(
        rgb,
        perforation,
        band_fraction=band_fraction,
        sensitivity=sensitivity,
        edge=edge,
    )
    opposite = [adjust_perforation(hole, perf_pad, width, height) for hole in opposite]
    second = None
    if second_side in ("left", "right", "top", "bottom"):
        second = second_hole(
            rgb,
            perforation,
            second_side,
            band_fraction=band_fraction,
            sensitivity=sensitivity,
            edge=edge,
        )
        if second is not None:
            second = adjust_perforation(second, second_pad, width, height)
    box, problem = resolve_crop(perforation, offsets, width, height, opposite)
    sound_box = None
    for hole in holes:
        candidate, candidate_problem = resolve_crop(hole, offsets, width, height, opposite)
        candidate_sound = None
        sound_problem = None
        if candidate_problem is None and geluid_dir is not None:
            candidate_sound, sound_problem = resolve_soundtrack(hole, offsets, candidate, width, height)
        if candidate_problem is None and sound_problem is None:
            perforation = hole
            box = candidate
            problem = None
            sound_box = candidate_sound
            break
        if hole is holes[0]:
            problem = candidate_problem or sound_problem
            box = candidate
            sound_box = candidate_sound
    if perforation is not holes[0]:
        opposite = opposite_holes(
            rgb,
            perforation,
            band_fraction=band_fraction,
            sensitivity=sensitivity,
            edge=edge,
        )
        opposite = [adjust_perforation(hole, perf_pad, width, height) for hole in opposite]
        second = None
        if second_side in ("left", "right", "top", "bottom"):
            second = second_hole(
                rgb,
                perforation,
                second_side,
                band_fraction=band_fraction,
                sensitivity=sensitivity,
                edge=edge,
            )
            if second is not None:
                second = adjust_perforation(second, second_pad, width, height)
    left_inner, right_inner = side_inners(perforation, opposite)
    if second is not None and second.side == "left":
        left_inner = second.anchor_x
    elif second is not None and second.side == "right":
        right_inner = second.anchor_x
    if problem:
        return FrameResult(
            source.name,
            False,
            problem,
            perforation=perforation.to_dict(),
            crop=box.to_dict(),
            soundtrack=None if sound_box is None else sound_box.to_dict(),
        )
    if not save:
        return FrameResult(
            source.name,
            True,
            _done_text(False, False, pair_role),
            perforation=perforation.to_dict(),
            crop=box.to_dict(),
            soundtrack=None if sound_box is None else sound_box.to_dict(),
        )
    cropped = image.crop((box.left, box.top, box.right, box.bottom))
    cropped = _finish_crop(
        cropped,
        box,
        repair,
        perforation.anchor_x,
        perforation.anchor_y,
        left_inner,
        right_inner,
        perforation,
        opposite,
        frame_number,
        holes=[*fill_holes, *opposite, *([second] if second is not None else [])],
    )
    if filters:
        cropped = apply_filters(cropped, filters)
    if imprints:
        cropped = apply_imprints(cropped, imprints, frame_number)
    if watermark:
        cropped = apply_watermark(cropped, watermark)
    sound = None
    if sound_box is not None:
        sound = image.crop((sound_box.left, sound_box.top, sound_box.right, sound_box.bottom))
    try:
        if sound is not None and geluid_dir is not None:
            save_frame(sound, geluid_dir / source.name)
        save_frame(cropped, dest)
    except Exception as error:
        if geluid_dir is not None:
            leftover = geluid_dir / source.name
            if leftover.exists() and not dest.exists():
                leftover.unlink()
        return FrameResult(source.name, False, f"Opslaan mislukt: {error}")
    return FrameResult(
        source.name,
        True,
        _done_text(True, sound is not None, pair_role),
        perforation=perforation.to_dict(),
        crop=box.to_dict(),
        soundtrack=None if sound_box is None else sound_box.to_dict(),
    )


def _done_text(saved: bool, sound: bool, pair_role: str) -> str:
    if not saved:
        text = "Bruikbaar."
    elif sound:
        text = "Uitgesneden, met geluidstrack."
    else:
        text = "Uitgesneden."
    if pair_role == "second":
        return text + " De andere perforatie hield het kader op zijn plek."
    return text
