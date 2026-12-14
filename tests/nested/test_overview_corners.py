#!/usr/bin/env python3
"""Overview corners: an empty output still gets its backdrop, a vignette over windows alone, a pulsing glow without lift, and closing the hovered window."""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

RULES = "[1]\nDescription=skip taskbar\ntitle=S\ntitlematch=1\nskiptaskbar=true\nskiptaskbarrule=2\n\n[General]\ncount=1\nrules=1\n"
KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(
        HERE / "runners" / "overview_corners.py",
        timeout=580,
        extra_kwinrc=KWINRC,
        global_shortcuts=True,
        output_count=2,
        clients=(),
        files={"config/kwinrulesrc": RULES},
    )


if __name__ == "__main__":
    sys.exit(main())
