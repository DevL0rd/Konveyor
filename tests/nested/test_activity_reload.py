#!/usr/bin/env python3
"""A window hidden on another KDE activity keeps its place through a reload of the effect."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "activity_reload.py", timeout=240, clients=("A", "B", "C"))


if __name__ == "__main__":
    sys.exit(main())
