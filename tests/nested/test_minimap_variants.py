#!/usr/bin/env python3
"""The minimap with outline windows, clicks with other buttons, backdrop effects while it expands, and an output going away while it shows."""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(
        HERE / "runners" / "minimap_variants.py",
        timeout=580,
        extra_kwinrc=KWINRC,
        global_shortcuts=True,
        output_count=2,
        clients=(),
    )


if __name__ == "__main__":
    sys.exit(main())
