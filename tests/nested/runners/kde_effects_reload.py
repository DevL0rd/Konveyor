#!/usr/bin/env python3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks, default_config, load_config
from fakepointer import move, wheel
from kwinsession import wait_for
from overview_kde_edges import STILL, TOP_LEFT_POINT, effects_call, opens, push, stays_closed, swipe_in


def loaded(name, expected):
    return wait_for(lambda: effects_call("isEffectLoaded", name) == ("true" if expected else "false"), 10)


def reload_in_one_go(name):
    effects_call("toggleEffect", name)
    effects_call("toggleEffect", name)
    return loaded(name, True)


def magnifies():
    move(*kit.CENTER)
    wheel(0, -15, kit.ZOOM_MODIFIERS)
    kit.quiet()
    active = wait_for(lambda: "zoom" in kit.kde_effects(), 10)
    wheel(0, 15, kit.ZOOM_MODIFIERS)
    wait_for(lambda: "zoom" not in kit.kde_effects(), 20)
    kit.quiet()
    kit.reset_to_workspace()
    return active


def setup(checks):
    checks.expect(load_config(default_config()), "the default config loads")
    kit.quiet()
    checks.expect(kit.status()["kde_overview"] and kit.status()["kde_zoom"], "KDE's Overview and Zoom effects are loaded")
    opens(checks, lambda: push(TOP_LEFT_POINT), "KDE's Overview edge opens Konveyor's overview")
    opens(checks, lambda: swipe_in(960, 0, 300), "KDE's Overview touch border opens Konveyor's overview")
    checks.expect(magnifies(), "a notch in magnifies through KDE Zoom")


def full_swipe_opens_once(checks):
    swipe_in(960, 0, 700)
    kit.quiet()
    checks.expect(kit.overview_open(), "a full-length swipe from KDE's Overview touch border leaves Konveyor's overview open")
    checks.expect("overview" not in kit.kde_effects(), "and KDE's own Overview stays closed")
    kit.reset_to_workspace()


def overview_unloaded_then_loaded(checks):
    effects_call("unloadEffect", "overview")
    checks.expect(loaded("overview", False), "KDE's Overview effect unloads")
    time.sleep(STILL)
    stays_closed(checks, lambda: push(TOP_LEFT_POINT), "with KDE's Overview unloaded and no config reload, its edge does nothing")
    stays_closed(checks, lambda: swipe_in(960, 0, 300), "and its touch border does nothing")
    checks.expect(effects_call("loadEffect", "overview") == "true", "KDE's Overview effect loads again")
    time.sleep(STILL)
    opens(checks, lambda: push(TOP_LEFT_POINT), "the loaded KDE Overview's edge opens Konveyor's overview without a config reload")
    opens(checks, lambda: swipe_in(960, 0, 300), "and so does its touch border")


def overview_reloaded(checks):
    checks.expect(reload_in_one_go("overview"), "KDE's Overview effect is unloaded and loaded in one go")
    time.sleep(STILL)
    opens(checks, lambda: push(TOP_LEFT_POINT), "the reloaded KDE Overview's edge opens Konveyor's overview")
    opens(checks, lambda: swipe_in(960, 0, 300), "and so does its touch border")


def zoom_unloaded_then_loaded(checks):
    effects_call("unloadEffect", "zoom")
    checks.expect(loaded("zoom", False), "KDE Zoom unloads")
    move(*kit.CENTER)
    wheel(0, -15, kit.ZOOM_MODIFIERS)
    kit.quiet()
    checks.expect(not kit.overview_open() and "zoom" not in kit.kde_effects(), "a notch in changes nothing while KDE Zoom is unloaded")
    checks.expect(effects_call("loadEffect", "zoom") == "true", "KDE Zoom loads again")
    checks.expect(magnifies(), "a notch in magnifies through the loaded KDE Zoom without a config reload")


def zoom_reloaded(checks):
    checks.expect(reload_in_one_go("zoom"), "KDE Zoom is unloaded and loaded in one go")
    checks.expect(magnifies(), "a notch in magnifies through the reloaded KDE Zoom")


if __name__ == "__main__":
    Checks().run(setup, full_swipe_opens_once, overview_unloaded_then_loaded, overview_reloaded, zoom_unloaded_then_loaded, zoom_reloaded)
