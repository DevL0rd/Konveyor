import os
import time

import dbus
import overview_kit as kit
import overview_pixels as pix
from fakepointer import Held
from kwinsession import marked_lines, qdbus, wait_for
from PIL import Image
from screenshot import RAW_MODES

KEY_META = kit.SUPER
KEY_SHIFT = 42
KEY_S = 31
KEY_PAGE_DOWN = 109
KEY_LEFT = 105
KEY_RIGHT = 106
SCREEN = (1920, 1080)
REGION = (SCREEN[0] - 440, SCREEN[1] - 280, SCREEN[0], SCREEN[1])
SEARCH = (SCREEN[0] * 0.3, SCREEN[1] * 0.6, SCREEN[0], SCREEN[1])
CURSOR_BOX = (12, 18)
CURSOR_PIXELS = 15
SHOWN = 0.08
DELAY = 0.2
AFTER_DELAY = DELAY + 0.35
CHANGED = 10
LINE_WIDTH = 4
LAUNCHER = """registerShortcut("KonveyorMinimapLauncher", "Minimap test launcher", "Meta", function () { print("MINIMAPLAUNCHER|fired"); });"""
STATE = {}


def launcher_count():
    return len(marked_lines("MINIMAPLAUNCHER|"))


def register_launcher(checks):
    script = kit.ROOT / "minimap-launcher.js"
    script.write_text(LAUNCHER)
    script_id = qdbus("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting.loadScript", str(script), "minimap-launcher")
    qdbus("org.kde.KWin", f"/Scripting/Script{script_id}", "org.kde.kwin.Script.run")
    time.sleep(1.0)
    before = launcher_count()
    with Held() as keys:
        keys.send((KEY_META, 1), (KEY_META, 0))
    checks.expect(wait_for(lambda: launcher_count() == before + 1, 5), "a Meta tap fires the modifier-only test shortcut")


def snapshot_with_cursor(name):
    bus = dbus.SessionBus()
    iface = dbus.Interface(bus.get_object("org.kde.KWin.ScreenShot2", "/org/kde/KWin/ScreenShot2"), "org.kde.KWin.ScreenShot2")
    read_fd, write_fd = os.pipe()
    results = iface.CaptureWorkspace(dbus.Dictionary({"native-resolution": True, "include-cursor": True}, signature="sv"), dbus.types.UnixFd(write_fd))
    os.close(write_fd)
    with os.fdopen(read_fd, "rb") as pipe:
        data = pipe.read()
    width, height, stride = int(results["width"]), int(results["height"]), int(results["stride"])
    rows = b"".join(data[y * stride : y * stride + width * 4] for y in range(height))
    image = Image.frombytes("RGBA", (width, height), rows, "raw", RAW_MODES[int(results["format"])])
    image.save(kit.ROOT / f"{name}.png")
    return image


def cursor_pixels(with_cursor, without_cursor, at):
    differing = 0
    for y in range(at[1], at[1] + CURSOR_BOX[1]):
        for x in range(at[0], at[0] + CURSOR_BOX[0]):
            first, second = with_cursor.getpixel((x, y))[:3], without_cursor.getpixel((x, y))[:3]
            differing += max(abs(a - b) for a, b in zip(first, second)) > 48
    return differing


def region_changed(baseline):
    return kit.changed_fraction(baseline, kit.snapshot("minimap"), REGION)


def hold_meta(seconds):
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(seconds)
        shown = region_changed(STATE["baseline"]) > SHOWN
        keys.send((KEY_META, 0))
    return shown


def held_snapshot(name):
    STATE["plain"] = pix.pixels(kit.snapshot(f"{name}-plain"))
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY)
        image = kit.snapshot(name)
        keys.send((KEY_META, 0))
    kit.quiet()
    return image


def minimap_rect(image):
    difference = pix.changed(pix.pixels(image), STATE["plain"], CHANGED)
    solid = ~pix.dilate(~difference, LINE_WIDTH)
    rect = pix.dense_rect(solid, SEARCH)
    if rect is None:
        return None
    return (rect[0] - LINE_WIDTH, rect[1] - LINE_WIDTH, rect[2] + 2 * LINE_WIDTH, rect[3] + 2 * LINE_WIDTH)


def log_count(text):
    with open(os.environ["KONVEYOR_KWIN_LOG"], errors="replace") as log:
        return sum(1 for line in log if text in line)
