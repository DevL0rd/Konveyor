#!/usr/bin/env python3
import statistics
import subprocess
import sys
import time
from pathlib import Path

import dbus

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_effects_support as fx
import overview_kit as kit
import overview_scene as scene
import seams
from checks import Checks
from fakepointer import move, wheel
from kwinsession import wait_for

UPOWER = Path(__file__).resolve().parent.parent / "harness" / "upower.py"
SERVICE = "org.freedesktop.UPower"
PATH = "/org/freedesktop/UPower"
CONTROL = "org.konveyor.FakeUPower"
REST_SECONDS = 2.0
SETTLE_BUDGET = 0.9
FRAMES_PER_SECOND_FLOOR = 2
COST_BUDGET_MS = 1.0
CYCLES = 3
STATE = {"services": []}


def frames_over(seconds):
    kit.start_recording()
    time.sleep(seconds)
    trace = seams.frames()
    seams.stop()
    return trace


def frames_keep_coming():
    return len(frames_over(REST_SECONDS)) >= REST_SECONDS * FRAMES_PER_SECOND_FLOOR


def settle_open(preset, *lines):
    kit.set_effects(preset, *lines)
    kit.open_overview()
    move(*kit.CENTER)
    kit.quiet()


def still_at_rest(checks, label, expected):
    first = fx.shot(f"{label}-first")
    trace = frames_over(REST_SECONDS)
    second = fx.shot(f"{label}-second")
    if expected:
        checks.expect(len(trace) >= REST_SECONDS * FRAMES_PER_SECOND_FLOOR, f"{label}: frames keep coming at rest ({len(trace)} in {REST_SECONDS} s)")
    else:
        checks.equal(len(trace), 0, f"{label}: no frame is painted at rest for {REST_SECONDS} s")
        checks.equal(fx.max_difference(first, second), 0, f"{label}: two screenshots a moment apart are identical")


def setup(checks):
    STATE["processes"] = fx.start_detail_wallpapers(checks)
    kit.open_on_workspace("D", 2)
    kit.open_on_workspace("E", 3)
    kit.open_on_workspace("A", 1, client="solid-client.qml")
    kit.open_on_workspace("B", 1, client="solid-client.qml")
    kit.quiet()
    checks.equal(len(kit.outputs()), 1, "one output is present")
    width, height = next(iter(kit.outputs().values()))[2:]
    checks.equal((width, height), (5120.0, 1440.0), "the output is 5120x1440")


def calm_presets_do_not_repaint(checks):
    for preset in ("none", "subtle", "default"):
        settle_open(preset)
        still_at_rest(checks, preset, False)
        kit.reset_to_workspace()


def start_upower(mode):
    process = subprocess.Popen([sys.executable, str(UPOWER), mode])
    STATE["services"].append(process)
    wait_for(lambda: SERVICE in dbus.SystemBus().list_names(), 20, 0.1)
    return process


def control(method, value):
    proxy = dbus.SystemBus().get_object(SERVICE, PATH)
    getattr(dbus.Interface(proxy, CONTROL), method)(value)


def stop_upower(process):
    process.terminate()
    process.wait(timeout=20)
    STATE["services"].remove(process)
    wait_for(lambda: SERVICE not in dbus.SystemBus().list_names(), 20, 0.1)


def showy_animates_and_holds_still(checks):
    settle_open("showy")
    still_at_rest(checks, "showy", True)
    kit.replace_in_config("    // reduce-motion", "    reduce-motion")
    kit.quiet()
    still_at_rest(checks, "showy with reduce-motion", False)
    kit.replace_in_config("    reduce-motion", "    // reduce-motion")
    checks.expect(wait_for(frames_keep_coming, 15, 0.3), "switching reduce-motion off restarts the frames")
    upower = start_upower("ac")
    still_at_rest(checks, "showy on mains power", True)
    control("Set", True)
    kit.quiet()
    still_at_rest(checks, "showy on battery", False)
    control("Set", False)
    checks.expect(wait_for(frames_keep_coming, 15, 0.3), "mains power restarts the frames")
    stop_upower(upower)
    kit.reset_to_workspace()


def hover_stops(checks):
    settle_open("default")
    array = fx.shot("hover-plain")
    screen = next(iter(kit.outputs().values()))
    rects = {title: fx.window_rect(array, title, screen) for title in ("A", "B")}
    if not checks.expect(all(rects.values()), f"A and B are measurable in the overview ({rects})"):
        kit.reset_to_workspace()
        return
    first, second = (tuple(round(v) for v in fx.centre_patch(rects[title], 0)[:2]) for title in ("A", "B"))
    move(*first)
    kit.quiet()
    kit.start_recording()
    move(*second)
    time.sleep(2.0)
    trace = seams.frames()
    seams.stop()
    times = [frame["time_ms"] for frame in trace]
    if checks.expect(len(times) > 1, f"moving the pointer to another window paints frames ({len(times)})"):
        spent = (times[-1] - times[0]) / 1000.0
        checks.expect(spent <= SETTLE_BUDGET, f"the frames stop within {SETTLE_BUDGET} s of the pointer move ({spent:.2f} s)")
    kit.reset_to_workspace()


def cycles():
    for _ in range(CYCLES):
        wheel(0, 15, kit.ZOOM_MODIFIERS)
        kit.settle_overview(True)
        wheel(0, -15, kit.ZOOM_MODIFIERS)
        kit.settle_overview(False)


def traced_cpu(preset):
    kit.set_effects(preset)
    move(*kit.CENTER)
    kit.start_recording()
    cycles()
    trace = seams.frames()
    seams.stop()
    kit.reset_to_workspace()
    return [frame["cpu_us"] / 1000.0 for frame in trace]


def cost(checks):
    results = {}
    for preset in ("none", "default", "showy"):
        cpu = traced_cpu(preset)
        checks.expect(len(cpu) > 10, f"{preset}: the zoom trace recorded frames ({len(cpu)})")
        results[preset] = statistics.fmean(cpu) if cpu else float("nan")
        print(f"COST {preset}: {len(cpu)} frames, Konveyor cpu {results[preset]:.3f} ms/frame mean, max {max(cpu, default=float('nan')):.3f}")
    over = results["default"] - results["none"]
    print(f"VERDICT default adds {over:+.3f} ms/frame to none on 5120x1440, showy adds {results['showy'] - results['none']:+.3f}")
    checks.expect(over < COST_BUDGET_MS, f"the default preset adds under {COST_BUDGET_MS} ms per frame over none ({over:.3f})")


def teardown(checks):
    for process in STATE["services"]:
        process.terminate()
    kit.reset_to_workspace()
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(setup, calm_presets_do_not_repaint, showy_animates_and_holds_still, hover_stops, cost, teardown)
