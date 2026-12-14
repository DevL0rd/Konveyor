#!/usr/bin/env python3
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks, default_config, load_config
from fakepointer import Held, chord, click, move, wheel
from integrity_explicit import separator_label_point
from keycodes import KEY_CODES, MODIFIER_CODES
from kwinsession import CLIENTS, active_title, column_titles, konveyor_action, wait_for
import virtualtouchpad as touchpad
from overview_input_edges import after, at, chevron_centres, hold_key, overflow_every_side, setup, tap_key

LEFT_BUTTON = 0x110
OVERVIEW_OFF = default_config().replace("overview {\n    on\n", "overview {\n    off\n", 1)


def land():
    tap_key("Return")
    kit.settle_overview(False)
    kit.quiet()


def home():
    konveyor_action("focus-workspace", "1")
    konveyor_action("focus-column-first")
    kit.quiet()


def arrows_at_the_edge_and_held(checks):
    home()
    first = active_title()
    kit.open_overview()
    tap_key("Left")
    kit.quiet()
    land()
    checks.expect(wait_for(lambda: active_title() == first, 10), f"Left past the first column keeps the selection on it ({active_title()})")
    home()
    kit.open_overview()
    hold_key("Right", 1.5)
    kit.quiet()
    land()
    last = column_titles()[-1]
    checks.expect(wait_for(lambda: active_title() == last, 10), f"holding Right walks the selection to the last column ({active_title()}, expected {last})")
    home()


def enter_on_an_empty_workspace(checks):
    konveyor_action("focus-workspace", "4")
    kit.quiet()
    workspace = kit.active_workspace_id()
    kit.open_overview()
    tap_key("Right")
    kit.quiet()
    checks.expect(kit.overview_open(), "an arrow key with nothing to select leaves the overview open")
    tap_key("Return")
    checks.expect(kit.settle_overview(False), "Enter with nothing selected closes the overview")
    checks.expect(kit.active_workspace_id() == workspace, "and stays on the empty workspace")
    home()


