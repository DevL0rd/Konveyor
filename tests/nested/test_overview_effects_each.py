#!/usr/bin/env python3
"""Each overview look on its own against the plain overview: vignette, blur, desaturate and tint, parallax, shadows, depth, hover lift and glow, selection glide, edge glow and separator reveal match their formulas and touch nothing else."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "harness"))


def main():
    from overview_launch import run_overview

    return run_overview("overview_effects_each.py", output_count=2, clients=())


if __name__ == "__main__":
    sys.exit(main())
