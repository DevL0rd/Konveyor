#!/usr/bin/env python3
"""A 4-finger touchscreen spread opens and closes the overview, and a vertical swipe is not a pinch."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "zoom_touchscreen.py", timeout=300, extra_kwinrc=KWINRC, global_shortcuts=True)


if __name__ == "__main__":
    sys.exit(main())
