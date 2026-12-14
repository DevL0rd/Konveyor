#!/usr/bin/env python3
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import seams
import virtualtouchpad as touchpad
from checks import Checks, default_config, load_config
from fakepointer import move, touch
from kwinsession import konveyor_action, qdbus, wait_for

TOP_LEFT = (0, 0)
TOP_RIGHT = (1919, 0)
EDGE_DWELL = 0.6
STILL = 1.0


def open_now():
    return wait_for(kit.overview_open, 20) and kit.quiet()


def closed_now():
    return wait_for(lambda: not kit.overview_open(), 20) and kit.quiet()


def round_trip(checks, label, open_, close_):
    kit.start_recording()
    open_()
    checks.expect(open_now(), f"{label} opens Konveyor's overview")
    kit.finish_recording()
    checks.expect("overview" not in kit.kde_effects(), f"{label}: KDE's Overview is not active")
    time.sleep(STILL)
    checks.expect(kit.overview_open(), f"{label}: the handler ran once, the overview is still open")
    close_()
    checks.expect(closed_now(), f"{label} closes it")


def push(corner):
    move(*kit.CENTER, settle=False)
    time.sleep(EDGE_DWELL)
    move(*corner, settle=False)
    time.sleep(EDGE_DWELL)


def invoke_overview_shortcut():
    qdbus("org.kde.kglobalaccel", "/component/kwin", "org.kde.kglobalaccel.Component.invokeShortcut", "Overview")


def keyboard_and_shortcut(checks):
    round_trip(checks, "Mod+W", lambda: kit.key_tap("Super", "W"), lambda: kit.key_tap("Super", "W"))
    round_trip(checks, "invokeShortcut Overview", invoke_overview_shortcut, lambda: invoke_overview_shortcut())
    kit.start_recording()
    kit.key_tap("Super", "W")
    open_now()
    trace = kit.finish_recording()
    checks.expect(not any(frame["kde_zoom_active"] for frame in trace) and all(frame["kde_target"] == 1.0 for frame in trace), "the overview does not touch KDE Zoom")
    kit.key_tap("Super", "W")
    closed_now()


def screen_edge(checks):
    round_trip(checks, "the KDE edge top-left", lambda: push(TOP_LEFT), lambda: push(TOP_LEFT))
    subprocess.run(["kwriteconfig6", "--file", "kwinrc", "--group", "Effect-overview", "--key", "BorderActivate", "1"], check=True)
    qdbus("org.kde.KWin", "/Effects", "org.kde.kwin.Effects.reconfigureEffect", "overview")
    time.sleep(STILL)
    push(TOP_LEFT)
    checks.expect(not kit.overview_open() and "overview" not in kit.kde_effects(), "after the edge moved, top-left does nothing")
    round_trip(checks, "the moved KDE edge (top-right)", lambda: push(TOP_RIGHT), lambda: push(TOP_RIGHT))


def four_finger_swipe(checks):
    for label, config in (
        ("with window swipes on", default_config()),
        ("with window swipes off", default_config().replace('window-vertical-swipe "move-window"', 'window-vertical-swipe "off"').replace('window-horizontal-swipe "consume-or-expel"', 'window-horizontal-swipe "off"')),
    ):
        checks.expect(load_config(config), f"the config {label} loads")
        kit.quiet()
        seen = []
        touchpad.swipe(4, dy=-400, steps=20)
        for _ in range(10):
            seen.extend(kit.kde_effects())
            time.sleep(0.1)
        checks.expect("overview" not in seen, f"a 4-finger swipe up {label}: KDE's Overview is never started")
        kit.reset_to_workspace()
    checks.expect(load_config(default_config()), "the default config is back")


