#!/usr/bin/env python3
"""Stand-ins for KDE's Overview and Zoom effects that lack what Konveyor needs: an Overview without its state is not redirected, and a Zoom that refuses zoomTo, reports a zoom factor of 1 or reports a factor or target that is not a number turns the magnifier band off."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

DOUBLES = HERE / "doubles" / "kwin-effects"
KWINRC = (
    "zoomEnabled=false\noverviewEnabled=false\n"
    "[Windows]\nElectricBorderDelay=0\nElectricBorderCooldown=0\nElectricBorderPushbackPixels=0\n"
    "[Effect-overview]\nBorderActivate=7\n"
)


def double_files():
    return {f"data/kwin/effects/{path.relative_to(DOUBLES)}": path.read_text() for path in DOUBLES.rglob("*") if path.is_file()}


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "kde_effect_doubles.py", timeout=300, extra_kwinrc=KWINRC, global_shortcuts=True, files=double_files())


if __name__ == "__main__":
    sys.exit(main())
