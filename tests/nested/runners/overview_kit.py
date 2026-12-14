import json
import math
import os
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

import seams
from checks import config_path, load_config
from keycodes import KEY_CODES, MODIFIER_CODES
from kwinsession import konveyor, konveyor_action, konveyor_windows, qdbus, run_script, wait_for
from screenshot import capture_workspace

ROOT = Path(os.environ["KONVEYOR_TEST_ROOT"])
SUPER = MODIFIER_CODES["Super"]
CTRL = MODIFIER_CODES["Ctrl"]
ZOOM_MODIFIERS = (SUPER, CTRL)
KDE_STEP = 1.2
QUIET_SECONDS = 0.6
CENTER = (960, 540)


def status():
    return json.loads(konveyor("OverviewStatus"))


def overview_open():
    return json.loads(konveyor("OverviewState"))["is_open"]


def kde_effects():
    return qdbus("org.kde.KWin", "/Effects", "org.freedesktop.DBus.Properties.Get", "org.kde.kwin.Effects", "activeEffects").split()


def outputs():
    printed = run_script('for (const o of workspace.screens) { const g = o.geometry; print("MARK|" + o.name + "|" + g.x + "|" + g.y + "|" + g.width + "|" + g.height); }')
    result = {}
    for line in printed:
        name, *values = line.split("|")
        result[name] = tuple(float(value) for value in values)
    return result


def workspaces():
    return json.loads(konveyor("Workspaces"))


def active_workspace_id():
    return next(workspace["id"] for workspace in workspaces() if workspace["is_active"])


def workspace_of(title):
    return next(window["workspace_id"] for window in konveyor_windows() if window["title"] == title)


def frame_state(frame):
    return (round(frame["u"], 6), frame["phase"], round(frame["kde_target"], 6), frame["kde_zoom_active"])


def paint_state(paint):
    return tuple(round(value, 3) for value in (*paint["scale"], *paint["translation"]))


def quiet(timeout=20):
    seen = [0]
    state = [None]
    paints = {}
    since = [time.monotonic()]

    def still():
        trace = seams.frames()
        changed = False
        for frame in trace[seen[0]:]:
            if frame_state(frame) != state[0]:
                state[0] = frame_state(frame)
                changed = True
            for paint in frame["windows"]:
                if paints.get(paint["id"]) != paint_state(paint):
                    paints[paint["id"]] = paint_state(paint)
                    changed = True
        seen[0] = max(len(trace) - 1, 0)
        if changed:
            since[0] = time.monotonic()
            return False
        return time.monotonic() - since[0] >= QUIET_SECONDS

    return wait_for(still, timeout, 0.1)


def start_recording():
    seams.record()


def wheel_to_floor():
    from fakepointer import wheel

    previous = None
    for _ in range(60):
        wheel(0, 15, ZOOM_MODIFIERS)
        quiet()
        current = seams.frames()[-1]["u"]
        if previous is not None and abs(current - previous) < 0.003:
            break
        previous = current


def finish_recording():
    quiet()
    trace = seams.frames()
    seams.stop()
    return trace


def rest_u(trace):
    return trace[-1]["u"] if trace else None


def snapshot(name):
    return capture_workspace(str(ROOT / f"{name}.png"))



def changed_fraction(first, second, rect=None, threshold=24):
    width, height = first.size
    left, top, right, bottom = (0, 0, width, height) if rect is None else (int(value) for value in rect)
    differing = 0
    total = 0
    for y in range(top, bottom, 5):
        for x in range(left, right, 5):
            total += 1
            if max(abs(a - b) for a, b in zip(first.getpixel((x, y))[:3], second.getpixel((x, y))[:3])) > threshold:
                differing += 1
    return differing / max(total, 1)


def settle_overview(open_):
    return wait_for(lambda: overview_open() == open_, 30) and quiet()


def entered(trace):
    return [frame for frame in trace if frame["u"] < -seams.REST_EPSILON]


def kde_steps_only(trace):
    allowed = [KDE_STEP**power for power in range(0, 12)]
    return all(any(abs(frame["kde_target"] - value) < 1e-6 for value in allowed) for frame in trace)


def distinct_targets(trace):
    return sorted({round(frame["kde_target"], 6) for frame in trace})


def trace_context():
    return seams.local_frames(), seams.titles_by_id()


def reset_to_workspace():
    konveyor_action("close-overview")
    wait_for(lambda: not overview_open(), 30)
    quiet()


