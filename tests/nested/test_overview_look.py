#!/usr/bin/env python3
"""The overview is one canvas over one wallpaper with every window at its layout position, zooms out to a floor where all fit, and lands under the pointer."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "harness"))


def main():
    from overview_launch import run_overview

    return run_overview("overview_look.py", output_count=2, clients=())


if __name__ == "__main__":
    sys.exit(main())
