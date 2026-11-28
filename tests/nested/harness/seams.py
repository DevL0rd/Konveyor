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


def painted_rect(paint, local):
    x, y, width, height = local
    return (x + paint["translation"][0], y + paint["translation"][1], width * paint["scale"][0], height * paint["scale"][1])


def painted(frame, locals_, titles):
    rects = {}
    for paint in frame["windows"]:
        title = titles.get(paint["id"])
        if title in locals_:
            rects[title] = painted_rect(paint, locals_[title])
    return rects


def corner_travel(before, after):
    return max(
        max(abs(after[0] - before[0]), abs(after[1] - before[1])),
        max(abs(after[0] + after[2] - before[0] - before[2]), abs(after[1] + after[3] - before[1] - before[3])),
    )


def speed_bound(frame_pair, peak_speed):
    interval = frame_pair[1]["time_ms"] - frame_pair[0]["time_ms"]
    return peak_speed * max(interval, FRAME_PERIOD_MS) + 1.0


def jumps(trace, locals_, titles, peak_speed):
    found = []
    for earlier, later in zip(trace, trace[1:]):
        before = painted(earlier, locals_, titles)
        after = painted(later, locals_, titles)
        bound = speed_bound((earlier, later), peak_speed)
        for title in before.keys() & after.keys():
            travel = corner_travel(before[title], after[title])
            if travel > bound:
                found.append((title, travel, bound, later["time_ms"]))
    return found


def observed_peak_speed(trace, locals_, titles):
    peak = 0.0
    for earlier, later in zip(trace, trace[1:]):
        interval = later["time_ms"] - earlier["time_ms"]
        if interval <= 0:
            continue
        before = painted(earlier, locals_, titles)
        after = painted(later, locals_, titles)
        for title in before.keys() & after.keys():
            peak = max(peak, corner_travel(before[title], after[title]) / interval)
    return peak


def total_travel(trace, locals_, titles):
    first = painted(trace[0], locals_, titles)
    last = painted(trace[-1], locals_, titles)
    return max((corner_travel(first[title], last[title]) for title in first.keys() & last.keys()), default=0.0)


def spring_peak_speed(trace, locals_, titles, stiffness=STIFFNESS):
    omega = math.sqrt(stiffness)
    return RETARGET_MARGIN * omega / math.e * total_travel(trace, locals_, titles) / 1000.0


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


def mapped_rect(paint, local, rect):
    origin_x, origin_y = local[0], local[1]
    sx, sy = paint["scale"]
    tx, ty = paint["translation"]
    left = origin_x + (rect[0] - origin_x) * sx + tx
    top = origin_y + (rect[1] - origin_y) * sy + ty
    return (left, top, rect[2] * sx, rect[3] * sy)


def card_of(frame, title, locals_, titles, output):
    for paint in frame["windows"]:
        if titles.get(paint["id"]) == title:
            return mapped_rect(paint, locals_[title], output)
    return None