def tap_and_hot_corner(checks):
    config = default_config().replace('four-finger-tap "kontrol-panel"', 'four-finger-tap "toggle-overview"')
    checks.expect(load_config(config), "a config with the 4-finger tap on the overview loads")
    round_trip(checks, "a 4-finger touchscreen tap", lambda: touch(4, *kit.CENTER, radius=60, steps=1, hold_ms=40, settle=False), lambda: touch(4, *kit.CENTER, radius=60, steps=1, hold_ms=40, settle=False))
    hot = default_config().replace("    hot-corners {\n        off\n    }", "    hot-corners {\n        top-left\n    }")
    checks.expect(load_config(hot), "a config with the top-left hot corner loads")
    round_trip(checks, "Konveyor's own hot corner", lambda: push(TOP_LEFT), lambda: push(TOP_LEFT))
    load_config(default_config())


def handed_back_when_off(checks):
    off = default_config().replace("overview {\n    on\n", "overview {\n    off\n", 1)
    checks.expect(load_config(off), "a config with the overview off loads")
    kit.start_recording()
    kit.key_tap("Super", "W")
    checks.expect(wait_for(lambda: "overview" in kit.kde_effects(), 20), "Meta+W opens KDE's own Overview when Konveyor's is off")
    time.sleep(STILL)
    trace = kit.finish_recording()
    checks.expect(bool(trace) and not kit.entered(trace), f"Konveyor's overview stays closed ({len(kit.entered(trace))} of {len(trace)} frames zoomed out)")
    konveyor_action("open-overview")
    time.sleep(STILL)
    checks.expect("overview" in kit.kde_effects(), "open-overview leaves KDE's open Overview open")
    konveyor_action("close-overview")
    checks.expect(wait_for(lambda: "overview" not in kit.kde_effects(), 20), "close-overview closes KDE's Overview")
    konveyor_action("close-overview")
    time.sleep(STILL)
    checks.expect("overview" not in kit.kde_effects(), "close-overview leaves KDE's closed Overview closed")
    konveyor_action("open-overview")
    checks.expect(wait_for(lambda: "overview" in kit.kde_effects(), 20), "open-overview opens KDE's Overview")
    kit.key_tap("Super", "W")
    checks.expect(wait_for(lambda: "overview" not in kit.kde_effects(), 20), "Meta+W closes KDE's Overview again")
    qdbus("org.kde.KWin", "/Effects", "org.kde.kwin.Effects.unloadEffect", "overview")
    checks.expect(wait_for(lambda: "overview" not in loaded_effects(), 10), "KDE's Overview effect unloads")
    kit.key_tap("Super", "W")
    time.sleep(STILL)
    checks.expect("overview" not in kit.kde_effects() and not kit.overview_open(), "with no Overview effect loaded and Konveyor's off Meta+W opens nothing")
    checks.expect(qdbus("org.kde.KWin", "/Effects", "org.kde.kwin.Effects.loadEffect", "overview") == "true", "KDE's Overview effect loads again")
    time.sleep(STILL)
    subprocess.run(["kwriteconfig6", "--file", "kwinrc", "--group", "Effect-overview", "--key", "BorderActivate", "7"], check=True)
    qdbus("org.kde.KWin", "/Effects", "org.kde.kwin.Effects.reconfigureEffect", "overview")
    time.sleep(STILL)
    push(TOP_LEFT)
    checks.expect(wait_for(lambda: "overview" in kit.kde_effects(), 20), "the KDE edge opens KDE's Overview again")
    kit.key_tap("Escape")
    wait_for(lambda: "overview" not in kit.kde_effects(), 20)
    load_config(default_config())


def loaded_effects():
    return qdbus("org.kde.KWin", "/Effects", "org.freedesktop.DBus.Properties.Get", "org.kde.kwin.Effects", "loadedEffects").split()


def setup(checks):
    touchpad.add()
    checks.expect(kit.status()["enabled"], "the overview is on")
    checks.expect(seams.frames() == [], "nothing is recorded before recording starts")


if __name__ == "__main__":
    Checks().run(setup, keyboard_and_shortcut, screen_edge, four_finger_swipe, tap_and_hot_corner, handed_back_when_off)
