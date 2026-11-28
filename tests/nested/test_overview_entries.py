#!/usr/bin/env python3
"""Mod+W, the KDE shortcut and edges, the 4-finger swipe, taps and hot corners all reach Konveyor's overview and never paint KDE's."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = (
    "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"
    "[Windows]\nElectricBorderDelay=0\nElectricBorderCooldown=0\nElectricBorderPushbackPixels=0\n"
    "[Effect-overview]\nBorderActivate=7\n"
)


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_entries.py", timeout=300, extra_kwinrc=KWINRC, global_shortcuts=True)


if __name__ == "__main__":
    sys.exit(main())
