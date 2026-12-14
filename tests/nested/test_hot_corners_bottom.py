#!/usr/bin/env python3
"""The bottom-left and bottom-right hot corners toggle the overview and a corner that is not listed does nothing."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

INSTANT_EDGES = """
[Windows]
ElectricBorderDelay=0
ElectricBorderCooldown=0
ElectricBorderPushbackPixels=0
"""


def main():
    from nested import REPO, run_runner

    config = (REPO / "data" / "default-config.kdl").read_text()
    corners = config.replace("hot-corners {\n        off\n    }", "hot-corners {\n        bottom-left\n        bottom-right\n    }")
    if corners == config:
        print("the default config no longer has the hot-corners block this test rewrites")
        return 1
    return run_runner(HERE / "runners" / "hot_corners_bottom.py", timeout=240, config_kdl=corners, extra_kwinrc=INSTANT_EDGES, global_shortcuts=True)


if __name__ == "__main__":
    sys.exit(main())
