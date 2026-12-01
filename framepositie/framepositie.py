#!/usr/bin/env python3
"""Framepositie: onafhankelijke controle van fout gepositioneerde filmframes.

Dit programma hoort niet bij AEO-Light en gebruikt er geen code van.
Start de preview, zet een horizontale referentielijn, en verplaats frames
die verder dan de tolerantie van die lijn afwijken.
"""

from __future__ import annotations

import argparse
from pathlib import Path
import sys


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Detecteer fout gepositioneerde filmframes en verplaats ze."
    )
    parser.add_argument("--host", default="127.0.0.1", help="Alleen localhost is bedoeld.")
    parser.add_argument("--poort", type=int, default=8765)
    parser.add_argument("--versie", action="store_true", help="Toon het versienummer en stop.")
    sub = parser.add_subparsers(dest="command")

    scan = sub.add_parser("scan", help="Controleer een map zonder de preview te openen.")
    scan.add_argument("--map", required=True, help="Map met de filmframes.")
    scan.add_argument("--naar", required=True, help="Map voor frames buiten de tolerantie.")
    scan.add_argument("--referentie", required=True, help="Bestandsnaam van het referentieframe.")
    scan.add_argument("--lijn", required=True, type=int, help="Referentielijn in pixels vanaf de bovenkant.")
    scan.add_argument("--tolerantie", type=int, default=8)
    scan.add_argument("--zoekbereik", type=int, default=200)
    scan.add_argument(
        "--gevoeligheid",
        type=int,
        default=50,
        help="0 is weinig contrast, 100 is hoog contrast.",
    )
    scan.add_argument(
        "--gebied",
        default="",
        help="Perforatiegebied als links,boven,rechts,onder in pixels.",
    )
    scan.add_argument(
        "--perforaties",
        choices=("donker", "grijs", "transparant"),
        default="donker",
        help="Achtergrond van de perforaties: donker, grijs of transparant.",
    )
    scan.add_argument(
        "--niet-verplaatsen",
        action="store_true",
        help="Alleen meten. Er worden geen bestanden verplaatst.",
    )

    args = parser.parse_args(argv)
    if args.versie:
        from framepositie_core import __version__

        print(__version__)
        return 0
    if args.command == "scan":
        return _scan(args)

    from framepositie_core.server import serve

    serve(args.host, args.poort)
    return 0


def _region_argument(value: str) -> dict[str, int] | None:
    text = value.strip()
    if not text:
        return None
    parts = [part.strip() for part in text.split(",")]
    if len(parts) != 4:
        raise SystemExit("Gebied verwacht vier getallen: links,boven,rechts,onder.")
    try:
        left, top, right, bottom = (int(part) for part in parts)
    except ValueError as error:
        raise SystemExit("Gebied verwacht vier gehele getallen.") from error
    return {"left": left, "top": top, "right": right, "bottom": bottom}


def _scan(args: argparse.Namespace) -> int:
    from framepositie_core.scan import ScanError, run_scan

    def progress(processed: int, total: int, summary: object) -> None:
        if processed == total or processed % 50 == 0:
            print(
                f"{processed}/{total}  verplaatst {summary.moved}",
                file=sys.stderr,
            )

    try:
        summary = run_scan(
            Path(args.map),
            Path(args.naar),
            args.referentie,
            args.lijn,
            args.tolerantie,
            args.zoekbereik,
            args.gevoeligheid,
            move=not args.niet_verplaatsen,
            perforation_mode=args.perforaties,
            perforation_region=_region_argument(args.gebied),
            progress=progress,
        )
    except ScanError as error:
        print(error, file=sys.stderr)
        return 1
    print(f"Gevonden startframes: {summary.start_frames}")
    print(f"Verplaatste frames: {summary.moved}")
    print(f"Buiten tolerantie: {summary.outside}")
    print(f"Binnen tolerantie: {summary.kept}")
    print(f"Niet leesbaar: {summary.unreadable}")
    if summary.report:
        print(f"Rapport: {summary.report}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
