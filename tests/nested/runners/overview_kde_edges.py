#!/usr/bin/env python3
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks, default_config, load_config
from fakepointer import move, touch
from kwinsession import konveyor_action, qdbus, wait_for

TOP = 0
BOTTOM = 4
TOP_LEFT = 7
TOP_LEFT_POINT = (0, 0)
STILL = 1.0
OVERVIEW_OFF = default_config().replace("overview {\n    on\n", "overview {\n    off\n", 1)
EDGE_DWELL = 0.6


def write_overview(key, value):
    command = ["kwriteconfig6", "--file", "kwinrc", "--group", "Effect-overview", "--key", key, "--notify"]
    subprocess.run([*command, "--delete"] if value is None else [*command, str(value)], check=True)
    qdbus("org.kde.KWin", "/Effects", "org.kde.kwin.Effects.reconfigureEffect", "overview")
    time.sleep(STILL)


def push(corner):
    move(*kit.CENTER, settle=False)
    time.sleep(EDGE_DWELL)
    move(*corner, settle=False)
    time.sleep(EDGE_DWELL)


def swipe_in(x, y, dy):
    touch(1, x, y, 0, dy, steps=10, settle=False)
    time.sleep(STILL)


def opens(checks, gesture, message):
    gesture()
    checks.expect(wait_for(kit.overview_open, 10), message)
    checks.expect("overview" not in kit.kde_effects(), f"{message}: and KDE's own Overview stays closed")
    kit.reset_to_workspace()


def stays_closed(checks, gesture, message):
    gesture()
    checks.expect(not kit.overview_open() and "overview" not in kit.kde_effects(), message)


def touch_borders_follow_kwinrc(checks):
    checks.expect(load_config(default_config()), "the default config loads")
    kit.quiet()
    write_overview("TouchBorderActivate", TOP)
    opens(checks, lambda: swipe_in(960, 0, 300), "a touch swipe from the top edge opens Konveyor's overview")
    write_overview("TouchBorderActivate", BOTTOM)
    stays_closed(checks, lambda: swipe_in(960, 0, 300), "after the touch border moved to the bottom the top edge does nothing")
    opens(checks, lambda: swipe_in(960, 1079, -300), "a touch swipe from the bottom edge opens Konveyor's overview")
    write_overview("TouchBorderActivate", None)
    stays_closed(checks, lambda: swipe_in(960, 1079, -300), "with no touch border configured the bottom edge does nothing")


def hot_corner_wins_the_edge(checks):
    hot = default_config().replace("    hot-corners {\n        off\n    }", "    hot-corners {\n        top-left\n    }")
    checks.expect(load_config(hot), "a config with the top-left hot corner loads")
    write_overview("BorderActivate", TOP_LEFT)
    opens(checks, lambda: push(TOP_LEFT_POINT), "the corner both KDE's edge and Konveyor's hot corner use opens the overview once")
    checks.expect(not kit.overview_open(), "and the overview is closed again after that")
    write_overview("BorderActivate", 1)
    opens(checks, lambda: push((1919, 0)), "the moved KDE edge opens the overview while the hot corner stays on the other corner")
    write_overview("BorderActivate", TOP_LEFT)


def effects_call(method, name):
    return qdbus("org.kde.KWin", "/Effects", f"org.kde.kwin.Effects.{method}", name)


def overview_effect_missing_then_present(checks):
    write_overview("BorderActivate", TOP_LEFT)
    checks.expect(load_config(OVERVIEW_OFF), "a config with the overview off loads")
    effects_call("unloadEffect", "overview")
    checks.expect(wait_for(lambda: effects_call("isEffectLoaded", "overview") == "false", 10), "KDE's Overview effect unloads")
    checks.expect(load_config(default_config()), "the default config loads while KDE's Overview effect is missing")
    time.sleep(STILL)
    stays_closed(checks, lambda: push(TOP_LEFT_POINT), "with no KDE Overview effect the edge does nothing")
    konveyor_action("open-overview")
    checks.expect(kit.settle_overview(True), "open-overview opens Konveyor's overview without KDE's Overview effect")
    kit.key_tap("Q")
    kit.quiet()
    checks.expect(kit.overview_open(), "a key in the overview is not taken for KDE's Overview shortcut when that effect is missing")
    kit.key_tap("Escape")
    checks.expect(kit.settle_overview(False), "Escape closes it")
    checks.expect(effects_call("loadEffect", "overview") == "true", "KDE's Overview effect loads again")
    checks.expect(load_config(OVERVIEW_OFF) and load_config(default_config()), "the config is loaded off and on again")
    time.sleep(STILL)
    opens(checks, lambda: push(TOP_LEFT_POINT), "the reloaded KDE Overview's edge opens Konveyor's overview once the overview is turned on again")


def turned_off_gives_the_edges_back(checks):
    write_overview("TouchBorderActivate", TOP)
    checks.expect(load_config(OVERVIEW_OFF), "a config with the overview off loads")
    time.sleep(STILL)
    swipe_in(960, 0, 300)
    checks.expect(wait_for(lambda: "overview" in kit.kde_effects(), 10), "the touch swipe from the top edge opens KDE's Overview again")
    kit.key_tap("Escape")
    wait_for(lambda: "overview" not in kit.kde_effects(), 10)
    checks.expect(load_config(default_config()), "the default config is back")
    write_overview("TouchBorderActivate", None)


if __name__ == "__main__":
    Checks().run(touch_borders_follow_kwinrc, hot_corner_wins_the_edge, overview_effect_missing_then_present, turned_off_gives_the_edges_back)
