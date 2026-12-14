#!/usr/bin/env python3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap_support as ms
import overview_config as config
import overview_effects_support as fx
import overview_kit as kit
import overview_look as look
import overview_scene as scene
from checks import Checks
from fakepointer import Held, click, move
from kwinsession import konveyor_action

STATE = {}
DELAYS = (0.1, 0.2, 0.3, 0.45, 0.6, 0.8, 1.1)
EXPAND_DELAYS = (0.1, 0.2, 0.3, 0.4, 0.45, 0.5, 0.6, 0.7, 0.8, 1.1)
MORPH_ARRIVAL = 0.6
CANDIDATES = [(x, y) for y in (0.08, 0.3, 0.55, 0.8) for x in (0.06, 0.3, 0.55, 0.8)]
PATCH = 64


def screens():
    return STATE["layout"].screens


def first_screen():
    return min(screens().values(), key=lambda screen: screen[0])


def setup(checks):
    STATE["processes"] = fx.start_detail_wallpapers(checks)
    scene.build(checks)
    layout = scene.read_layout()
    STATE["layout"] = layout
    checks.equal(len(layout.screens), 2, "two outputs are present")
    fx.only()
    STATE["O"] = fx.at_overview("plain-overview")
    STATE["D"] = fx.window_rect(STATE["O"], "D", layout.screens[layout.windows["D"].output])
    checks.expect(STATE["D"] is not None, "D is measurable in the plain overview")
    STATE["landed"] = land_on_d("plain-landed")
    STATE["closed"] = fx.closed("plain-closed-after-landing")
    look.STATE.update(layout=layout, reference=STATE["closed"], dim=config.number("backdrop-dim"))


def land_on_d(name):
    rect = STATE["D"]
    click(round(rect[0] + rect[2] / 2), round(rect[1] + rect[3] / 2))
    landed = kit.settle_overview(False)
    kit.quiet()
    array = fx.shot(name)
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    return array if landed else None


def identity(checks):
    if not checks.expect(STATE["D"] is not None and STATE["landed"] is not None, "the plain landing on D is the reference"):
        return
    for preset in fx.PRESETS:
        kit.set_effects("none")
        plain = fx.closed(f"plain-before-{preset}")
        kit.set_effects(preset)
        kit.quiet()
        checks.expect(fx.max_difference(fx.shot(f"closed-{preset}"), plain) <= 1, f"{preset}: at zoom 1 the frame is the plain desktop within 1 per channel")
        kit.open_overview()
        kit.reset_to_workspace()
        kit.quiet()
        checks.expect(fx.max_difference(fx.shot(f"escaped-{preset}"), plain) <= 1, f"{preset}: after the overview opens and closes the desktop is plain again")
        kit.open_overview()
        landed = land_on_d(f"landed-{preset}")
        checks.expect(landed is not None, f"{preset}: clicking D lands")
        checks.expect(landed is not None and fx.max_difference(landed, STATE["landed"]) <= 1, f"{preset}: the landed frame is the plain landed desktop of that workspace")
    kit.set_effects("none")


def window_patch(rects, title):
    rect = rects.get(title)
    return None if rect is None else fx.centre_patch(rect, 12)


def collect(samples, label, checks, windows_from=0.0, painted_cover=True):
    series = {}
    windows = []
    for u, t, array, rects in samples:
        patch = window_patch(rects, "A")
        if patch is not None and t >= windows_from:
            windows.append((u, float(fx.luma(fx.patch(array, patch)).mean())))
        covers = fx.covered(array, radius=10)
        if painted_cover:
            covers |= fx.painted_cover(array.shape, rects, 10)
        else:
            covers |= fx.shaded_covered(array, 10)
        screen = first_screen()
        for index, (fraction_x, fraction_y) in enumerate(CANDIDATES):
            rect = (screen[0] + fraction_x * screen[2], screen[1] + fraction_y * screen[3], PATCH, PATCH)
            if not fx.patch(covers, rect).any():
                series.setdefault(index, []).append((u, float(fx.luma(fx.patch(array, rect)).mean())))
    usable = [values for values in series.values() if len(values) >= 4]
    checks.expect(len(usable) >= 2, f"{label}: wallpaper patches stay free of windows through the move ({sorted(len(v) for v in series.values())})")
    for index, values in list(series.items())[:6]:
        if len(values) >= 4:
            fx.pop_free(values, f"{label} wallpaper patch {index}", checks)
    if len(windows) >= 4:
        fx.pop_free(windows, f"{label} window patch", checks)