def key_tap(*names):
    from fakepointer import chord, keys

    codes = [MODIFIER_CODES[name] if name in MODIFIER_CODES else KEY_CODES[name] for name in names]
    if len(codes) == 1:
        keys((codes[0], 1), (codes[0], 0))
    else:
        chord(codes[:-1], (codes[-1], 1), (codes[-1], 0))


def open_on_workspace(title, index, client="client.qml"):
    from kwinsession import open_client

    konveyor_action("focus-workspace", str(index))
    process = open_client(title, client=client)
    return process


def rest_frame(trace):
    last = trace[-1]
    merged = {}
    for frame in reversed(trace):
        if frame_state(frame) != frame_state(last):
            break
        for paint in frame["windows"]:
            merged.setdefault(paint["id"], paint)
    return {**last, "windows": list(merged.values())}


def rests(trace):
    locals_, titles = trace_context()
    return seams.painted(rest_frame(trace), locals_, titles)


def intersection(first, second):
    left = max(first[0], second[0])
    top = max(first[1], second[1])
    right = min(first[0] + first[2], second[0] + second[2])
    bottom = min(first[1] + first[3], second[1] + second[3])
    return (left, top, right - left, bottom - top) if right > left and bottom > top else None


def shown_rects(trace):
    locals_, titles = trace_context()
    screens = list(outputs().values())
    shown = {}
    for paint in rest_frame(trace)["windows"]:
        title = titles.get(paint["id"])
        if title in locals_:
            rect = seams.painted_rect(paint)
            best = max((intersection(rect, screen) for screen in screens), key=lambda part: part[2] * part[3] if part else 0)
            shown[title] = best
    return shown


def center(rect):
    return (rect[0] + rect[2] / 2, rect[1] + rect[3] / 2)


def empty_point(rects, margin=24, step=40):
    screen = next(iter(outputs().values()))
    for y in range(int(screen[1]) + 140, int(screen[1] + screen[3]) - 140, step):
        for x in range(int(screen[0]) + 140, int(screen[0] + screen[2]) - 140, step):
            if all(not rect or intersection((x - margin, y - margin, 2 * margin, 2 * margin), rect) is None for rect in rects.values()):
                return x, y
    return None


def overview_u():
    start_recording()
    open_overview()
    trace = finish_recording()
    reset_to_workspace()
    return rest_u(trace)


def zoom_range(tile_height, gap, screen_height):
    stride = tile_height + gap
    return screen_height / (3 * stride + gap), screen_height / (2 * stride + gap)


def u_within(value, tile_height, gap, screen_height, slack=0.02):
    low, high = zoom_range(tile_height, gap, screen_height)
    return math.log(low) - slack <= value <= math.log(high) + slack


def open_overview():
    konveyor_action("open-overview")
    return settle_overview(True)


def open_with_rects():
    start_recording()
    opened = open_overview()
    trace = finish_recording()
    return opened, trace, rests(trace)


def focused_title():
    return next((window["title"] for window in konveyor_windows() if window["is_focused"]), None)


def typed_lines():
    with open(os.environ["KONVEYOR_KWIN_LOG"], errors="replace") as log:
        return [line.strip() for line in log if "konveyor-test-typed:" in line]


def workspace_order():
    return [workspace["id"] for workspace in sorted(workspaces(), key=lambda workspace: workspace["idx"])]


EFFECTS_NODE = re.compile(r"^overview-effects[ \t]*\{", re.MULTILINE)


def strip_effects(text):
    match = EFFECTS_NODE.search(text)
    if match is None:
        return text
    depth = 0
    end = match.start()
    for line in text[match.start() :].splitlines(keepends=True):
        code = line.split("//", 1)[0]
        depth += code.count("{") - code.count("}")
        end += len(line)
        if depth == 0:
            return text[: match.start()] + text[end:]
    raise RuntimeError("the overview-effects block of the config is never closed")


def effects_block(preset, *lines):
    body = "".join(f"    {line}\n" for line in lines)
    return f'overview-effects {{\n    preset "{preset}"\n{body}}}\n'


def set_effects(preset, *lines):
    text = strip_effects(config_path().read_text()).rstrip("\n")
    if not load_config(f"{text}\n\n{effects_block(preset, *lines)}"):
        raise RuntimeError(f"the config with the overview-effects preset {preset} and {list(lines)} did not load")


def replace_in_config(old, new):
    text = config_path().read_text()
    if old not in text:
        raise RuntimeError(f"the config has no {old!r} to replace")
    if not load_config(text.replace(old, new, 1)):
        raise RuntimeError(f"the config with {new!r} did not load")


set_effects(os.environ.get("KONVEYOR_TEST_EFFECTS", "none"))
