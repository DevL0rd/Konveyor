#!/usr/bin/env python3
"""The pointer over an unmanaged window and over transient windows in the overview, and the minimap hint for an open-overview bind."""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

RULES = "[1]\nDescription=skip taskbar\ntitle=S\ntitlematch=1\nskiptaskbar=true\nskiptaskbarrule=2\n\n[General]\ncount=1\nrules=1\n"
KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(
        HERE / "runners" / "overview_hit_overlays.py",
        timeout=300,
        extra_kwinrc=KWINRC,
        global_shortcuts=True,
        output_count=2,
        clients=(),
        files={"config/kwinrulesrc": RULES},
    )


if __name__ == "__main__":
    sys.exit(main())
