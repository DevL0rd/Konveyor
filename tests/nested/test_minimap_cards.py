#!/usr/bin/env python3
"""The expanding minimap draws its card with a vignette alone, a backdrop without blur and a backdrop that only tints."""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(
        HERE / "runners" / "minimap_cards.py",
        timeout=580,
        extra_kwinrc=KWINRC,
        global_shortcuts=True,
        output_count=2,
        clients=(),
    )


if __name__ == "__main__":
    sys.exit(main())
