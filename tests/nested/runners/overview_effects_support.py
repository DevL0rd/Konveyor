import os
import subprocess
import time

import numpy as np

import overview_kit as kit
import overview_pixels as pix
import overview_scene as scene
import seams
from fakepointer import move, wheel
from kwinsession import CLIENTS, wait_for
from sessionguard import popen

PRESETS = ("none", "subtle", "default", "showy")
FAST_SPRING = "stiffness=700 epsilon"
SLOW_SPRING = "stiffness=25 epsilon"
MARGIN = 14
PATCH = 48
GRID = 24
NOISE = 3.0


def start_detail_wallpapers(checks):
    screens = kit.outputs()
    log = open(os.environ["KONVEYOR_KWIN_LOG"], "a")
    processes = []
    for name, (x, y, width, height) in screens.items():
        move(x + width / 2, y + height / 2)
        processes.append(popen(["qml6", str(CLIENTS / "detail-wallpaper-client.qml")], stdout=log, stderr=subprocess.STDOUT))
        checks.expect(wait_for(lambda: name in scene.desktop_outputs(), 60), f"the detailed wallpaper of {name} opens on {name}")
    move(*kit.CENTER)
    checks.expect(wait_for(lambda: scene.wallpaper_visible(screens), 60), "a wallpaper is drawn on every output")
    time.sleep(1.0)
    return processes


def shot(name):
    return pix.pixels(kit.snapshot(name))


def only(*lines):
    kit.set_effects("none", *lines)


def slow_zoom(on):
    kit.replace_in_config(FAST_SPRING if on else SLOW_SPRING, SLOW_SPRING if on else FAST_SPRING)


def at_overview(name):
    kit.open_overview()
    move(*kit.CENTER)
    kit.quiet()
    return shot(name)


def at_floor(name):
    kit.open_overview()
    move(*kit.CENTER)
    kit.start_recording()
    previous = None
    for _ in range(60):
        wheel(0, 15, kit.ZOOM_MODIFIERS)
        kit.quiet()
        current = seams.frames()[-1]["u"]
        if previous is not None and abs(current - previous) < 0.003:
            break
        previous = current
    kit.finish_recording()
    return shot(name)


def closed(name):
    kit.quiet()
    return shot(name)


def luma(array):
    return array[..., 0] * 0.2126 + array[..., 1] * 0.7152 + array[..., 2] * 0.0722


def linear_luminance(array):
    encoded = np.asarray(array, dtype=np.float64) / 255.0
    linear = np.where(encoded <= 0.04045, encoded / 12.92, ((encoded + 0.055) / 1.055) ** 2.4)
    return linear[..., 0] * 0.2126 + linear[..., 1] * 0.7152 + linear[..., 2] * 0.0722


def chroma(array):
    return array.max(axis=-1) - array.min(axis=-1)


def laplacian_variance(array):
    grey = luma(array)
    centre = grey[1:-1, 1:-1]
    response = 4 * centre - grey[:-2, 1:-1] - grey[2:, 1:-1] - grey[1:-1, :-2] - grey[1:-1, 2:]
    return float(response.var())


def patch(array, rect):
    left, top, width, height = (int(value) for value in rect)
    return array[top : top + height, left : left + width]


def mean_color(array, rect):
    return patch(array, rect).reshape(-1, 3).mean(axis=0)


def covered(*arrays, radius=MARGIN):
    union = np.zeros(arrays[0].shape[:2], dtype=bool)
    for array in arrays:
        union |= pix.all_windows(array, radius)
    return union


def free_patch(screen, covers, size=PATCH, avoid=()):
    left, top, width, height = (int(value) for value in screen)
    for y in range(top + 2 * size, top + height - 2 * size, GRID):
        for x in range(left + 2 * size, left + width - 2 * size, GRID):
            if covers[y : y + size, x : x + size].any():
                continue
            if any(pix.intersect((x, y, size, size), rect) for rect in avoid):
                continue
            return (x, y, size, size)
    return None


def window_rect(array, title, screen):
    return pix.blob(pix.window_masks(array)[title], pix.region_of(screen))


def centre_patch(rect, size=20):
    return (rect[0] + rect[2] / 2 - size / 2, rect[1] + rect[3] / 2 - size / 2, size, size)


def grow(rect, amount):
    return (rect[0] - amount, rect[1] - amount, rect[2] + 2 * amount, rect[3] + 2 * amount)


def share_over(first, second, rect, threshold):
    left, top, width, height = (int(value) for value in rect)
    window = np.abs(first[top : top + height, left : left + width] - second[top : top + height, left : left + width]).max(axis=2)
    return float((window > threshold).mean())


def max_difference(first, second):
    return int(np.abs(first - second).max())


def smoothstep(low, high, value):
    x = min(max((value - low) / (high - low), 0.0), 1.0)
    return x * x * (3 - 2 * x)


def vignette_alpha(point, screen, strength, radius, softness, shape):
    x, y, width, height = screen
    dx = (point[0] - (x + width / 2)) / (width / 2)
    dy = (point[1] - (y + height / 2)) / (height / 2)
    if shape == "ellipse":
        distance = float(np.hypot(dx, dy))
    else:
        border = min(point[0] - x, x + width - point[0], point[1] - y, y + height - point[1])
        distance = 1 - border / (0.5 * min(width, height))
    return strength * smoothstep(radius, radius + softness, distance)


def pause_at(delay):
    time.sleep(delay)
    seams.pause(True)
    time.sleep(0.4)


def sample_paused(name):
    array = shot(name)
    trace = seams.frames()
    locals_, titles = kit.trace_context()
    rects = {}
    for frame in trace:
        rects.update(seams.painted(frame, locals_, titles))
    seams.pause(False)
    return trace[-1]["u"], trace[-1]["t"], array, rects


def painted_cover(shape, rects, margin):
    cover = np.zeros(shape[:2], dtype=bool)
    for left, top, width, height in rects.values():
        x0, y0 = max(int(left - margin), 0), max(int(top - margin), 0)
        x1, y1 = max(int(left + width + margin), 0), max(int(top + height + margin), 0)
        cover[y0:y1, x0:x1] = True
    return cover


def pop_free(series, label, checks):
    if len(series) < 3:
        return checks.expect(False, f"{label}: enough samples were taken ({len(series)})")
    ordered = sorted(series)
    values = [value for _, value in ordered]
    span = ordered[-1][0] - ordered[0][0]
    total = abs(values[-1] - values[0])
    steps = [b - a for a, b in zip(values, values[1:])]
    direction = 1 if values[-1] >= values[0] else -1
    monotone = all(step * direction >= -NOISE for step in steps)
    bound = [2.5 * total * (ordered[i + 1][0] - ordered[i][0]) / max(span, 1e-6) + 2 * NOISE for i in range(len(steps))]
    smooth = all(abs(step) <= limit for step, limit in zip(steps, bound))
    checks.expect(monotone, f"{label}: changes one way only ({[round(v, 1) for v in values]})")
    return checks.expect(smooth, f"{label}: no step beyond what a smooth ramp allows ({[round(s, 1) for s in steps]})")
