#!/usr/bin/env python3
import os
import statistics
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import virtualtouchpad as touchpad
from checks import Checks, default_config, load_config
from fakepointer import Held, move, wheel
from kwinsession import CLIENTS, konveyor_action, konveyor_windows, wait_for
from overview_perf_support import COUNTER_CLIENT, CpuSampler, FrameLog, analyse, kwin_pid, percentile, process_cpu_seconds

ROOT = Path(os.environ["KONVEYOR_TEST_ROOT"])
SCRATCH = ROOT / "perf"
SETTLE_SECONDS = 1.0
TARGET_MS = 0.5
MONITORS = 2
WORKSPACES = 6
WINDOWS_PER_WORKSPACE = 10
IDLE_SECONDS = 6.0
REST_SECONDS = 4.0
PINCH_CYCLES = 4
PAN_ROUNDS = 4
MINIMAP_HOLDS = 3
MINIMAP_HOLD_SECONDS = 2.5
KEY_META = kit.SUPER
PACE = "Pace"
HELD = "Held"

frame_log = FrameLog()
sampler = None
clients = {}
results = {}


def launch_counter(label):
    SCRATCH.mkdir(exist_ok=True)
    source = SCRATCH / "counter-client.qml"
    source.write_text(COUNTER_CLIENT)
    process = subprocess.Popen(["qml6", str(source), "--", label], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    frame_log.attach(process.stdout)
    clients[label] = process
    if not wait_for(lambda: label in {window["title"] for window in konveyor_windows()}, 60):
        raise RuntimeError(f"the {label} window never appeared")


def fill_workspace(prefix):
    log = open(os.environ["KONVEYOR_KWIN_LOG"], "a")
    titles = [f"{prefix}{index}" for index in range(WINDOWS_PER_WORKSPACE)]
    clients[prefix] = [subprocess.Popen(["qml6", str(CLIENTS / "client.qml"), "--", title, "640", "420"], stdout=log, stderr=subprocess.STDOUT) for title in titles]
    if not wait_for(lambda: set(titles) <= {window["title"] for window in konveyor_windows()}, 120):
        raise RuntimeError(f"the windows {prefix}* never all appeared")


def calm(seconds=SETTLE_SECONDS):
    time.sleep(seconds)


def settle(open_):
    return wait_for(lambda: kit.overview_open() == open_, 30) and calm() is None


def open_overview():
    konveyor_action("open-overview")
    return settle(True)


def close_overview():
    konveyor_action("close-overview")
    return settle(False)


def build_scene():
    for index in range(WORKSPACES):
        konveyor_action("focus-workspace", str(index + 1))
        if index == 0:
            launch_counter(PACE)
            konveyor_action("move-window-to-monitor-right")
            konveyor_action("focus-monitor-left")
        if index == WORKSPACES - 1:
            launch_counter(HELD)
        fill_workspace(f"W{index}-")
    konveyor_action("focus-workspace", "1")
    calm()


def measure(name, action):
    held_before = process_cpu_seconds(clients[HELD])
    start = time.monotonic()
    action()
    end = time.monotonic()
    held_cpu = process_cpu_seconds(clients[HELD]) - held_before
    figures = analyse(frame_log.between(PACE, start, end), sampler.between(start, end))
    figures["held_percent"] = held_cpu / (end - start) * 100.0
    figures["held_fps"] = len(frame_log.between(HELD, start, end)) / (end - start)
    results[name] = figures
    print(
        f"{name:14} {figures['seconds']:5.1f}s {figures['frames']:4d} frames ({figures['fps']:4.1f}/s) | KWin main thread "
        f"{figures['main_ms_per_frame']:.2f} ms/frame (p95 {figures['main_p95']:.2f}, max {figures['main_max']:.2f}, {figures['main_percent']:.0f}% of a core), "
        f"all threads {figures['all_ms_per_frame']:.2f} ms/frame | presented interval p50 {figures['interval_p50']:.1f} p95 {figures['interval_p95']:.1f} "
        f"max {figures['interval_max']:.1f} ms, late {figures['late']} | held client {figures['held_percent']:.1f}% of a core at {figures['held_fps']:.1f} fps"
    )
    return figures


def excess(name):
    return results[name]["main_ms_per_frame"] - results["idle-off"]["main_ms_per_frame"]


def verdict(checks, name):
    over = excess(name)
    p95_over = results[name]["main_p95"] - results["idle-off"]["main_ms_per_frame"]
    status = "within" if over <= TARGET_MS and p95_over <= TARGET_MS else "above"
    print(f"VERDICT {name}: KWin main thread is {over:+.3f} ms/frame mean and {p95_over:+.3f} ms/frame p95 over the idle baseline, {status} the {TARGET_MS} ms Konveyor target")
    return status == "within"


def traced_cpu_ms(action):
    kit.seams.record()
    try:
        action()
        frames = kit.seams.frames()
    finally:
        kit.seams.stop()
    return [frame["cpu_us"] / 1000.0 for frame in frames]


def konveyor_verdict(checks, name, action):
    cpu = traced_cpu_ms(action)
    checks.expect(len(cpu) > 0, f"the zoom trace recorded frames during {name}")
    p95 = percentile(cpu, 0.95)
    mean = statistics.fmean(cpu) if cpu else float("nan")
    print(f"VERDICT konveyor {name}: {len(cpu)} frames, Konveyor's own cpu {mean:.3f} ms/frame mean, p95 {p95:.3f}, max {max(cpu, default=float('nan')):.3f}")
    checks.expect(p95 <= TARGET_MS, f"Konveyor's own cpu per frame during {name} is within {TARGET_MS} ms at p95 ({p95:.3f})")


def rest_in_overview():
    open_overview()
    time.sleep(REST_SECONDS)
    close_overview()


def pinch_cycles():
    for _ in range(PINCH_CYCLES):
        touchpad.pinch(4, 0.5)
        settle(True)
        touchpad.pinch(4, 2.0)
        settle(False)


def wheel_zoom_cycles():
    for _ in range(PINCH_CYCLES):
        wheel(0, 15, kit.ZOOM_MODIFIERS)
        settle(True)
        wheel(0, -15, kit.ZOOM_MODIFIERS)
        settle(False)


def pan_wheel():
    for _ in range(PAN_ROUNDS):
        for dx, dy in ((0, 15), (0, 15), (0, -15), (0, -15), (15, 0), (-15, 0)):
            wheel(dx, dy)
            time.sleep(0.5)


def pan_switch():
    for _ in range(PAN_ROUNDS):
        for action in ("focus-workspace-down", "focus-workspace-up"):
            konveyor_action(action)
            time.sleep(0.5)


def minimap_holds():
    for _ in range(MINIMAP_HOLDS):
        with Held() as keys:
            keys.send((KEY_META, 1))
            time.sleep(MINIMAP_HOLD_SECONDS)
            keys.send((KEY_META, 0))
        time.sleep(0.8)


def setup(checks):
    global sampler
    status = kit.status()
    checks.expect(status["enabled"] and status["kde_zoom"] and status["opengl"], f"the overview, KDE Zoom and OpenGL are available ({status})")
    touchpad.add()
    move(*kit.CENTER)
    existing = len(konveyor_windows())
    build_scene()
    screens = kit.outputs()
    checks.equal(len(screens), MONITORS, "two outputs are present")
    windows = konveyor_windows()
    checks.equal(len(windows), existing + WORKSPACES * WINDOWS_PER_WORKSPACE + 2, f"every window is managed ({existing} were already open)")
    per_workspace = {}
    for window in windows:
        per_workspace[window["workspace_id"]] = per_workspace.get(window["workspace_id"], 0) + 1
    print(f"scene: {len(windows)} windows on {len(per_workspace)} workspaces {sorted(per_workspace.values())}, outputs {screens}")
    checks.expect(len(per_workspace) == WORKSPACES + 1, f"the windows spread over six workspaces plus the pacing client's on the other output ({len(per_workspace)})")
    for label in (PACE, HELD):
        print(f"{label}: {next(window for window in windows if window['title'] == label)}")
    outputs_of = {workspace["id"]: workspace["output"] for workspace in kit.workspaces()}
    pace_output = outputs_of[kit.workspace_of(PACE)]
    switched_output = next(workspace["output"] for workspace in kit.workspaces() if workspace["is_focused"])
    checks.expect(pace_output != switched_output, f"the pacing client sits on {pace_output}, not on {switched_output} where the workspaces switch")
    print(f"active workspace {kit.active_workspace_id()}, KWin geometry {kit.seams.local_frames().get(HELD)} for {HELD}")
    sampler = CpuSampler(kwin_pid())
    sampler.start()
    checks.expect(wait_for(lambda: len(frame_log.between(PACE, time.monotonic() - 2, time.monotonic())) > 20, 20), "the pacing client receives frame callbacks")


def idle_costs(checks):
    measure("idle-on", lambda: time.sleep(IDLE_SECONDS))
    off_config = default_config().replace("overview {\n    on\n", "overview {\n    off\n", 1).replace("minimap {\n    on\n", "minimap {\n    off\n", 1)
    checks.expect(off_config != default_config() and load_config(off_config), "a config with the overview and minimap off loads")
    calm()
    measure("idle-off", lambda: time.sleep(IDLE_SECONDS))
    checks.expect(load_config(default_config()), "the default config loads again")
    calm()
    measure("idle-on-again", lambda: time.sleep(IDLE_SECONDS))
    spread = max(abs(results[name]["main_ms_per_frame"] - results["idle-off"]["main_ms_per_frame"]) for name in ("idle-on", "idle-on-again"))
    print(f"VERDICT idle: with the overview on, KWin's main thread differs from off by at most {spread:.3f} ms/frame (measurement noise included)")
    checks.expect(spread <= TARGET_MS, f"idle cost with the overview on is within {TARGET_MS} ms/frame of off ({spread:.3f})")


def overview_rest(checks):
    open_overview()
    measure("overview-rest", lambda: time.sleep(REST_SECONDS))
    close_overview()
    verdict(checks, "overview-rest")


def zoom_gesture(checks):
    measure("zoom-pinch", pinch_cycles)
    close_overview()
    verdict(checks, "zoom-pinch")
    measure("zoom-wheel", wheel_zoom_cycles)
    close_overview()
    verdict(checks, "zoom-wheel")


def konveyor_cost(checks):
    konveyor_verdict(checks, "zoom-pinch", pinch_cycles)
    close_overview()
    konveyor_verdict(checks, "zoom-wheel", wheel_zoom_cycles)
    close_overview()
    konveyor_verdict(checks, "overview-rest", rest_in_overview)


def overview_pan(checks):
    open_overview()
    measure("pan-wheel", pan_wheel)
    verdict(checks, "pan-wheel")
    measure("pan-switch", pan_switch)
    verdict(checks, "pan-switch")
    close_overview()


def minimap_cost(checks):
    measure("minimap-hold", minimap_holds)
    verdict(checks, "minimap-hold")
    measure("after-release", lambda: time.sleep(IDLE_SECONDS / 2))
    states = ("idle-off", "idle-on", "overview-rest", "minimap-hold", "after-release")
    print("held client on an inactive workspace: " + ", ".join(f"{name} {results[name]['held_fps']:.1f} fps {results[name]['held_percent']:.1f}%" for name in states))
    wake = max(results[name]["held_fps"] for name in ("overview-rest", "minimap-hold")) - results["idle-off"]["held_fps"]
    print(f"VERDICT held clients: the overview and minimap raise the held client by {wake:+.1f} fps over the overview-off idle baseline")


def teardown(checks):
    sampler.stop()
    for entry in clients.values():
        for process in entry if isinstance(entry, list) else [entry]:
            process.terminate()
    for entry in clients.values():
        for process in entry if isinstance(entry, list) else [entry]:
            process.wait(timeout=20)


if __name__ == "__main__":
    Checks().run(setup, idle_costs, overview_rest, zoom_gesture, konveyor_cost, overview_pan, minimap_cost, teardown)
