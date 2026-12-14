#!/usr/bin/env python3
"""The overview's arrow keys at the edge and held, Enter on an empty workspace, Escape while panning, shift-plus zoom, clicks on a workspace label, the wheel during a press, a second finger, and a config that turns the overview off mid gesture."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_input_more.py", timeout=420, extra_kwinrc=KWINRC, global_shortcuts=True, client="text-client.qml")


if __name__ == "__main__":
    sys.exit(main())
