#!/usr/bin/env python3
"""Konveyor tiles ordinary, dialog and menu-like X11 windows that KWin treats as normal windows, and leaves the ones whose type or state says they are not part of the layout alone."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "x11_window_types.py", clients=(), timeout=240, xwayland=True)


if __name__ == "__main__":
    sys.exit(main())
