#!/usr/bin/env python3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap_hold as hold
import minimap_support as support
import overview_config as config
import overview_kit as kit
import overview_pixels as pix
import overview_scene as scene
import numpy as np
from checks import Checks
from fakepointer import Held, keys, move
from kwinsession import activate, frame, konveyor_action
from keycodes import KEY_CODES
from PIL import Image

STATE = support.STATE
EDGE_INSET = 6
WINDOW_RADIUS = 4
SECTION_TOLERANCE = 16
SECTION_SHARE = 0.02
MIN_PIXELS = 20


def setup(checks):
    STATE["processes"] = scene.start_wallpapers(checks)
    STATE["reference"] = scene.reference_image()
    scene.build(checks)
    STATE["layout"] = scene.read_layout()
    screens = kit.outputs()
    checks.equal(len(screens), 2, f"two outputs are present ({screens})")
    checks.equal(min(screens.values()), (0.0, 0.0, float(support.SCREEN[0]), float(support.SCREEN[1])), "the first output sits at the origin")
    support.register_launcher(checks)
    kit.quiet()
    STATE["baseline"] = kit.snapshot("baseline")
    checks.expect(kit.status()["enabled"], "the overview is on")


def every_title(layout):
    return set(layout.windows)


def every_window_is_drawn(checks):
    layout = scene.read_layout()
    image = support.held_snapshot("minimap-windows")
    rect = support.minimap_rect(image)
    if not checks.expect(rect is not None, "the minimap is found on the focused output"):
        return
    array = pix.pixels(image)
    masks = pix.window_masks(array)
    region = pix.region_of(rect)
    drawn = {title for title, mask in masks.items() if pix.area(mask, region) >= MIN_PIXELS}
    wanted = every_title(layout)
    checks.expect(wanted <= drawn, f"every window of every workspace on both outputs is drawn, off-screen column and floating window included (missing {sorted(wanted - drawn)})")
    print(f"minimap {rect} draws {sorted(drawn)}, the outputs hold {sorted(wanted)}")
    checks.expect(rect[3] <= 0.2 * support.SCREEN[1] + 8, f"the minimap is no taller than minimap.size ({rect[3]} px)")
    STATE["rect"] = rect
    STATE["held"] = array


def expected_miniature(rect, dim):
    screen = STATE["layout"].screens[min(STATE["layout"].screens, key=lambda name: STATE["layout"].screens[name][0])]
    left, top, width, height = (int(value) for value in screen)
    source = Image.fromarray(STATE["reference"][top : top + height, left : left + width].astype(np.uint8))
    scale = max(rect[2] / width, rect[3] / height)
    resized = source.resize((max(round(width * scale), rect[2]), max(round(height * scale), rect[3])), Image.BILINEAR)
    cut_x, cut_y = (resized.width - rect[2]) // 2, (resized.height - rect[3]) // 2
    return np.asarray(resized.crop((cut_x, cut_y, cut_x + rect[2], cut_y + rect[3])), dtype=np.float64) * (1.0 - dim)


def no_sections(checks):
    rect = STATE.get("rect")
    if rect is None:
        checks.expect(False, "the minimap rect is known")
        return
    array = STATE["held"]
    inner = (rect[0] + EDGE_INSET, rect[1] + EDGE_INSET, rect[2] - 2 * EDGE_INSET, rect[3] - 2 * EDGE_INSET)
    expected = np.zeros(array.shape, dtype=np.float64)
    expected[rect[1] : rect[1] + rect[3], rect[0] : rect[0] + rect[2]] = expected_miniature(rect, config.number("backdrop-dim"))
    share = pix.deviation(array, expected, pix.all_windows(array, WINDOW_RADIUS), pix.region_of(inner), SECTION_TOLERANCE)
    checks.expect(share <= SECTION_SHARE, f"between the windows the minimap is the one dimmed wallpaper, no card, tint or workspace box ({share:.4f} deviate)")


def click_expands_without_moving_a_window(checks):
    placed = frame("A")
    before = kit.active_workspace_id()
    rect = support.minimap_rect(support.held_snapshot("minimap-for-click"))
    target = (round(rect[0] + rect[2] * 0.9), round(rect[1] + rect[3] * 0.7)) if rect else (1800, 1000)
    with Held() as pointer:
        pointer.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        pointer.send(f"move:{target[0]}:{target[1]}")
        time.sleep(0.2)
        checks.expect(support.region_changed(STATE["baseline"]) > support.SHOWN, "the minimap stays shown under the pointer")
        pointer.send("button:272:1", "button:272:0")
        checks.expect(kit.settle_overview(True), "clicking the minimap expands it into the overview")
        pointer.send((support.KEY_META, 0))
    after_click = kit.snapshot("expanded")
    checks.expect(kit.active_workspace_id() == before, "the click did not change the active workspace")
    keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
    checks.expect(kit.settle_overview(False), "Escape closes the expanded overview")
    konveyor_action("open-overview")
    kit.settle_overview(True)
    move(*kit.CENTER)
    time.sleep(0.3)
    after_shortcut = kit.snapshot("shortcut")
    checks.expect(kit.changed_fraction(after_click, after_shortcut) < 0.05, "the overview after a minimap click settles on the Meta+W frame")
    kit.reset_to_workspace()
    checks.equal(frame("A"), placed, "the click did not move a window")
    checks.expect(kit.active_workspace_id() == before, "the active workspace is the one it was")
    activate("A")


def teardown(checks):
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(
        setup,
        hold.shows_after_the_delay,
        hold.shows_on_the_focused_output,
        hold.under_the_software_cursor,
        hold.tap_opens_the_launcher,
        hold.chord_never_shows_it,
        every_window_is_drawn,
        no_sections,
        hold.follows_workspace_switches,
        hold.hidden_over_fullscreen,
        click_expands_without_moving_a_window,
        hold.hint_on_and_off,
        hold.peek_after_the_minimap,
        teardown,
    )
