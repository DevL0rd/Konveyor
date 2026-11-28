#!/usr/bin/env python3
"""A 4-finger pinch both ways, past 1 through KDE Zoom, Meta+Ctrl two-finger scroll, and the return workspace under the pointer."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "zoom_touchpad.py", timeout=300, extra_kwinrc=KWINRC, global_shortcuts=True)


if __name__ == "__main__":
    sys.exit(main())
