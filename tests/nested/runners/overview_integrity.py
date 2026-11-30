#!/usr/bin/env python3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap_support as support
import overview_kit as kit
import overview_scene as scene
import overview_state as state
import virtualtouchpad as touchpad
from checks import Checks
from fakepointer import Held, click, keys, move, tap, wheel
from keycodes import KEY_CODES, MODIFIER_CODES
from integrity_explicit import (
    click_a_window,
    drag_a_window,
    drag_cancelled,
    hint_a_window,
    hint_a_workspace,
    hints_released,
    landing_on_another_row,
    reorder_a_row,
    reorder_cancelled,
)
from integrity_support import LEFT_BUTTON, centre, empty_on_row, like_plain, run_actions, unchanged
from kwinsession import activate, konveyor_action, qdbus

STATE = {}
CTRL = MODIFIER_CODES["Ctrl"]
ALT = MODIFIER_CODES["Alt"]
SHIFT = MODIFIER_CODES["Shift"]


def setup(checks):
    touchpad.add()
    STATE["processes"] = scene.start_wallpapers(checks)
    scene.build(checks)
    kit.quiet()
    current = state.capture()
    checks.expect(current["windows"]["P"]["desktops"] == "all", f"P is on every workspace ({current['windows']['P']['desktops']})")
    checks.expect(current["windows"]["D"]["desktops"] != current["windows"]["A"]["desktops"], "D and A are on different workspaces")
    checks.expect(current["windows"]["C"]["output"] != current["windows"]["A"]["output"], "C is on the second output")


def zoom_out_notches(count):
    for _ in range(count):
        wheel(0, 15, kit.ZOOM_MODIFIERS)
        kit.quiet()


def shortcut(checks):
    def run():
        tap((kit.SUPER,), KEY_CODES["W"])
        checks.expect(kit.settle_overview(True), "Meta+W opens the overview")
        tap((kit.SUPER,), KEY_CODES["W"])

    unchanged(checks, "Meta+W twice", run)


def kde_shortcut(checks):
    def run():
        qdbus("org.kde.kglobalaccel", "/component/kwin", "org.kde.kglobalaccel.Component.invokeShortcut", "Overview")
        checks.expect(kit.settle_overview(True), "the KDE Overview shortcut opens Konveyor's overview")
        qdbus("org.kde.kglobalaccel", "/component/kwin", "org.kde.kglobalaccel.Component.invokeShortcut", "Overview")

    unchanged(checks, "the KDE Overview shortcut twice", run)


def wheel_out_and_in(checks):
    def run():
        move(*kit.CENTER)
        wheel(0, 15, kit.ZOOM_MODIFIERS)
        checks.expect(kit.settle_overview(True), "Meta+Ctrl+scroll out opens the overview")
        wheel(0, -15, kit.ZOOM_MODIFIERS)

    unchanged(checks, "Meta+Ctrl+scroll out and in", run)


def escape(checks):
    def run():
        kit.open_overview()
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))

    unchanged(checks, "open then Escape", run)


def click_empty_active_row(checks):
    def run():
        kit.open_overview()
        click(*empty_on_row("A"))
        move(*kit.CENTER)

    unchanged(checks, "open then click empty canvas on the active row", run)


def repeated(checks):
    def run():
        for _ in range(3):
            kit.open_overview()
            konveyor_action("close-overview")
            kit.settle_overview(False)
        kit.open_overview()
        konveyor_action("close-overview")

    unchanged(checks, "open and close four times", run)


def minimap_click_then_escape(checks):
    def run():
        rect = support.minimap_rect(support.held_snapshot("integrity-minimap"))
        checks.expect(rect is not None, "the minimap is found")
        target = (round(rect[0] + rect[2] * 0.9), round(rect[1] + rect[3] * 0.7)) if rect else kit.CENTER
        with Held() as pointer:
            pointer.send((support.KEY_META, 1))
            time.sleep(support.AFTER_DELAY)
            pointer.send(f"move:{target[0]}:{target[1]}")
            time.sleep(0.2)
            pointer.send("button:272:1", "button:272:0")
            checks.expect(kit.settle_overview(True), "clicking the minimap opens the overview")
            pointer.send((support.KEY_META, 0))
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))

    unchanged(checks, "minimap click then Escape", run)
    move(*kit.CENTER)


def floor_and_back(checks):
    def run():
        move(*kit.CENTER)
        kit.open_overview()
        zoom_out_notches(30)
        target = centre("A")
        move(*target)
        for _ in range(80):
            if not kit.overview_open():
                break
            wheel(0, -15, kit.ZOOM_MODIFIERS)
            kit.quiet()

    unchanged(checks, "zoom to the floor and back onto the original row", run)
    move(*kit.CENTER)


