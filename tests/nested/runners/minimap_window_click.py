#!/usr/bin/env python3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap as base
import minimap_hold as hold
import minimap_support as support
import overview_kit as kit
import overview_pixels as pix
import overview_scene as scene
import numpy as np
from checks import Checks, default_config, load_config
from fakepointer import Held, keys
from keycodes import KEY_CODES
from kwinsession import activate, frame, wait_for

STATE = support.STATE
CLICKED = "A"


def miniature_centre(checks, title):
    image = support.held_snapshot("minimap-for-window-click")
    rect = support.minimap_rect(image)
    if not checks.expect(rect is not None, "the minimap is found before a window click"):
        return None
    mask = pix.window_masks(pix.pixels(image))[title]
    left, top, right, bottom = (int(value) for value in pix.region_of(rect))
    ys, xs = np.nonzero(mask[top:bottom, left:right])
    if not checks.expect(len(xs) >= support.CURSOR_PIXELS, f"window {title} is drawn in the minimap ({len(xs)} pixels)"):
        return None
    return left + int(np.median(xs)), top + int(np.median(ys))


def click_on_a_window_opens_the_overview(checks):
    placed = frame(CLICKED)
    before = kit.active_workspace_id()
    target = miniature_centre(checks, CLICKED)
    if target is None:
        return
    with Held() as pointer:
        pointer.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        pointer.send(f"move:{target[0]}:{target[1]}")
        time.sleep(0.2)
        pointer.send("button:272:1", "button:272:0")
        checks.expect(kit.settle_overview(True), "clicking a window in the minimap expands it into the overview")
        pointer.send((support.KEY_META, 0))
    keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
    checks.expect(kit.settle_overview(False), "Escape closes the overview opened from a window of the minimap")
    kit.reset_to_workspace()
    checks.equal(frame(CLICKED), placed, "the window click did not move the window")
    checks.expect(kit.active_workspace_id() == before, "the window click did not change the active workspace")
    activate(CLICKED)


def turning_the_minimap_off_while_shown(checks):
    with Held() as pointer:
        pointer.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        checks.expect(support.region_changed(STATE["baseline"]) > support.SHOWN, "the minimap is shown before its config turns it off")
        checks.expect(load_config(hold.peek_config(minimap=False).replace("experiments { peek-desktop { on; delay-ms 700; }; }", "")), "a config with the minimap off loads during the hold")
        checks.expect(wait_for(lambda: support.region_changed(STATE["baseline"]) < support.SHOWN, 5), "the shown minimap goes away when its config turns it off")
        pointer.send((support.KEY_META, 0))
    load_config(default_config())
    kit.quiet()
    checks.expect(support.hold_meta(support.AFTER_DELAY), "the minimap shows again after its config is turned back on")


def teardown(checks):
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(base.setup, click_on_a_window_opens_the_overview, turning_the_minimap_off_while_shown, teardown)