def sample_open(label, delays, launch):
    samples = []
    for delay in delays:
        kit.start_recording()
        launch()
        fx.pause_at(delay)
        samples.append(fx.sample_paused(f"{label}-{delay}"))
        kit.finish_recording()
        kit.settle_overview(True)
        kit.reset_to_workspace()
    return samples


def sample_close(label, delays):
    samples = []
    for delay in delays:
        kit.open_overview()
        kit.start_recording()
        konveyor_action("close-overview")
        fx.pause_at(delay)
        samples.append(fx.sample_paused(f"{label}-{delay}"))
        kit.finish_recording()
        kit.settle_overview(False)
    return samples


def continuity(checks):
    fx.slow_zoom(True)
    try:
        for preset in ("default", "showy"):
            kit.set_effects(preset)
            collect(sample_open(f"open-{preset}", DELAYS, lambda: konveyor_action("open-overview")), f"{preset} opening", checks)
            collect(sample_close(f"close-{preset}", DELAYS), f"{preset} closing", checks)
    finally:
        fx.slow_zoom(False)
        kit.set_effects("none")


def minimap_target(checks):
    ms.STATE["baseline"] = kit.snapshot("minimap-baseline")
    rect = ms.minimap_rect(ms.held_snapshot("minimap-find"))
    checks.expect(rect is not None, "the minimap is found")
    return (round(rect[0] + rect[2] * 0.9), round(rect[1] + rect[3] * 0.7)) if rect else (1800, 1000)


def expand(target, delay=None):
    with Held() as pointer:
        pointer.send((ms.KEY_META, 1))
        time.sleep(ms.AFTER_DELAY)
        pointer.send(f"move:{target[0]}:{target[1]}")
        time.sleep(0.2)
        pointer.send("button:272:1", "button:272:0")
        sample = None
        if delay is not None:
            fx.pause_at(delay)
            sample = fx.sample_paused(f"expand-{delay}")
        kit.settle_overview(True)
        pointer.send((ms.KEY_META, 0))
    return sample


def minimap_expand(checks):
    kit.set_effects("default")
    target = minimap_target(checks)
    fx.slow_zoom(True)
    try:
        samples = []
        for delay in EXPAND_DELAYS:
            kit.start_recording()
            samples.append(expand(target, delay))
            kit.finish_recording()
            kit.reset_to_workspace()
        collect(samples, "default minimap expand", checks, windows_from=MORPH_ARRIVAL, painted_cover=False)
    finally:
        fx.slow_zoom(False)
    expand(target)
    move(*kit.CENTER)
    kit.quiet()
    expanded = fx.shot("expanded")
    kit.reset_to_workspace()
    konveyor_action("open-overview")
    kit.settle_overview(True)
    move(*kit.CENTER)
    kit.quiet()
    shortcut = fx.shot("shortcut")
    kit.reset_to_workspace()
    share = fx.share_over(expanded, shortcut, (0, 0, expanded.shape[1], expanded.shape[0]), 10)
    checks.expect(share < 0.001, f"the minimap expand lands on the Meta+W frame ({share:.5f} differ)")
    kit.set_effects("none")


def teardown(checks):
    kit.reset_to_workspace()
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(setup, identity, continuity, minimap_expand, teardown)
