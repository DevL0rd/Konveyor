#!/usr/bin/env python3
import math
import os
import statistics
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from borderprobe import probe_config, screenshot, settle_to
from checks import Checks, load_config
from kwinsession import CLIENTS, frame, managed_titles, run_script, wait_for

RADIUS = 32
CUT = 4
PATCH = 80
SHADOW_DEPTH = 6
TITLE = "Blur"
SHOTS = Path(sys.argv[1]) if len(sys.argv) > 1 else None


def config(clip):
    text = probe_config("", "", radius=RADIUS)
    return text.replace("clip-to-geometry true", f"clip-to-geometry {'true' if clip else 'false'}", 1)


def luminance(pixel):
    return 0.2126 * pixel[0] + 0.7152 * pixel[1] + 0.0722 * pixel[2]


def patch(image, left, top, width, height):
    return [luminance(image.getpixel((x, y))) for y in range(top, top + height) for x in range(left, left + width)]


def distance(first, second):
    return math.dist(first[:3], second[:3])


def desktop_drawn():
    return bool(run_script('for (const w of workspace.stackingOrder) { if (w.desktopWindow) { print("MARK|desktop"); } }'))


def detailed_wallpaper():
    image = screenshot()
    middle = (image.width // 2 - PATCH // 2, image.height // 2 - PATCH // 2)
    return image if statistics.pstdev(patch(image, *middle, PATCH, PATCH)) > 20 else None


def save(image, name):
    if SHOTS:
        SHOTS.mkdir(parents=True, exist_ok=True)
        image.save(SHOTS / f"{name}.png")


def settled(clip):
    load_config(config(clip))
    settle_to(TITLE)
    taken = {}

    def stable():
        nonlocal taken
        image = screenshot()
        geometry = tuple(math.floor(value) for value in frame(TITLE))
        x, y, width, height = geometry
        probe = [image.getpixel((x + width // 2, y + CUT)), image.getpixel((x + CUT, y + CUT)), image.getpixel((x + width // 2, y + height // 2))]
        current = (geometry, probe, image)
        same = bool(taken) and current[:2] == taken[:2]
        taken = current
        return same

    wait_for(stable, 20, 0.5)
    geometry, _, image = taken
    save(image, f"clip-{'on' if clip else 'off'}")
    return geometry, image


def measure(geometry, image, bare):
    x, y, width, height = geometry
    left, top = x + width // 2 - PATCH // 2, y + height // 2 - PATCH // 2
    through = statistics.pstdev(patch(image, left, top, PATCH, PATCH))
    behind = statistics.pstdev(patch(bare, left, top, PATCH, PATCH))
    below = y + height + 2
    shadowed = statistics.fmean(patch(image, x + width // 4, below, width // 2, SHADOW_DEPTH))
    plain = statistics.fmean(patch(bare, x + width // 4, below, width // 2, SHADOW_DEPTH))
    title = image.getpixel((x + width // 2, y + CUT))
    corners = {}
    for name, (cx, cy) in {"top-left": (x + CUT, y + CUT), "top-right": (x + width - 1 - CUT, y + CUT),
                           "bottom-left": (x + CUT, y + height - 1 - CUT), "bottom-right": (x + width - 1 - CUT, y + height - 1 - CUT)}.items():
        corners[name] = (image.getpixel((cx, cy)), bare.getpixel((cx, cy)))
    result = {"frame": geometry, "detail through the window": through, "detail of the bare wallpaper": behind,
              "blur ratio": through / behind, "shadow ratio": shadowed / plain, "title": title, "corners": corners,
              "content": image.getpixel((x + width // 2, y + height // 2))}
    for key, value in result.items():
        print(f"  {key}: {value}")
    return result


def blurred_and_shadowed(checks, measured, what):
    checks.expect(measured["blur ratio"] < 0.2,
                  f"{what}: the wallpaper behind the translucent window is blurred (detail {measured['blur ratio']:.3f} of the bare wallpaper)")
    checks.expect(measured["shadow ratio"] < 0.9,
                  f"{what}: the decoration's shadow darkens the wallpaper under the window ({measured['shadow ratio']:.3f} of the bare wallpaper)")


def blur_and_shadow_stay(checks):
    log = open(os.environ["KONVEYOR_KWIN_LOG"], "a")
    subprocess.Popen(["qml6", str(CLIENTS / "detail-wallpaper-client.qml")], stdout=log, stderr=subprocess.STDOUT)
    checks.expect(wait_for(desktop_drawn, 60), "the detailed wallpaper opened")
    bare = wait_for(detailed_wallpaper, 30, 0.5)
    checks.expect(bool(bare), "the detailed wallpaper painted its speckles")
    save(bare, "wallpaper")
    subprocess.Popen(["python3", str(CLIENTS / "x11-blur-client.py"), TITLE], stdout=log, stderr=subprocess.STDOUT)
    checks.expect(wait_for(lambda: TITLE in managed_titles(), 60), "the translucent X11 window joined the layout")

    print("clip-to-geometry off:")
    uncut = measure(*settled(False), bare)
    blurred_and_shadowed(checks, uncut, "without clip-to-geometry")
    for name in ("top-left", "top-right"):
        checks.expect(distance(uncut["corners"][name][0], uncut["title"]) < 24,
                      f"without clip-to-geometry the title bar fills the {name} corner {CUT} px in ({uncut['corners'][name][0]})")

    print("clip-to-geometry on:")
    cut = measure(*settled(True), bare)
    blurred_and_shadowed(checks, cut, f"radius {RADIUS} with clip-to-geometry")
    checks.expect(distance(cut["content"], uncut["content"]) < 24,
                  f"the blurred content looks the same with and without the cut ({cut['content']} against {uncut['content']})")
    for name in ("top-left", "top-right", "bottom-left", "bottom-right"):
        shown, behind = cut["corners"][name]
        own = uncut["corners"][name][0]
        checks.expect(distance(shown, own) > 24 and distance(shown, behind) < 48,
                      f"{name}: the window is cut {CUT} px in, the corner shows the wallpaper and shadow behind it ({shown}, the window's own pixel {own}, "
                      f"bare wallpaper {behind})")

if __name__ == "__main__":
    Checks().run(blur_and_shadow_stay)
