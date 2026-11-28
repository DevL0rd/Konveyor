#!/usr/bin/env python3
"""Round Breeze decorated windows to a 32 px clip radius and check each corner stays exactly the decoration's own shape, with no see-through wedge between content, title bar, outline and shadow."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import BREEZE_DECORATION, run_runner

    return run_runner(HERE / "runners" / "corners_decorated.py", timeout=180, extra_kwinrc=BREEZE_DECORATION)


if __name__ == "__main__":
    sys.exit(main())
