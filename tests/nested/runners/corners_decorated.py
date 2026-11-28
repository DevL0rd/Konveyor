#!/usr/bin/env python3
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from borderprobe import probe_config, screenshot, settle_to
from checks import Checks, load_config
from kwinsession import frame, wait_for

RADIUS = 32
OUTSIDE = 10
INSIDE = 34
CORNERS = ("top-left", "top-right", "bottom-right", "bottom-left")


def config(radius, clip, ring="off"):
    text = probe_config("", "", ring=ring, radius=radius)
    return text.replace("clip-to-geometry true", f"clip-to-geometry {'true' if clip else 'false'}", 1)


def corner_geometry(name):
    x, y, width, height = (math.floor(value) for value in frame("B"))
    right, bottom = x + width - 1, y + height - 1
    return {
        "top-left": ((x, y), (1, 1)),
        "top-right": ((right, y), (-1, 1)),
        "bottom-right": ((right, bottom), (-1, -1)),
        "bottom-left": ((x, bottom), (1, -1)),
    }[name]


def patch(image, name):
    origin, axes = corner_geometry(name)
    return [[image.getpixel((origin[0] + axes[0] * across, origin[1] + axes[1] * down))
             for across in range(-OUTSIDE, INSIDE)] for down in range(-OUTSIDE, INSIDE)]


def settled_patches(radius, clip, ring="off"):
    load_config(config(radius, clip, ring))
    settle_to("B")
    taken = {}

    def stable():
        nonlocal taken
        image = screenshot()
        current = {name: patch(image, name) for name in CORNERS}
        same = bool(taken) and current == taken
        taken = current
        return same

    wait_for(stable, 20, 0.5)
    return taken


def difference(first, second):
    return max(abs(a - b) for row_a, row_b in zip(first, second) for pixel_a, pixel_b in zip(row_a, row_b) for a, b in zip(pixel_a, pixel_b))


def decoration_keeps_its_corners(checks):
    own = settled_patches(0, False)
    clipped = settled_patches(RADIUS, True)
    for name in CORNERS:
        worst = difference(own[name], clipped[name])
        checks.expect(worst <= 4, f"{name}: radius {RADIUS} with clip-to-geometry leaves the decoration's own corner, shadow and outline as they are (largest channel difference {worst})")
    for name in CORNERS:
        origin, axes = corner_geometry(name)
        image = screenshot()
        inside = image.getpixel((origin[0] + axes[0] * 6, origin[1] + axes[1] * 6))
        checks.expect(inside[3] == 255, f"{name}: no see-through wedge six pixels inside the corner ({inside})")


def ring_follows_the_decoration(checks):
    ring = 'width 8\n        active-color "#ff00ff"\n        inactive-color "#ff00ff"'
    own = settled_patches(0, False, ring)
    clipped = settled_patches(RADIUS, True, ring)
    for name in CORNERS:
        worst = difference(own[name], clipped[name])
        checks.expect(worst <= 4, f"{name}: the focus ring keeps hugging the decoration's corner when the radius is {RADIUS} (largest channel difference {worst})")


if __name__ == "__main__":
    Checks().run(decoration_keeps_its_corners, ring_follows_the_decoration)
