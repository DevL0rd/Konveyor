#!/usr/bin/env python3
"""Clicks, the backdrop, Escape, arrows and Enter, typed letters, the wheel, dragging a window to another workspace and reordering cards in the overview."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_interact.py", timeout=420, extra_kwinrc=KWINRC, global_shortcuts=True, client="text-client.qml")


if __name__ == "__main__":
    sys.exit(main())
