import json
import math

from kwinsession import konveyor, konveyor_windows, run_script, wait_for

REST_EPSILON = 1e-4
IDENTITY_TOLERANCE = 0.5
SCALE_TOLERANCE = 0.001
FRAME_PERIOD_MS = 1000.0 / 60.0
STIFFNESS = 700.0
RETARGET_MARGIN = 1.5


def debug(name, **arguments):
    answer = konveyor("Action", json.dumps({"debug": name, **arguments}))
    if answer:
        raise RuntimeError(f"debug {name}: {answer}")


def record():
    debug("zoom-trace", on=True)


def stop():
    debug("zoom-trace", on=False)


def pause(on=True):
    debug("zoom-pause", on=on)


def pause_after(seconds):
    debug("zoom-pause", after=seconds)


def zoom_paused():
    return json.loads(konveyor("ZoomTrace"))["zoom_paused"]


def frames():
    return json.loads(konveyor("ZoomTrace"))["frames"]


def wait_for_frames(minimum, timeout=30):
    return wait_for(lambda: len(frames()) >= minimum, timeout)


def local_frames():
    printed = run_script(
        'for (const w of workspace.windowList()) { if (!w.deleted && w.normalWindow) { const g = w.frameGeometry; '
        'print("MARK|" + w.caption + "|" + g.x + "|" + g.y + "|" + g.width + "|" + g.height); } }'
    )
    result = {}
    for line in printed:
        title, *values = line.split("|")
        result[title] = tuple(float(value) for value in values)
    return result


def titles_by_id():
    return {window["id"]: window["title"] for window in konveyor_windows()}


def painted_rect(paint):
    x, y, width, height = paint["frame"]
    return (x + paint["translation"][0], y + paint["translation"][1], width * paint["scale"][0], height * paint["scale"][1])


def painted(frame, locals_, titles):
    rects = {}
    for paint in frame["windows"]:
        title = titles.get(paint["id"])
        if title in locals_:
            rects[title] = painted_rect(paint)
    return rects


def corner_travel(before, after):
    return max(
        max(abs(after[0] - before[0]), abs(after[1] - before[1])),
        max(abs(after[0] + after[2] - before[0] - before[2]), abs(after[1] + after[3] - before[1] - before[3])),
    )


def speed_bound(frame_pair, peak_speed):
    interval = frame_pair[1]["time_ms"] - frame_pair[0]["time_ms"]
    return peak_speed * max(interval, FRAME_PERIOD_MS) + 1.0


def view_pairs(trace):
    last = {}
    for frame in trace:
        earlier = last.get(frame["view"])
        if earlier is not None:
            yield earlier, frame
        last[frame["view"]] = frame


def jumps(trace, locals_, titles, peak_speed):
    found = []
    for earlier, later in view_pairs(trace):
        before = painted(earlier, locals_, titles)
        after = painted(later, locals_, titles)
        bound = speed_bound((earlier, later), peak_speed)
        for title in before.keys() & after.keys():
            travel = corner_travel(before[title], after[title])
            if travel > bound:
                found.append((title, travel, bound, later["time_ms"]))
    return found


def total_travel(trace, locals_, titles):
    ends = {}
    for frame in trace:
        for title, rect in painted(frame, locals_, titles).items():
            ends.setdefault((frame["view"], title), [rect, rect])[1] = rect
    return max((corner_travel(first, last) for first, last in ends.values()), default=0.0)


def log_zoom_factor(trace):
    zooms = [frame["z"] for frame in trace]
    high, low = max(zooms, default=1.0), min(zooms, default=1.0)
    if high - low < 1e-6:
        return 1.0
    return max(1.0, math.log(high / low) * high / (high - low))


def spring_peak_speed(trace, locals_, titles, stiffness=STIFFNESS):
    omega = math.sqrt(stiffness)
    return RETARGET_MARGIN * log_zoom_factor(trace) * omega / math.e * total_travel(trace, locals_, titles) / 1000.0


def u_series(trace):
    return [frame["u"] for frame in trace]


def u_steps(trace):
    series = u_series(trace)
    return [abs(later - earlier) for earlier, later in zip(series, series[1:])]


def at_rest(trace, count=3):
    tail = trace[-count:]
    return len(tail) == count and max(frame["u"] for frame in tail) - min(frame["u"] for frame in tail) < REST_EPSILON


def identity_offsets(frame, locals_, titles):
    scale = 0.0
    translation = 0.0
    for paint in frame["windows"]:
        if titles.get(paint["id"]) not in locals_:
            continue
        scale = max(scale, abs(paint["scale"][0] - 1), abs(paint["scale"][1] - 1))
        translation = max(translation, abs(paint["translation"][0]), abs(paint["translation"][1]))
    return scale, translation


def is_identity(frame, locals_, titles):
    scale, translation = identity_offsets(frame, locals_, titles)
    return scale <= SCALE_TOLERANCE and translation <= IDENTITY_TOLERANCE


def below_zero(trace):
    return [frame for frame in trace if frame["u"] < -REST_EPSILON]


def scales(frame, titles):
    return {titles[paint["id"]]: paint["scale"][0] for paint in frame["windows"] if paint["id"] in titles}


def same_scale(frame, titles, tolerance=1e-3):
    values = list(scales(frame, titles).values())
    return bool(values) and max(values) - min(values) <= tolerance
