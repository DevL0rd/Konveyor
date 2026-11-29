#!/usr/bin/env python3
"""Every way in and out of the overview leaves every real window where it was, and each explicit action (landing, clicking a window, dragging one) changes only what it should."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_integrity.py", timeout=580, extra_kwinrc=KWINRC, global_shortcuts=True, output_count=2, clients=())


if __name__ == "__main__":
    sys.exit(main())
