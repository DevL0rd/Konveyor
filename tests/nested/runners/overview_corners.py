#!/usr/bin/env python3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap as base
import minimap_support as support
import overview_kit as kit
import overview_scene as scene
from checks import Checks
from fakepointer import move
from kwinsession import (
    activate,
    frame,
    konveyor_action,
    kwin_titles,
    managed_titles,
    open_client,
    run_script,
    wait_for,
)

STATE = support.STATE
RIGHT_SCREEN_X = 1920


def second_output_changed(threshold=24):
    return kit.changed_fraction(
        STATE["baseline"],
        kit.snapshot("overview-corner"),
        (RIGHT_SCREEN_X, 0, RIGHT_SCREEN_X + 1920, 1080),
        threshold,
    )


def overview_with_effects(checks, preset, *lines):
    kit.set_effects(preset, *lines)
    kit.quiet()
    opened, _, rects = kit.open_with_rects()
    checks.expect(
        opened, f"the overview opens with the {preset} preset and {list(lines)}"
    )
    return rects


def an_empty_output_still_gets_its_backdrop(checks):
    activate("C")
    konveyor_action("move-column-to-monitor-left")
    checks.expect(
        wait_for(lambda: frame("C")[0] < RIGHT_SCREEN_X),
        "C moved to the first output, leaving the second one empty",
    )
    kit.quiet()
    STATE["baseline"] = kit.snapshot("empty-output-closed")
    overview_with_effects(checks, "default")
    checks.expect(
        second_output_changed(6) > 0.5,
        "the empty second output shows the dimmed wallpaper in the overview",
    )
    kit.reset_to_workspace()
    activate("C")
    konveyor_action("move-column-to-monitor-right")
    checks.expect(
        wait_for(lambda: frame("C")[0] >= RIGHT_SCREEN_X),
        "C moved back to the second output",
    )
    kit.quiet()
    STATE["baseline"] = kit.snapshot("two-outputs-closed")


def vignette_over_the_windows_alone(checks):
    overview_with_effects(
        checks, "none", "vignette { strength 0.5; over-windows true; }"
    )
    checks.expect(
        second_output_changed() > 0.2,
        "the vignette over windows draws without any other effect",
    )
    kit.reset_to_workspace()


def pulsing_glow_without_lift(checks):
    rects = overview_with_effects(
        checks, "none", "hover { on; lift 0; glow 0.8; glow-radius 30; pulse true; }"
    )
    if not checks.expect("B" in rects, "B is painted in the overview"):
        kit.reset_to_workspace()
        return
    point = tuple(round(value) for value in kit.center(rects["B"]))
    move(*point)
    time.sleep(0.6)
    first = kit.snapshot("pulse-first")
    time.sleep(0.45)
    second = kit.snapshot("pulse-second")
    bounds = (point[0] - 400, point[1] - 300, point[0] + 400, point[1] + 300)
    checks.expect(
        kit.changed_fraction(first, second, bounds, threshold=2) > 0.0005,
        "the pulsing glow keeps animating around the hovered window",
    )
    move(*kit.CENTER)
    kit.reset_to_workspace()


def unmanaged_window_fades_out(checks):
    open_client("S", client="solid-client.qml", managed=False)
    checks.expect(
        wait_for(lambda: "S" in kwin_titles(), 60),
        "the window skipping the taskbar opens",
    )
    checks.expect(
        "S" not in managed_titles(), "a window that skips the taskbar is not managed"
    )
    kit.quiet()
    STATE["baseline"] = kit.snapshot("unmanaged-closed")
    overview_with_effects(checks, "none")
    checks.expect(
        second_output_changed() > 0.3,
        "the overview draws while an unmanaged window is open",
    )
    kit.reset_to_workspace()
    checks.expect(
        not kit.overview_open(),
        "the overview closes with the unmanaged window still open",
    )
    run_script(
        'for (const w of workspace.windowList()) { if (!w.deleted && w.caption == "S") { w.closeWindow(); } }'
    )
    checks.expect(
        wait_for(lambda: "S" not in kwin_titles(), 30), "the unmanaged window closes"
    )
    kit.quiet()


def closing_the_hovered_window(checks):
    rects = overview_with_effects(checks, "default")
    if not checks.expect("B" in rects, "B is painted in the overview"):
        kit.reset_to_workspace()
        return
    move(*(round(value) for value in kit.center(rects["B"])))
    kit.quiet()
    run_script(
        'for (const w of workspace.windowList()) { if (!w.deleted && w.caption == "B") { w.closeWindow(); } }'
    )
    checks.expect(
        wait_for(lambda: "B" not in managed_titles(), 30), "the hovered window closes"
    )
    kit.quiet()
    checks.expect(
        kit.overview_open(), "the overview stays open after the hovered window closed"
    )
    kit.reset_to_workspace()
    checks.expect(not kit.overview_open(), "the overview closes afterwards")
    kit.set_effects("none")


def teardown(checks):
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(
        base.setup,
        an_empty_output_still_gets_its_backdrop,
        vignette_over_the_windows_alone,
        pulsing_glow_without_lift,
        unmanaged_window_fades_out,
        closing_the_hovered_window,
        teardown,
    )
