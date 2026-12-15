#!/usr/bin/env python3
import json
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks
from fakepointer import Held, click, keys
from keycodes import KEY_CODES
from kwinsession import active_title, konveyor, konveyor_action, wait_for

LEFT_BUTTON = 0x110
RIGHT_BUTTON = 0x111
CHEVRON_SIZE = 48
CHEVRON_INSET = 8


def at(point):
    return round(point[0]), round(point[1])


def after(action):
    kit.start_recording()
    action()
    return kit.rest_u(kit.finish_recording())


def tap_key(name):
    keys((KEY_CODES[name], 1), (KEY_CODES[name], 0))


def hold_key(name, seconds):
    with Held() as pointer:
        pointer.send(f"{KEY_CODES[name]}:1")
        time.sleep(seconds)
        pointer.send(f"{KEY_CODES[name]}:0")


def chevron_centres():
    left, top, width, height = next(iter(kit.outputs().values()))
    middle_x = left + width / 2
    middle_y = top + height / 2
    half = CHEVRON_SIZE / 2
    return {
        "left": (left + CHEVRON_INSET + half, middle_y),
        "right": (left + width - CHEVRON_INSET - half, middle_y),
        "top": (middle_x, top + CHEVRON_INSET + half),
        "bottom": (middle_x, top + height - CHEVRON_INSET - half),
    }


def setup(checks):
    kit.open_on_workspace("D", 2, client="text-client.qml")
    konveyor_action("set-column-width", "30%")
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    checks.expect(kit.workspace_of("A") != kit.workspace_of("D"), "D is on another workspace than A")


def debug_actions(checks):
    def action(payload):
        return konveyor("Action", json.dumps(payload))

    checks.equal(action({"debug": "zoom-trace"}), 'zoom-trace needs a boolean "on"', "the zoom-trace debug action refuses a missing flag")
    checks.equal(action({"debug": "zoom-trace", "on": "yes"}), 'zoom-trace needs a boolean "on"', "and a flag that is not a boolean")
    checks.equal(action({"debug": "zoom-pause", "on": "yes"}), 'zoom-pause takes an optional boolean "on", where leaving it out pauses',
                 "the zoom-pause debug action refuses a flag that is not a boolean")
    refusal = 'zoom-pause "after" takes a number of seconds of zoom time after the next overview request, without "on"'
    checks.equal(action({"debug": "zoom-pause", "after": "soon"}), refusal, "the zoom-pause debug action refuses a delay that is not a number")
    checks.equal(action({"debug": "zoom-pause", "after": -1}), refusal, "and a negative delay")
    checks.equal(action({"debug": "zoom-pause", "after": 0.2, "on": True}), refusal, "and a delay together with a flag")
    checks.equal(action({"debug": "no-such-debug"}), 'unknown debug action "no-such-debug"', "an unknown debug action is named in the refusal")
    checks.equal(action({"debug": "zoom-pause"}), "", "zoom-pause without a flag pauses")
    checks.equal(action({"debug": "zoom-pause", "on": False}), "", "and zoom-pause off resumes")


def other_buttons_do_nothing(checks):
    opened, trace, rects = kit.open_with_rects()
    point = kit.empty_point(kit.shown_rects(trace))
    checks.expect(opened and point is not None, "the overview is open with empty canvas")
    with Held() as pointer:
        pointer.send(f"move:{point[0]}:{point[1]}", f"button:{RIGHT_BUTTON}:1", f"button:{RIGHT_BUTTON}:0")
    kit.quiet()
    checks.expect(kit.overview_open(), "a right click on the canvas leaves the overview open")
    kit.reset_to_workspace()


def keyboard_zoom(checks):
    start = after(kit.open_overview)
    zoomed_out = after(lambda: tap_key("Minus"))
    checks.expect(zoomed_out < start - 0.1, f"the minus key zooms the overview out around the selection ({start} -> {zoomed_out})")
    held_out = after(lambda: hold_key("Minus", 2.0))
    checks.expect(held_out < zoomed_out - 0.1, f"holding the minus key keeps zooming out ({zoomed_out} -> {held_out})")
    zoomed_in = after(lambda: tap_key("Equal"))
    checks.expect(zoomed_in > held_out + 0.1, f"the equals key zooms back in ({held_out} -> {zoomed_in})")
    hold_key("Equal", 3.0)
    checks.expect(kit.settle_overview(False), "holding the equals key zooms in until the overview closes")
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    kit.open_overview()
    hold_key("Return", 1.5)
    checks.expect(kit.settle_overview(False), "a held Enter lands once and closes the overview")
    konveyor_action("focus-workspace", "1")
    kit.quiet()


def overflow_every_side():
    for title in ("E", "F", "G", "H"):
        kit.open_on_workspace(title, 3, client="text-client.qml")
        konveyor_action("set-column-width", "100%")
    for index, title in ((4, "I"), (5, "J")):
        kit.open_on_workspace(title, index, client="text-client.qml")
    konveyor_action("focus-workspace", "3")
    kit.quiet()


def chevrons_pan(checks):
    overflow_every_side()
    for side, point in chevron_centres().items():
        konveyor_action("focus-column-last" if side == "left" else "focus-column-first")
        kit.quiet()
        kit.open_overview()
        before = kit.snapshot(f"before-chevron-{side}")
        click(*at(point))
        kit.quiet()
        moved = kit.changed_fraction(before, kit.snapshot(f"after-chevron-{side}"))
        checks.expect(kit.overview_open() and moved > 0.05, f"clicking the {side} chevron pans the canvas and keeps the overview open ({moved:.3f})")
        kit.reset_to_workspace()


def touch_taps_and_pans(checks):
    opened, trace, rects = kit.open_with_rects()
    point = kit.empty_point(kit.shown_rects(trace))
    checks.expect(opened and point is not None, "the overview is open with empty canvas")
    still = kit.snapshot("before-touch-pan")
    with Held() as pointer:
        pointer.send(f"touchdown:0:{point[0]}:{point[1]}")
        for step in range(1, 13):
            pointer.send(f"touchmotion:0:{point[0] + step * 12}:{point[1] + step * 8}")
        pointer.send("touchup:0")
    kit.quiet()
    checks.expect(kit.overview_open(), "a touch drag on the canvas keeps the overview open")
    checks.expect(kit.changed_fraction(still, kit.snapshot("after-touch-pan")) > 0.02, "and pans the canvas")
    with Held() as pointer:
        pointer.send(f"touchdown:0:{point[0]}:{point[1]}", "touchcancel")
    kit.quiet()
    kit.reset_to_workspace()
    opened, trace, rects = kit.open_with_rects()
    shown = kit.shown_rects(trace)
    target = at(kit.center(shown["D"]))
    with Held() as pointer:
        pointer.send(f"touchdown:0:{target[0]}:{target[1]}", "touchup:0")
    checks.expect(kit.settle_overview(False), "tapping a window by touch closes the overview")
    checks.expect(wait_for(lambda: active_title() == "D", 10), f"and focuses the tapped window ({active_title()})")
    konveyor_action("focus-workspace", "1")
    kit.quiet()


if __name__ == "__main__":
    Checks().run(setup, debug_actions, other_buttons_do_nothing, touch_taps_and_pans, keyboard_zoom, chevrons_pan)
