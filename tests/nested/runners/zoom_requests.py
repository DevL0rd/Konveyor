#!/usr/bin/env python3
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import seams
import virtualtouchpad as touchpad
from checks import Checks, default_config, load_config
from fakepointer import move, wheel
from kwinsession import konveyor_action, open_client, qdbus, run_script, wait_for

EFFECTS = ("org.kde.KWin", "/Effects")


def effects_call(method, name):
    return qdbus(*EFFECTS, f"org.kde.kwin.Effects.{method}", name)


def magnify():
    wheel(0, -15, kit.ZOOM_MODIFIERS)
    kit.quiet()
    return wait_for(lambda: "zoom" in kit.kde_effects(), 10)


def zoom_ended():
    return wait_for(lambda: "zoom" not in kit.kde_effects(), 20)


def setup(checks):
    status = kit.status()
    checks.expect(status["enabled"] and status["kde_zoom"] and status["opengl"], f"the overview, KDE Zoom and OpenGL are available ({status})")
    touchpad.add()
    open_client("A")
    move(*kit.CENTER)
    kit.quiet()


def open_while_magnified(checks):
    kit.start_recording()
    checks.expect(magnify(), "a notch in magnifies through KDE Zoom")
    konveyor_action("open-overview")
    checks.expect(kit.settle_overview(True), "opening the overview while KDE Zoom magnifies waits for the magnifier and then opens it")
    trace = kit.finish_recording()
    checks.expect(zoom_ended(), "KDE Zoom went back to 1 before the overview opened")
    checks.expect(any(frame["kde_zoom_active"] for frame in trace), "KDE Zoom was active while the request waited")
    checks.expect(any(frame["phase"] == "awaiting-kde-rest" for frame in trace) or kit.rest_u(trace) < -0.1, f"the overview came to rest below the workspace (u={kit.rest_u(trace)})")
    kit.reset_to_workspace()


def toggle_while_waiting(checks):
    checks.expect(magnify(), "a notch in magnifies through KDE Zoom")
    konveyor_action("toggle-overview")
    konveyor_action("toggle-overview")
    checks.expect(zoom_ended(), "KDE Zoom returns to 1")
    kit.quiet()
    checks.expect(not kit.overview_open(), "a second toggle while the first waits for the magnifier cancels the opening")
    checks.expect(abs(seams_rest()) < seams.REST_EPSILON, "the zoom rests at the workspace")


def seams_rest():
    kit.start_recording()
    kit.quiet()
    trace = kit.finish_recording()
    return kit.rest_u(trace) or 0.0


def other_fullscreen_effect(checks):
    checks.expect(effects_call("isEffectLoaded", "windowview") == "true", "KDE's Window View effect is loaded")
    handles = run_script('for (const w of workspace.windowList()) { if (!w.deleted && w.caption == "A") { print("MARK|" + w.internalId); } }')
    checks.expect(len(handles) >= 1, f"A has a window handle ({handles})")
    qdbus("org.kde.KWin", "/org/kde/KWin/Effect/WindowView1", "org.kde.KWin.Effect.WindowView1.activate", handles[0])
    checks.expect(wait_for(lambda: "windowview" in kit.kde_effects(), 10), f"Window View is active ({kit.kde_effects()})")
    konveyor_action("open-overview")
    kit.quiet()
    checks.expect(not kit.overview_open(), "the overview is refused while another fullscreen effect is active")
    wheel(0, 15, kit.ZOOM_MODIFIERS)
    kit.quiet()
    checks.expect(not kit.overview_open(), "and so is the wheel")
    touchpad.pinch(4, 0.5)
    kit.quiet()
    checks.expect(not kit.overview_open(), "and so is a four finger pinch")
    kit.key_tap("Escape")
    checks.expect(wait_for(lambda: "windowview" not in kit.kde_effects(), 10), "Window View closes")
    checks.expect(kit.open_overview(), "the overview opens again once the other effect is gone")
    kit.reset_to_workspace()


def magnifier_missing(checks):
    effects_call("unloadEffect", "zoom")
    checks.expect(wait_for(lambda: effects_call("isEffectLoaded", "zoom") == "false", 10), "KDE Zoom unloads")
    checks.expect(load_config(default_config()), "the config reloads without KDE Zoom")
    checks.expect(kit.status()["kde_zoom"] is False, "the overview reports no magnifier")
    wheel(0, -15, kit.ZOOM_MODIFIERS)
    kit.quiet()
    checks.expect(not kit.overview_open() and "zoom" not in kit.kde_effects(), "a notch in changes nothing without the magnifier")
    wheel(0, 15, kit.ZOOM_MODIFIERS)
    checks.expect(kit.settle_overview(True), "a notch out still opens the overview")
    kit.reset_to_workspace()
    checks.expect(effects_call("loadEffect", "zoom") == "true", "KDE Zoom loads again")
    checks.expect(load_config(default_config()), "the config reloads with KDE Zoom")
    checks.expect(kit.status()["kde_zoom"] is True, "the overview reports the magnifier again")


if __name__ == "__main__":
    Checks().run(setup, open_while_magnified, toggle_while_waiting, other_fullscreen_effect, magnifier_missing)