def pan_by_drag(checks):
    def run():
        kit.open_overview()
        start = empty_on_row("A")
        end = (start[0] + 160, start[1] + 120)
        with Held() as pointer:
            pointer.send(f"move:{start[0]}:{start[1]}", f"button:{LEFT_BUTTON}:1")
            pointer.glide(start, end, steps=16)
            pointer.send(f"button:{LEFT_BUTTON}:0")
        kit.quiet()
        checks.expect(kit.overview_open(), "dragging empty canvas pans and keeps the overview open")
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))

    unchanged(checks, "pan by drag then Escape", run)
    move(*kit.CENTER)


def scroll_then_escape(checks):
    def run():
        kit.open_overview()
        wheel(0, 15)
        kit.quiet()
        wheel(15, 0)
        kit.quiet()
        for _ in range(4):
            touchpad.scroll(False, 40.0)
            touchpad.scroll(True, -40.0)
        touchpad.scroll(False, 0.0)
        touchpad.scroll(True, 0.0)
        kit.quiet()
        checks.expect(kit.overview_open(), "scrolling pans and keeps the overview open")
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))

    unchanged(checks, "wheel and two-finger scroll then Escape", run)


def shortcuts_inside(checks):
    def run():
        kit.open_overview()
        move(*kit.CENTER)
        for modifiers, dx, dy in (((kit.SUPER,), 0, 15), ((kit.SUPER,), 0, -15), ((kit.SUPER, CTRL, ALT), 0, 15), ((kit.SUPER, CTRL, ALT), 0, -15), ((kit.SUPER, CTRL), 15, 0), ((kit.SUPER, SHIFT), 0, 15)):
            wheel(dx, dy, modifiers)
            kit.quiet()
        for modifiers, key in (((kit.SUPER,), "Page_Down"), ((kit.SUPER, CTRL), "Page_Down"), ((kit.SUPER, SHIFT), "Page_Down"), ((kit.SUPER,), "Left"), ((kit.SUPER,), "R"), ((kit.SUPER, CTRL), "Right")):
            tap(modifiers, KEY_CODES[key])
            kit.quiet()
        checks.expect(kit.overview_open(), "modified scrolls and Konveyor key binds keep the overview open")
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))

    unchanged(checks, "Meta+scroll, Meta+Ctrl+Alt+scroll and Konveyor key binds inside the overview", run)


def arrows_then_escape(checks):
    def run():
        kit.open_overview()
        for name in ("Right", "Right", "Left", "Down", "Up"):
            keys((KEY_CODES[name], 1), (KEY_CODES[name], 0))
            kit.quiet()
        checks.expect(kit.overview_open(), "the arrow keys move the selection and keep the overview open")
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))

    unchanged(checks, "arrow keys then Escape", run)


def pinch_out_and_in(checks):
    def run():
        touchpad.pinch(4, 0.3)
        checks.expect(kit.settle_overview(True), "a pinch together opens the overview")
        touchpad.pinch(4, 0.8)
        kit.quiet()
        touchpad.pinch(4, 1.25)
        kit.quiet()
        konveyor_action("close-overview")

    unchanged(checks, "pinch out and in", run)


def switch_inside(checks):
    def plain():
        run_actions("focus-workspace-down", "focus-workspace-up")

    def run():
        kit.open_overview()
        plain()
        konveyor_action("close-overview")

    like_plain(checks, "switch workspaces inside the overview and back, against the same switches without it", plain, run)


def leave_and_return(checks):
    def plain():
        run_actions("focus-workspace-down", "focus-workspace-up")
        activate("A")

    def run():
        kit.open_overview()
        konveyor_action("focus-workspace-down")
        kit.quiet()
        konveyor_action("close-overview")
        kit.settle_overview(False)
        konveyor_action("focus-workspace-up")
        kit.quiet()
        activate("A")

    like_plain(checks, "leave to another workspace through the overview and come back, against the same switches without it", plain, run)


def switches_after_use(checks):
    def plain():
        run_actions("focus-workspace-down", "focus-workspace-up", "focus-workspace-down", "focus-workspace-up")
        activate("A")

    def run():
        kit.open_overview()
        konveyor_action("close-overview")
        kit.settle_overview(False)
        plain()

    like_plain(checks, "keyboard workspace switches after one use, against the same switches without it", plain, run)


def teardown(checks):
    kit.reset_to_workspace()
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(
        setup,
        shortcut,
        kde_shortcut,
        wheel_out_and_in,
        escape,
        click_empty_active_row,
        repeated,
        minimap_click_then_escape,
        floor_and_back,
        pan_by_drag,
        scroll_then_escape,
        shortcuts_inside,
        arrows_then_escape,
        pinch_out_and_in,
        switch_inside,
        leave_and_return,
        switches_after_use,
        landing_on_another_row,
        click_a_window,
        hint_a_window,
        hint_a_workspace,
        hints_released,
        drag_cancelled,
        reorder_cancelled,
        drag_a_window,
        reorder_a_row,
        teardown,
    )
