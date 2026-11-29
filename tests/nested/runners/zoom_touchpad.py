#!/usr/bin/env python3
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_config as config
import overview_kit as kit
import overview_pixels as pix
import seams
import virtualtouchpad as touchpad
from checks import Checks
from fakepointer import Held, move
from kwinsession import konveyor_action, wait_for

LEVEL = [None]
SCROLL_SPEED = config.number("touchpad-speed")
SCROLL_STEP = 40.0


def setup(checks):
    touchpad.add()
    for index, title in enumerate(("D", "E", "F"), start=2):
        kit.open_on_workspace(title, index, client="solid-client.qml")
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    move(*kit.CENTER)
    LEVEL[0] = kit.overview_u()
    checks.expect(kit.status()["kde_zoom"], "KDE Zoom is available")


def pinch_both_ways(checks):
    kit.start_recording()
    touchpad.pinch(4, math.exp(0.7 * LEVEL[0]))
    checks.expect(kit.settle_overview(True), "a 4-finger pinch together to most of the way opens the overview")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace) - LEVEL[0]) < 0.01, f"it settles at the overview zoom (u={kit.rest_u(trace)})")
    checks.expect(not any(frame["kde_zoom_active"] for frame in trace), "KDE Zoom stays out of it")
    checks.expect("overview" not in kit.kde_effects(), "KDE's Overview was never started")
    locals_, titles = kit.trace_context()
    found = seams.jumps(trace, locals_, titles, seams.spring_peak_speed(trace, locals_, titles))
    checks.expect(not found, f"no painted window jumps between frames ({found[:3]})")
    kit.start_recording()
    touchpad.pinch(4, math.exp(-0.9 * LEVEL[0]))
    checks.expect(kit.settle_overview(False), "a 4-finger pinch apart most of the way closes it")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace)) < seams.REST_EPSILON, f"it rests at u=0 (u={kit.rest_u(trace)})")
    checks.expect(seams.is_identity(trace[-1], locals_, titles), "the painted windows are the identity at rest")


def pinch_cancelled(checks):
    kit.start_recording()
    touchpad.pinch(4, math.exp(0.7 * LEVEL[0]), cancel=True)
    kit.quiet()
    trace = kit.finish_recording()
    final = kit.rest_u(trace)
    checks.expect(final is not None and (abs(final) < seams.REST_EPSILON or abs(final - LEVEL[0]) < 0.01), f"a cancelled pinch still settles at a rest point (u={final})")
    kit.reset_to_workspace()


def pinch_past_one(checks):
    kit.start_recording()
    touchpad.pinch(4, 2.0)
    kit.quiet()
    trace = kit.finish_recording()
    targets = kit.distinct_targets(trace)
    checks.expect(len(targets) >= 3 and kit.kde_steps_only(trace), f"pinching apart past 1 sends discrete KDE Zoom steps ({targets})")
    checks.expect(abs(kit.rest_u(trace)) < seams.REST_EPSILON, "Konveyor's own zoom springs back to 0")
    checks.expect(max(frame["u"] for frame in trace) < 0.5, "the rubber band over 1 stays small")
    kit.start_recording()
    touchpad.pinch(4, 0.3)
    checks.expect(kit.settle_overview(True), "pinching together from magnified goes down through 1 into the overview")
    trace = kit.finish_recording()
    checks.expect(any(frame["phase"] == "awaiting-kde-rest" for frame in trace), "the overview waited for KDE Zoom to rest at 1")
    checks.expect(kit.kde_steps_only(trace), f"only whole KDE Zoom steps were sent ({kit.distinct_targets(trace)})")
    touchpad.pinch(4, 2.0)
    kit.reset_to_workspace()


def scroll_notches(share):
    return max(1, round(share * abs(LEVEL[0]) / SCROLL_SPEED / SCROLL_STEP))


def scroll_with_modifiers(checks):
    kit.start_recording()
    with Held() as keys:
        keys.send((kit.SUPER, 1), (kit.CTRL, 1))
        for _ in range(scroll_notches(0.7)):
            touchpad.scroll(False, SCROLL_STEP)
        touchpad.scroll(False, 0.0)
        keys.send((kit.CTRL, 0), (kit.SUPER, 0))
    checks.expect(kit.settle_overview(True), "Meta+Ctrl two-finger scroll opens the overview")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace) - LEVEL[0]) < 0.01, f"it settles on the axis stop (u={kit.rest_u(trace)})")
    kit.start_recording()
    with Held() as keys:
        keys.send((kit.SUPER, 1), (kit.CTRL, 1))
        for _ in range(scroll_notches(0.9)):
            touchpad.scroll(False, -SCROLL_STEP)
        touchpad.scroll(False, 0.0)
        keys.send((kit.CTRL, 0), (kit.SUPER, 0))
    checks.expect(kit.settle_overview(False), "scrolling the other way closes it")
    trace = kit.finish_recording()
    checks.expect(all(frame["kde_target"] == 1.0 for frame in trace), f"closing stops at the workspace without magnifying ({kit.distinct_targets(trace)})")


def return_under_pointer(checks):
    konveyor_action("focus-workspace", "1")
    konveyor_action("focus-column-first")
    kit.quiet()
    touchpad.pinch(4, math.exp(0.7 * LEVEL[0]))
    kit.settle_overview(True)
    array = pix.pixels(kit.snapshot("pinch-overview"))
    rect = pix.blob(pix.window_masks(array)["D"], (0, 0, array.shape[1], array.shape[0]))
    checks.expect(rect is not None, "D, on another workspace, is painted in the overview")
    if rect is None:
        kit.reset_to_workspace()
        return
    move(round(rect[0] + rect[2] / 2), round(rect[1] + rect[3] / 2))
    touchpad.pinch(4, math.exp(-0.9 * LEVEL[0]))
    checks.expect(kit.settle_overview(False), "pinching out with the pointer over a window closes the overview")
    checks.expect(wait_for(lambda: kit.active_workspace_id() == kit.workspace_of("D"), 10), "it returns into the workspace under the pointer")


if __name__ == "__main__":
    Checks().run(setup, pinch_both_ways, pinch_cancelled, pinch_past_one, scroll_with_modifiers, return_under_pointer)
