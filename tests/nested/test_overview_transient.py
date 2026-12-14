#!/usr/bin/env python3
"""The overview opens and closes over a managed window that has transient, modal, popup and layer-shell windows open."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_transient.py", timeout=300, extra_kwinrc=KWINRC, global_shortcuts=True, output_count=2)


if __name__ == "__main__":
    sys.exit(main())
