#!/usr/bin/env python3
"""Unloading and loading KDE's Overview and Zoom effects again, without a config reload, hands KDE's Overview edges to Konveyor's overview again and brings the magnifier back."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = (
    "zoomEnabled=true\noverviewEnabled=true\n"
    "[Windows]\nElectricBorderDelay=0\nElectricBorderCooldown=0\nElectricBorderPushbackPixels=0\n"
    "[Effect-overview]\nBorderActivate=7\nTouchBorderActivate=0\n"
)


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "kde_effects_reload.py", timeout=400, extra_kwinrc=KWINRC, global_shortcuts=True)


if __name__ == "__main__":
    sys.exit(main())
