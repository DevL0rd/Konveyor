#!/usr/bin/env python3
"""Set every corner radius to 0 at runtime on Breeze decorated and undecorated windows and check the focus ring corner turns square, and that without clip-to-geometry a decorated window's ring keeps the decoration's corner."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import BREEZE_DECORATION, run_runner

    runner = HERE / "runners" / "corners_square.py"
    decorated = run_runner(runner, timeout=180, arguments="decorated", extra_kwinrc=BREEZE_DECORATION)
    undecorated = run_runner(runner, timeout=180, arguments="undecorated")
    return max(decorated, undecorated)


if __name__ == "__main__":
    sys.exit(main())
