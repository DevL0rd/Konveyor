#!/usr/bin/env python3
"""KDE's Overview touch borders and hot corners follow the kwinrc edges, the hot corner Konveyor already owns wins, and KDE's own edges come back when the overview is turned off."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = (
    "zoomEnabled=true\noverviewEnabled=true\n"
    "[Windows]\nElectricBorderDelay=0\nElectricBorderCooldown=0\nElectricBorderPushbackPixels=0\n"
    "[Effect-overview]\nBorderActivate=7\n"
)


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_kde_edges.py", timeout=300, extra_kwinrc=KWINRC, global_shortcuts=True)


if __name__ == "__main__":
    sys.exit(main())
