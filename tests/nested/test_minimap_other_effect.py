#!/usr/bin/env python3
"""The minimap stays hidden while another fullscreen effect is active and shows again afterwards."""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "windowviewEnabled=true\nzoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(
        HERE / "runners" / "minimap_other_effect.py",
        timeout=580,
        extra_kwinrc=KWINRC,
        global_shortcuts=True,
        output_count=2,
        clients=(),
    )


if __name__ == "__main__":
    sys.exit(main())
