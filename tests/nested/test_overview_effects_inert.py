#!/usr/bin/env python3
"""Overview effects configured to nothing paint nothing, and the motes and stars of the ambient layer draw on the wallpaper."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "harness"))


def main():
    from overview_launch import run_overview

    return run_overview("overview_effects_inert.py", output_count=2, clients=())


if __name__ == "__main__":
    sys.exit(main())
