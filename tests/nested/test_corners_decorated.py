#!/usr/bin/env python3
"""Clip Breeze decorated and undecorated windows to a 32 px radius and check every corner, title bar corners included, is cut to that shape with only the decoration's shadow behind it and the focus ring following it. Pass a directory to keep the screenshots."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import BREEZE_DECORATION, run_runner

    runner = HERE / "runners" / "corners_decorated.py"
    shots = f" {Path(sys.argv[1]).resolve()}" if len(sys.argv) > 1 else ""
    decorated = run_runner(runner, timeout=180, arguments=f"decorated{shots}", extra_kwinrc=BREEZE_DECORATION)
    undecorated = run_runner(runner, timeout=180, arguments=f"undecorated{shots}")
    return max(decorated, undecorated)


if __name__ == "__main__":
    sys.exit(main())
