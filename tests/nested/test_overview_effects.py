#!/usr/bin/env python3
"""The overview looks are identical to the plain desktop at zoom 1 and after landing, change smoothly through every open and close including the minimap expand, and leave the Meta+W frame the same whichever way the overview opens."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "harness"))


def main():
    from overview_launch import run_overview

    return run_overview("overview_effects.py", output_count=2, clients=())


if __name__ == "__main__":
    sys.exit(main())
