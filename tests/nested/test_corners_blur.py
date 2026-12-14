#!/usr/bin/env python3
"""Cut a translucent decorated X11 window that asks for blur to a 32 px radius with clip-to-geometry, with KWin's blur effect on, and check the wallpaper behind it stays blurred, the decoration's shadow stays, and the title bar and content corners are cut. Pass a directory to keep the screenshots."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import BREEZE_DECORATION, run_runner

    runner = HERE / "runners" / "corners_blur.py"
    shots = f" {Path(sys.argv[1]).resolve()}" if len(sys.argv) > 1 else ""
    return run_runner(runner, timeout=240, arguments=shots, clients=(), xwayland=True,
                      extra_kwinrc="blurEnabled=true\n" + BREEZE_DECORATION)


if __name__ == "__main__":
    sys.exit(main())
