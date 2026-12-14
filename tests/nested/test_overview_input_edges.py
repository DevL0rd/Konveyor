#!/usr/bin/env python3
"""The overview's debug actions, other mouse buttons, keyboard zoom and its key repeat, the edge chevrons and touch taps and drags."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_input_edges.py", timeout=420, extra_kwinrc=KWINRC, global_shortcuts=True, client="text-client.qml")


if __name__ == "__main__":
    sys.exit(main())