def escape_while_panning(checks):
    opened, trace, rects = kit.open_with_rects()
    point = kit.empty_point(kit.shown_rects(trace))
    checks.expect(opened and point is not None, "the overview is open with empty canvas")
    with Held() as pointer:
        pointer.send(f"move:{point[0]}:{point[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(point, (point[0] + 60, point[1] + 40), steps=8)
        tap_key("Escape")
        checks.expect(kit.settle_overview(False), "Escape while panning closes the overview")
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    home()


def shift_plus_zooms_in(checks):
    start = after(kit.open_overview)
    zoomed_out = after(lambda: tap_key("Minus"))
    checks.expect(zoomed_out < start - 0.1, f"the minus key zooms out ({start} -> {zoomed_out})")
    zoomed_in = after(lambda: chord([MODIFIER_CODES["Shift"]], (KEY_CODES["Equal"], 1), (KEY_CODES["Equal"], 0)))
    checks.expect(zoomed_in > zoomed_out + 0.1, f"Shift and the equals key make a plus that zooms back in ({zoomed_out} -> {zoomed_in})")
    kit.reset_to_workspace()


def label_click_and_wheel_during_a_press(checks):
    kit.start_recording()
    kit.open_overview()
    rects = kit.shown_rects(kit.finish_recording())
    label = separator_label_point(rects, "A", "D")
    click(*at(label))
    kit.quiet()
    checks.expect(kit.overview_open(), "clicking a workspace label without dragging leaves the overview open")
    point = kit.empty_point(rects)
    still = kit.snapshot("before-press-wheel")
    with Held() as pointer:
        pointer.send(f"move:{point[0]}:{point[1]}", f"button:{LEFT_BUTTON}:1")
        wheel(0, 15)
        kit.quiet()
        checks.expect(kit.overview_open() and kit.changed_fraction(still, kit.snapshot("after-press-wheel")) < 0.01, "the wheel while a button is held neither pans nor closes the overview")
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.reset_to_workspace()


def second_finger_ends_the_touch_pan(checks):
    opened, trace, rects = kit.open_with_rects()
    shown = kit.shown_rects(trace)
    point = kit.empty_point(shown)
    other = at(kit.center(shown["A"]))
    with Held() as pointer:
        pointer.send(f"touchdown:0:{point[0]}:{point[1]}", f"touchdown:1:{other[0]}:{other[1]}")
        pointer.send(f"touchmotion:0:{point[0] + 80}:{point[1] + 60}", "touchup:1", "touchup:0")
    kit.quiet()
    checks.expect(kit.overview_open(), "a second finger on the overview leaves it open")
    kit.reset_to_workspace()


def leave_with(checks, label, press_at, glide_to):
    opened, trace, rects = kit.open_with_rects()
    where = press_at(kit.shown_rects(trace))
    workspace = kit.workspace_of("A")
    with Held() as pointer:
        pointer.send(f"move:{where[0]}:{where[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(where, glide_to(where), steps=10)
        checks.expect(load_config(OVERVIEW_OFF), f"{label}: a config with the overview off loads")
        checks.expect(wait_for(lambda: not kit.status()["enabled"], 10), f"{label}: the overview is off")
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    checks.expect(not kit.overview_open() and kit.workspace_of("A") == workspace, f"{label}: the overview is closed and nothing moved")
    checks.expect(load_config(default_config()), f"{label}: the default config is back")
    checks.expect(wait_for(lambda: kit.status()["enabled"], 10), f"{label}: the overview is on again")
    home()


def hint_letter_matching_nothing(checks):
    kit.open_overview()
    with Held() as pointer:
        pointer.send((MODIFIER_CODES["Super"], 1))
        checks.expect(wait_for(lambda: kit.status()["hints_shown"], 5), "holding Meta shows the key hints")
        used = {code.lower() for code in kit.status()["hints"].values()}
        letter = next(name for name in "QWERTYUIOPASDFGHJKLZXCVBNM" if name.lower() not in used)
        pointer.send((KEY_CODES[letter], 1), (KEY_CODES[letter], 0))
        kit.quiet()
        checks.expect(kit.overview_open() and kit.status()["hints_shown"], f"a letter that is no hint ({letter}) leaves the hints and the overview as they were")
        pointer.send((MODIFIER_CODES["Super"], 0))
    checks.expect(wait_for(lambda: not kit.status()["hints_shown"], 5), "releasing Meta hides the hints")
    kit.reset_to_workspace()


def pointer_and_touch_over_a_panel(checks):
    panel = subprocess.Popen(["qml6", str(CLIENTS / "top-panel.qml")], stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    try:
        time.sleep(3)
        kit.open_overview()
        still = kit.snapshot("before-panel-input")
        move(960, 20)
        wheel(0, 15)
        click(960, 20)
        with Held() as pointer:
            pointer.send(f"{MODIFIER_CODES['Ctrl']}:1", "move:960:20", f"button:{LEFT_BUTTON}:1", f"button:{LEFT_BUTTON}:0", f"{MODIFIER_CODES['Ctrl']}:0")
            pointer.send("touchdown:0:960:20", "touchup:0")
        kit.quiet()
        checks.expect(kit.overview_open(), "hovering, scrolling, clicking and touching a panel leave the overview open")
        checks.expect(kit.changed_fraction(still, kit.snapshot("after-panel-input"), (0, 80, 1920, 1080)) < 0.01, "and the canvas under it does not move")
        kit.reset_to_workspace()
    finally:
        panel.terminate()
        panel.wait(timeout=30)
        kit.quiet()


def wheel_notches_follow_each_other(checks):
    kit.open_overview()
    still = kit.snapshot("before-notches")
    with Held() as pointer:
        pointer.send("move:960:540", "axis:0:15", "axis:0:15", "axis:0:15")
    kit.quiet()
    checks.expect(kit.overview_open() and kit.changed_fraction(still, kit.snapshot("after-notches")) > 0.02, "two quick wheel notches pan the canvas and keep the overview open")
    kit.reset_to_workspace()


def key_held_through_the_opening(checks):
    with Held() as pointer:
        pointer.send(f"{KEY_CODES['A']}:1")
        kit.open_overview()
        time.sleep(1.5)
        pointer.send(f"{KEY_CODES['A']}:0")
    kit.quiet()
    checks.expect(kit.overview_open(), "a key that was already down when the overview opened repeats without closing it")
    kit.reset_to_workspace()


def finger_scroll_cut_by_the_config(checks):
    touchpad.add()
    kit.open_overview()
    touchpad.scroll(False, 20)
    time.sleep(0.5)
    checks.expect(load_config(OVERVIEW_OFF), "a config with the overview off loads during a two finger scroll")
    touchpad.scroll(False, 0.0)
    kit.quiet()
    checks.expect(not kit.overview_open(), "the overview is closed after the config cut the scroll")
    checks.expect(load_config(default_config()) and wait_for(lambda: kit.status()["enabled"], 10), "the default config is back")
    touchpad.remove()


def chevron_drags_and_hints_with_windows_off_screen(checks):
    overflow_every_side()
    konveyor_action("focus-column-first")
    kit.quiet()
    kit.open_overview()
    point = at(chevron_centres()["right"])
    still = kit.snapshot("before-chevron-drag")
    with Held() as pointer:
        pointer.send(f"move:{point[0]}:{point[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(point, (point[0] - 200, point[1] + 100), steps=8)
        pointer.send(f"button:{LEFT_BUTTON}:0")
        pointer.send(f"touchdown:0:{point[0]}:{point[1]}", f"touchmotion:0:{point[0] - 200}:{point[1] + 100}", "touchcancel")
    kit.quiet()
    checks.expect(kit.overview_open() and kit.changed_fraction(still, kit.snapshot("after-chevron-drag")) < 0.02, "dragging from a chevron by pointer or touch pans nothing")
    with Held() as pointer:
        pointer.send((MODIFIER_CODES["Super"], 1))
        checks.expect(wait_for(lambda: kit.status()["hints_shown"], 5), "holding Meta shows the key hints")
        hinted = len(kit.status()["hints"])
        pointer.send((MODIFIER_CODES["Super"], 0))
    checks.expect(0 < hinted < len(kit.konveyor_windows()), f"only the windows on screen get a hint ({hinted} of {len(kit.konveyor_windows())})")
    kit.reset_to_workspace()


def config_off_mid_gesture(checks):
    leave_with(checks, "a window drag", lambda shown: at(kit.center(shown["A"])), lambda where: (where[0] + 90, where[1] + 50))
    leave_with(checks, "a canvas pan", lambda shown: kit.empty_point(shown), lambda where: (where[0] + 60, where[1] + 40))
    leave_with(checks, "a workspace label drag", lambda shown: separator_label_point(shown, "A", "D"), lambda where: (where[0], where[1] - 90))


if __name__ == "__main__":
    Checks().run(
        setup,
        arrows_at_the_edge_and_held,
        enter_on_an_empty_workspace,
        escape_while_panning,
        shift_plus_zooms_in,
        label_click_and_wheel_during_a_press,
        second_finger_ends_the_touch_pan,
        hint_letter_matching_nothing,
        pointer_and_touch_over_a_panel,
        key_held_through_the_opening,
        finger_scroll_cut_by_the_config,
        config_off_mid_gesture,
        chevron_drags_and_hints_with_windows_off_screen,
        wheel_notches_follow_each_other,
    )
