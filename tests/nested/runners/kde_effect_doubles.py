#!/usr/bin/env python3
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks, default_config, load_config
from fakepointer import move, wheel
from kwinsession import open_client, wait_for
from overview_kde_edges import STILL, TOP_LEFT_POINT, effects_call, push, stays_closed


def log_count(text):
    return Path(os.environ["KONVEYOR_KWIN_LOG"]).read_text(errors="replace").count(text)


def logged(text, before=0):
    return wait_for(lambda: log_count(text) > before, 10)


def load_double(name):
    if effects_call("isEffectLoaded", name) == "true":
        effects_call("unloadEffect", name)
        wait_for(lambda: effects_call("isEffectLoaded", name) == "false", 10)
    return effects_call("loadEffect", name) == "true"


def notch_in():
    move(*kit.CENTER)
    wheel(0, -15, kit.ZOOM_MODIFIERS)
    kit.quiet()


def setup(checks):
    checks.expect(load_config(default_config()), "the default config loads")
    kit.quiet()
    checks.expect(not kit.status()["kde_overview"] and not kit.status()["kde_zoom"], "neither KDE's Overview nor KDE Zoom is loaded")


def overview_without_its_state(checks):
    checks.expect(load_double("overview"), "an Overview effect without KDE's Overview state loads")
    checks.expect(logged("has no state named"), "the overview reports that this Overview effect cannot be redirected")
    time.sleep(STILL)
    stays_closed(checks, lambda: push(TOP_LEFT_POINT), "its configured edge is not taken for Konveyor's overview")
    effects_call("unloadEffect", "overview")


def turns_off(checks, caption, message, why):
    if caption:
        open_client(caption)
    before = log_count(message)
    checks.expect(load_double("zoom"), f"the Zoom effect loads with the {caption or 'A'} window active")
    notch_in()
    checks.expect(logged(message, before), f"the magnifier band turns off when {why}")
    kit.reset_to_workspace()


def zoom_doubles(checks):
    turns_off(checks, None, "KDE Zoom refused its zoomTo call", "KDE Zoom refuses zoomTo")
    turns_off(checks, "one", "does not exceed 1", "KDE Zoom's zoom factor does not exceed 1")
    turns_off(checks, "nan", "KDE Zoom's zoomFactor is not a number", "KDE Zoom's zoom factor and target are not numbers")
    turns_off(checks, "text", "KDE Zoom's zoomFactor is not a number", "KDE Zoom's zoom factor is text")
    turns_off(checks, "target", "KDE Zoom's targetZoom is not a number", "KDE Zoom's target is not a number")


if __name__ == "__main__":
    Checks().run(setup, overview_without_its_state, zoom_doubles)
