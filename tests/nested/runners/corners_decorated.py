#!/usr/bin/env python3
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from borderprobe import probe_config, screenshot, settle_to
from checks import Checks, load_config
from kwinsession import frame, wait_for
from screenshot import close

RADIUS = 32
RING = 8
MAGENTA = (255, 0, 255)
TOLERANCE = 48
CORNERS = ("top-left", "top-right", "bottom-right", "bottom-left")
CUT = 4
OUTSIDE = -3
INSIDE = 14
RING_MIDDLE = 6
DIAGONAL = range(-RING - 2, INSIDE + 1)
MODE = sys.argv[1]
SHOTS = Path(sys.argv[2]) if len(sys.argv) > 2 else None


def config(clip, ring="off"):
    text = probe_config("", "", ring=ring, radius=RADIUS)
    return text.replace("clip-to-geometry true", f"clip-to-geometry {'true' if clip else 'false'}", 1)


def corner_point(geometry, name, across, down):
    x, y, width, height = geometry
    right, bottom = x + width - 1, y + height - 1
    origin, axes = {
        "top-left": ((x, y), (1, 1)),
        "top-right": ((right, y), (-1, 1)),
        "bottom-right": ((right, bottom), (-1, -1)),
        "bottom-left": ((x, bottom), (1, -1)),
    }[name]
    return origin[0] + axes[0] * across, origin[1] + axes[1] * down


def sample(image, geometry):
    x, y, width, height = geometry
    pixels = {"center": image.getpixel((x + width // 2, y + height // 2)), "title": image.getpixel((x + width // 2, y + CUT))}
    for name in CORNERS:
        for label, offset in (("cut", CUT), ("outside", OUTSIDE), ("inside", INSIDE), ("ring", RING_MIDDLE)):
            pixels[f"{name} {label}"] = image.getpixel(corner_point(geometry, name, offset, offset))
        pixels[f"{name} diagonal"] = tuple(image.getpixel(corner_point(geometry, name, offset, offset)) for offset in DIAGONAL)
    return pixels


def settled(clip, ring="off", shot=None):
    load_config(config(clip, ring))
    settle_to("B")
    taken = {}

    def stable():
        nonlocal taken
        image = screenshot()
        geometry = tuple(math.floor(value) for value in frame("B"))
        current = (geometry, sample(image, geometry), image)
        same = bool(taken) and current[:2] == taken[:2]
        taken = current
        return same

    wait_for(stable, 20, 0.5)
    geometry, pixels, image = taken
    if SHOTS and shot:
        SHOTS.mkdir(parents=True, exist_ok=True)
        image.save(SHOTS / f"{MODE}-{shot}.png")
    print(f"{shot}: frame {geometry}")
    for key, value in pixels.items():
        print(f"  {key}: {value}")
    return pixels


def behind(pixel, shadow):
    return pixel[:3] == (0, 0, 0) and pixel[3] < 128 if shadow else pixel[3] == 0


def expect_cut(checks, pixels, what, shadow=False):
    seen = "only the decoration's shadow" if shadow else "nothing"
    for key in ("center", "title"):
        checks.expect(pixels[key][3] == 255, f"{what}: the window's {key} stays opaque ({pixels[key]})")
    for name in CORNERS:
        checks.expect(behind(pixels[f"{name} cut"], shadow),
                      f"{what}: {name} shows {seen} {CUT} px in from the corner, outside the {RADIUS} px shape ({pixels[f'{name} cut']})")
        checks.expect(behind(pixels[f"{name} outside"], shadow),
                      f"{what}: {name} shows {seen} {-OUTSIDE} px past the corner, no outline or title bar sticks out ({pixels[f'{name} outside']})")
        checks.expect(pixels[f"{name} inside"][3] == 255,
                      f"{what}: {name} stays opaque {INSIDE} px in, inside the {RADIUS} px shape ({pixels[f'{name} inside']})")


def decorated_window_is_cut(checks):
    uncut = settled(False, shot="clip-off")
    for name in ("top-left", "top-right"):
        checks.expect(uncut[f"{name} cut"][3] == 255,
                      f"without clip-to-geometry the title bar fills the {name} corner {CUT} px in ({uncut[f'{name} cut']})")
    expect_cut(checks, settled(True, shot="clip-on"), f"radius {RADIUS} with clip-to-geometry", shadow=True)


def undecorated_window_is_cut(checks):
    expect_cut(checks, settled(True, shot="clip-on"), f"radius {RADIUS} with clip-to-geometry")


def magenta_ring():
    return f'width {RING}\n        active-color "#ff00ff"\n        inactive-color "#ff00ff"'


def ring_follows_the_decoration_without_clip(checks):
    pixels = settled(False, magenta_ring(), shot="ring-clip-off")
    for name in CORNERS:
        diagonal = pixels[f"{name} diagonal"]
        ring = [index for index, pixel in enumerate(diagonal) if close(pixel, MAGENTA, TOLERANCE)]
        checks.expect(bool(ring), f"without clip-to-geometry the focus ring crosses the {name} corner's diagonal ({diagonal})")
        if not ring:
            continue
        poking = [DIAGONAL[index] for index in range(ring[0]) if diagonal[index][3] == 255]
        checks.expect(not poking,
                      f"without clip-to-geometry no square {name} window corner pokes through the ring, opaque at {poking} px in before the ring")
        checks.expect(diagonal[-1][3] == 255 and not close(diagonal[-1], MAGENTA, TOLERANCE),
                      f"without clip-to-geometry the window fills its {name} corner {INSIDE} px in ({diagonal[-1]})")


def ring_follows_the_cut(checks):
    pixels = settled(True, magenta_ring(), shot="ring")
    for name in CORNERS:
        middle = pixels[f"{name} ring"]
        checks.expect(close(middle, MAGENTA, TOLERANCE),
                      f"{name}: the focus ring follows the {RADIUS} px shape, {RING_MIDDLE} px in from the frame corner ({middle})")
        corner = pixels[f"{name} outside"]
        checks.expect(not close(corner, MAGENTA, TOLERANCE) or corner[3] == 0,
                      f"{name}: the focus ring has no square corner {-OUTSIDE} px past the frame corner ({corner})")


if __name__ == "__main__":
    if MODE == "decorated":
        Checks().run(decorated_window_is_cut, ring_follows_the_cut, ring_follows_the_decoration_without_clip)
    elif MODE == "undecorated":
        Checks().run(undecorated_window_is_cut, ring_follows_the_cut)
    else:
        raise SystemExit(f"unknown mode {MODE!r}: expected decorated or undecorated")
