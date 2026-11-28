#!/usr/bin/env python3
"""Overview and zoom survive KDE Zoom unloading, an effect reload, closing a dragged window, an output unplug, a compositor reinitialise and a lock."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_lifecycle.py", timeout=420, extra_kwinrc=KWINRC, global_shortcuts=True, output_count=2, lockscreen=True)


if __name__ == "__main__":
    sys.exit(main())
