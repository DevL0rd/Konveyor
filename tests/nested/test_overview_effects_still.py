#!/usr/bin/env python3
"""The overview paints nothing at rest unless a look truly animates, holds still on battery and with reduced motion, stops soon after a hover settles, and the default look costs under a millisecond a frame on a 5120x1440 output."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "harness"))


def main():
    from overview_launch import run_overview

    return run_overview("overview_effects_still.py", width=5120, height=1440, system_bus=True)


if __name__ == "__main__":
    sys.exit(main())
