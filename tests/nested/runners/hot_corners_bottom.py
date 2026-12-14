#!/usr/bin/env python3
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from checks import Checks
from hot_corners import overview_becomes, push

BOTTOM_LEFT = (0, 1079)
BOTTOM_RIGHT = (1919, 1079)
TOP_RIGHT = (1919, 0)


def bottom_corners(checks):
    checks.expect(overview_becomes(False), "the overview starts closed")
    for name, corner in (("bottom-left", BOTTOM_LEFT), ("bottom-right", BOTTOM_RIGHT)):
        push(corner)
        checks.expect(overview_becomes(True), f"the {name} hot corner opens the overview")
        push(corner)
        checks.expect(overview_becomes(False), f"the {name} hot corner closes it again")


def unreserved_corner(checks):
    push(TOP_RIGHT)
    checks.expect(overview_becomes(False), "a corner that is not listed in the hot corners does nothing")


if __name__ == "__main__":
    Checks().run(bottom_corners, unreserved_corner)
