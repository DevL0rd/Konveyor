#!/usr/bin/env python3
import math
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import overview_scene as scene
import seams
from checks import Checks
from fakepointer import move, wheel
from kwinsession import konveyor_action, wait_for

LEVEL = [None]
IDLE_SECONDS = 1.0
STEP = math.log(kit.KDE_STEP)


def notches(count, direction):
    wheel(0, direction * 15 * count, kit.ZOOM_MODIFIERS)


def setup(checks):
    status = kit.status()
    checks.expect(status["enabled"] and status["kde_zoom"] and status["opengl"], f"the overview, KDE Zoom and OpenGL are available ({status})")
    for index, title in enumerate(("D", "E", "F"), start=2):
        kit.open_on_workspace(title, index)
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    move(*kit.CENTER)
    LEVEL[0] = kit.overview_u()
    layout = scene.read_layout()
    height = next(iter(layout.screens.values()))[3]
    checks.expect(LEVEL[0] is not None and kit.u_within(LEVEL[0], layout.tile_height, layout.gap, height), f"the overview level is derived from the rows, between three and two of them (u={LEVEL[0]})")


def out_to_overview_and_back(checks):
    kit.start_recording()
    notches(1, 1)
    checks.expect(kit.settle_overview(True), "one notch out at the workspace opens the overview")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace) - LEVEL[0]) < 0.01, f"it rests at the overview zoom (u={kit.rest_u(trace)})")
    checks.expect(not any(frame["kde_zoom_active"] for frame in trace), "KDE Zoom was never active on the way out")
    checks.equal(kit.distinct_targets(trace), [1.0], "KDE Zoom was never given another target")
    checks.expect("overview" not in kit.kde_effects(), "KDE's own Overview was never started")
    locals_, titles = kit.trace_context()
    found = seams.jumps(trace, locals_, titles, seams.spring_peak_speed(trace, locals_, titles))
    checks.expect(not found, f"painted movement stays within the spring's peak per frame ({found[:3]})")
    kit.start_recording()
    notches(1, -1)
    checks.expect(kit.settle_overview(False), "one notch in from the overview returns to the workspace")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace)) < seams.REST_EPSILON, f"it rests at u=0 (u={kit.rest_u(trace)})")
    checks.expect(seams.is_identity(trace[-1], locals_, titles), "the painted windows are the identity at rest")


def free_zoom_below_the_overview(checks):
    kit.start_recording()
    notches(1, 1)
    kit.settle_overview(True)
    kit.quiet()
    notches(1, 1)
    kit.quiet()
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace) - (LEVEL[0] - STEP)) < 0.02, f"one more notch out in the overview goes down one KDE step to rest there (u={kit.rest_u(trace)})")
    checks.expect(not any(frame["kde_zoom_active"] for frame in trace) and kit.distinct_targets(trace) == [1.0], "KDE Zoom is never involved below the overview")
    kit.start_recording()
    notches(1, -1)
    kit.quiet()
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace) - LEVEL[0]) < 0.02, f"one notch in goes back up one step (u={kit.rest_u(trace)})")
    kit.reset_to_workspace()


def wheel_in_is_discrete(checks):
    kit.start_recording()
    notches(1, -1)
    kit.quiet()
    notches(1, -1)
    kit.quiet()
    trace = kit.finish_recording()
    targets = kit.distinct_targets(trace)
    checks.equal(targets[-1], round(kit.KDE_STEP**2, 6), f"two notches in ask KDE Zoom for two steps ({targets})")
    checks.expect(kit.kde_steps_only(trace), "KDE Zoom only ever got whole steps, never a per-frame value")
    checks.expect(max((abs(frame["u"]) for frame in trace), default=0) < seams.REST_EPSILON, "Konveyor's own zoom stays at 1 while KDE Zoom magnifies")


def out_of_the_magnifier_stops_at_one(checks):
    kit.start_recording()
    notches(6, 1)
    kit.quiet()
    trace = kit.finish_recording()
    checks.expect(not kit.overview_open() and not kit.entered(trace), "a long wheel out of KDE Zoom stops at 1 without entering the overview")
    checks.expect(kit.kde_steps_only(trace) and trace[-1]["kde_target"] == 1.0, f"KDE Zoom stepped back to exactly 1 ({kit.distinct_targets(trace)})")
    checks.expect(wait_for(lambda: "zoom" not in kit.kde_effects(), 10), "KDE Zoom is no longer active")
    time.sleep(IDLE_SECONDS)
    kit.start_recording()
    notches(1, 1)
    checks.expect(kit.settle_overview(True), "a new notch out after the wheel rested enters the overview")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace) - LEVEL[0]) < 0.01, "the overview comes to rest")
    kit.reset_to_workspace()


def in_from_the_overview_stops_at_one(checks):
    notches(1, 1)
    checks.expect(kit.settle_overview(True), "one notch out opens the overview")
    kit.start_recording()
    notches(25, -1)
    checks.expect(kit.settle_overview(False), "a long wheel in from the overview lands on the workspace")
    kit.quiet()
    trace = kit.finish_recording()
    checks.equal(kit.distinct_targets(trace), [1.0], "the wheel stopped at 1 and KDE Zoom was never asked to magnify")
    checks.expect("zoom" not in kit.kde_effects(), "KDE Zoom is not active")
    time.sleep(IDLE_SECONDS)
    kit.start_recording()
    notches(1, -1)
    kit.quiet()
    trace = kit.finish_recording()
    checks.equal(kit.distinct_targets(trace)[-1], round(kit.KDE_STEP, 6), "a new notch in after the wheel rested enters KDE Zoom")
    notches(1, 1)
    kit.quiet()
    checks.expect(wait_for(lambda: "zoom" not in kit.kde_effects(), 10), "KDE Zoom returns to rest")


if __name__ == "__main__":
    Checks().run(setup, out_to_overview_and_back, free_zoom_below_the_overview, wheel_in_is_discrete, out_of_the_magnifier_stops_at_one, in_from_the_overview_stops_at_one)
