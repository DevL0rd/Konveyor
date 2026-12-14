#!/usr/bin/env python3
"""Keyboard switches move like a swipe with both workspaces painted and Slide quiet, KDE pager switches still slide, and the ring modes load."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\nslideEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "workspace_transition.py", timeout=420, extra_kwinrc=KWINRC, global_shortcuts=True, force_animations=True)


if __name__ == "__main__":
    sys.exit(main())
