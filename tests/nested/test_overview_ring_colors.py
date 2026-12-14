#!/usr/bin/env python3
"""The overview selection ring takes the colour of the focus ring: a plain colour, the start of a gradient, an unknown style falls back to the colour, and no colour means the system accent."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "harness"))


def main():
    from overview_launch import run_overview

    return run_overview("overview_ring_colors.py", output_count=2, clients=())


if __name__ == "__main__":
    sys.exit(main())
