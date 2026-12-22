"""Start FrameSnede, of snijd een map uit vanaf de opdrachtregel."""

from __future__ import annotations

import argparse
import sys
import webbrowser
from pathlib import Path

from .crop import CropOffsets
from .detect import SIDES
from . import __version__


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="framesnede",
        description="Snijd 16mm-frames uit op een vaste afstand van de perforatie.",
    )
    parser.add_argument("--version", action="version", version=f"FrameSnede {__version__}")
    commands = parser.add_subparsers(dest="command")

    serve = commands.add_parser("serve", help="open de bediening in de browser")
    serve.add_argument("--port", type=int, default=8765)
    serve.add_argument("--no-browser", action="store_true")

    demo = commands.add_parser("demo", help="schrijf voorbeeldframes")
    demo.add_argument("--out", type=Path, required=True)

    batch = commands.add_parser("batch", help="verwerk een map met vaste afstanden")
    batch.add_argument("--input", type=Path, required=True)
    batch.add_argument("--output", type=Path, required=True)
    batch.add_argument("--side", required=True, choices=SIDES)
    batch.add_argument("--left", type=int, required=True)
    batch.add_argument("--right", type=int, required=True)
    batch.add_argument("--top", type=int, required=True)
    batch.add_argument("--bottom", type=int, required=True)
    batch.add_argument("--band", type=float, default=0.36)
    batch.add_argument("--sensitivity", type=float, default=50)
    batch.add_argument("--edge", choices=("dark", "clear", "auto"), default="dark")
    batch.add_argument("--sound-left", type=int, default=None)
    batch.add_argument("--sound-right", type=int, default=None)

    parser.set_defaults(command="serve", port=8765, no_browser=False)
    args = parser.parse_args(argv)

    if args.command == "demo":
        from .synthetic import write_demo

        written = write_demo(args.out)
        print(f"{len(written)} voorbeeldframes in {args.out.resolve()}")
        return 0
    if args.command == "batch":
        from .batch import process_folder

        if (args.sound_left is None) != (args.sound_right is None):
            print("Geef --sound-left en --sound-right samen, of geen van beide.", file=sys.stderr)
            return 2
        result = process_folder(
            args.input,
            args.output,
            CropOffsets(
                args.left,
                args.right,
                args.top,
                args.bottom,
                args.sound_left,
                args.sound_right,
            ),
            side=args.side,
            band_fraction=args.band,
            sensitivity=args.sensitivity,
            edge=args.edge,
        )
        sound = f" Geluid: {result.geluid_dir}." if result.geluid_dir else ""
        print(
            f"{result.succeeded} uitgesneden, {result.failed} overgeslagen. "
            f"Rapport: {result.report_path}.{sound}"
        )
        return 0 if result.failed == 0 and not result.cancelled else 1

    from .server import serve

    server = serve(args.port)
    host, port = server.server_address[:2]
    url = f"http://{host}:{port}"
    print(f"FrameSnede {__version__} draait op {url}", flush=True)
    print("Stoppen met Ctrl+C.", flush=True)
    if not args.no_browser:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nGestopt.")
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
