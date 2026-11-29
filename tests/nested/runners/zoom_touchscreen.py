#!/usr/bin/env python3
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import seams
from checks import Checks
from fakepointer import touch

LEVEL = [None]
START = 300


def closed_radius():
    return round(START * math.exp(0.7 * LEVEL[0]))


def setup(checks):
    checks.expect(kit.status()["enabled"], "the overview is available")
    LEVEL[0] = kit.overview_u()


def spread_together_and_apart(checks):
    kit.start_recording()
    touch(4, *kit.CENTER, radius=START, end_radius=closed_radius(), steps=30, settle=False)
    checks.expect(kit.settle_overview(True), "a 4-finger spread closing most of the way to the overview opens it")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace) - LEVEL[0]) < 0.01, f"it settles at the overview zoom (u={kit.rest_u(trace)})")
    checks.expect(min(frame["u"] for frame in trace) >= LEVEL[0] - 0.5, "the rubber band under the overview stays small")
    checks.expect(not any(frame["kde_zoom_active"] for frame in trace), "KDE Zoom stays out of it")
    locals_, titles = kit.trace_context()
    found = seams.jumps(trace, locals_, titles, seams.spring_peak_speed(trace, locals_, titles))
    checks.expect(not found, f"no painted window jumps between frames ({found[:3]})")
    kit.start_recording()
    touch(4, *kit.CENTER, radius=closed_radius(), end_radius=round(closed_radius() * math.exp(-0.9 * LEVEL[0])), steps=30, settle=False)
    checks.expect(kit.settle_overview(False), "spreading apart most of the way back closes it")
    trace = kit.finish_recording()
    checks.expect(abs(kit.rest_u(trace)) < seams.REST_EPSILON, f"it rests at u=0 (u={kit.rest_u(trace)})")
    checks.equal(kit.distinct_targets(trace), [1.0], "closing asks KDE Zoom for nothing")
    checks.expect(seams.is_identity(trace[-1], locals_, titles), "the painted windows are the identity at rest")


def swipe_is_not_a_pinch(checks):
    kit.start_recording()
    touch(4, *kit.CENTER, dy=-300, radius=40, steps=24, settle=False)
    kit.quiet()
    trace = kit.finish_recording()
    checks.expect(not kit.overview_open(), "a 4-finger vertical swipe does not zoom")
    checks.expect(max((abs(frame["u"]) for frame in trace), default=0) < seams.REST_EPSILON, "no zoom frame was produced by the swipe")


if __name__ == "__main__":
    Checks().run(setup, spread_together_and_apart, swipe_is_not_a_pinch)
