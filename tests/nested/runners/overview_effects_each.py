#!/usr/bin/env python3
import subprocess
import sys
import time
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_config as config
import overview_effects_support as fx
import overview_kit as kit
import overview_look as look
import overview_scene as scene
from checks import Checks
from fakepointer import keys, move, wheel
from keycodes import KEY_CODES
from kwinsession import CLIENTS, konveyor_action
from sessionguard import popen

STATE = {}
VIGNETTE = {"strength": 0.6, "radius": 0.3, "softness": 0.8}
VIGNETTE_POINTS = ((0.03, 0.05), (0.97, 0.05), (0.03, 0.95), (0.97, 0.95), (0.1, 0.5), (0.9, 0.5), (0.5, 0.05), (0.5, 0.95), (0.25, 0.1), (0.75, 0.9))
SLOW_HOVER = ("overview-hover { spring damping-ratio=0.8 stiffness=900", "overview-hover { spring damping-ratio=1.0 stiffness=25")
PANEL_HEIGHT = 46


def screens():
    return STATE["layout"].screens


def first_screen():
    return min(screens().values(), key=lambda screen: screen[0])


def rect_of(title, array=None):
    layout = STATE["layout"]
    return fx.window_rect(STATE["O"] if array is None else array, title, layout.screens[layout.windows[title].output])


def setup(checks):
    STATE["processes"] = fx.start_detail_wallpapers(checks)
    STATE["reference"] = scene.reference_image()
    scene.build(checks)
    layout = scene.read_layout()
    STATE["layout"] = layout
    look.STATE.update(layout=layout, reference=STATE["reference"], dim=config.number("backdrop-dim"))
    checks.equal(len(layout.screens), 2, "two outputs are present")
    STATE["O"] = fx.at_overview("base-overview")
    kit.reset_to_workspace()
    STATE["F"] = fx.at_floor("base-floor")
    kit.reset_to_workspace()
    STATE["measure"] = look.measure(checks, STATE["O"], "base overview")
    checks.expect(STATE["measure"] is not None, "the base overview frame is measurable")


def vignette(checks):
    base = STATE["O"]
    for shape in ("ellipse", "edges"):
        fx.only(f'vignette {{ on; strength {VIGNETTE["strength"]}; radius {VIGNETTE["radius"]}; softness {VIGNETTE["softness"]}; shape "{shape}"; color "#000000"; over-windows false; }}')
        array = fx.at_overview(f"vignette-{shape}")
        kit.reset_to_workspace()
        covers = fx.covered(base, array, radius=12)
        for name, screen in screens().items():
            errors = []
            for fraction in VIGNETTE_POINTS:
                point = (screen[0] + fraction[0] * screen[2], screen[1] + fraction[1] * screen[3])
                rect = (point[0] - 4, point[1] - 4, 9, 9)
                if fx.patch(covers, rect).any():
                    continue
                ratio = fx.luma(fx.patch(array, rect)).mean() / fx.luma(fx.patch(base, rect)).mean()
                expected = 1 - fx.vignette_alpha(point, screen, VIGNETTE["strength"], VIGNETTE["radius"], VIGNETTE["softness"], shape)
                errors.append(abs(ratio - expected))
            checks.expect(len(errors) >= 4, f"{shape} vignette on {name}: enough wallpaper points to measure ({len(errors)})")
            ordered = sorted(errors)
            checks.expect(bool(ordered) and ordered[int(0.75 * (len(ordered) - 1))] <= 0.035, f"{shape} vignette on {name} darkens each point as the formula says, centred on its own output ({[round(e, 3) for e in ordered]})")


def vignette_layers(checks):
    panel = popen(["qml6", str(CLIENTS / "top-panel.qml")], stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    try:
        fx.only()
        kit.quiet()
        time.sleep(1.0)
        base = fx.at_overview("panel-base")
        kit.reset_to_workspace()
        fx.only('vignette { on; strength 0.9; radius 0.2; softness 0.6; shape "ellipse"; color "#000000"; over-windows false; }')
        under = fx.at_overview("panel-under")
        kit.reset_to_workspace()
        fx.only('vignette { on; strength 0.9; radius 0.2; softness 0.6; shape "ellipse"; color "#000000"; over-windows true; }')
        over = fx.at_overview("panel-over")
        kit.reset_to_workspace()
        screen = first_screen()
        bar = (screen[0], screen[1], screen[2], PANEL_HEIGHT)
        checks.expect(fx.share_over(base, under, bar, 2) < 0.001, "the panel is untouched by the vignette under the windows")
        checks.expect(fx.share_over(base, over, bar, 2) < 0.001, "the panel is untouched by the vignette over the windows")
        measured = []
        for title in ("A", "B", "C", "D", "E", "F", "G", "H"):
            rect = rect_of(title, base)
            if rect is None or rect[1] < PANEL_HEIGHT:
                continue
            patch = fx.centre_patch(rect, 12)
            before = fx.luma(fx.patch(base, patch)).mean()
            if before < 20:
                continue
            measured.append((title, fx.luma(fx.patch(under, patch)).mean() / before, fx.luma(fx.patch(over, patch)).mean() / before))
        checks.expect(bool(measured), "windows are measurable under the panel")
        checks.expect(all(abs(u - 1) < 0.03 for _, u, _ in measured), f"the under-windows vignette leaves every window as it was ({[(t, round(u, 3)) for t, u, _ in measured]})")
        checks.expect(any(o < 0.95 for _, _, o in measured), f"the over-windows vignette darkens windows towards the corners ({[(t, round(o, 3)) for t, _, o in measured]})")
    finally:
        panel.terminate()
        panel.wait(timeout=30)
        kit.quiet()


def blur(checks):
    base_o, base_f = STATE["O"], STATE["F"]
    fx.only("backdrop { on; blur 0.5; desaturate 0; tint \"#000000\"; tint-strength 0; parallax 0; }")
    blurred_o = fx.at_overview("blur-overview")
    kit.reset_to_workspace()
    blurred_f = fx.at_floor("blur-floor")
    kit.reset_to_workspace()
    covers = fx.covered(base_o, base_f, blurred_o, blurred_f, radius=30)
    rect = fx.free_patch(first_screen(), covers, size=96)
    if not checks.expect(rect is not None, "a wallpaper patch is free of windows at both zoom levels"):
        return
    sharp_o, sharp_f = (fx.laplacian_variance(fx.patch(a, rect)) for a in (base_o, base_f))
    soft_o, soft_f = (fx.laplacian_variance(fx.patch(a, rect)) for a in (blurred_o, blurred_f))
    checks.expect(sharp_o > 5, f"the wallpaper has detail to blur ({sharp_o:.1f})")
    checks.expect(soft_o < 0.5 * sharp_o, f"blur softens the wallpaper at the overview level ({soft_o:.2f} against {sharp_o:.2f})")
    checks.expect(soft_f < 0.5 * sharp_f, f"blur softens the wallpaper at the floor ({soft_f:.2f} against {sharp_f:.2f})")
    checks.expect(soft_f < soft_o, f"it softens further at the floor than at the overview level ({soft_f:.2f} against {soft_o:.2f})")


def desaturate_and_tint(checks):
    base = STATE["O"]
    rect = fx.free_patch(first_screen(), fx.covered(base, radius=30), size=96)
    if not checks.expect(rect is not None, "a wallpaper patch is free of windows"):
        return
    fx.only('backdrop { on; blur 0; desaturate 0.8; tint "#000000"; tint-strength 0; parallax 0; }')
    grey = fx.at_overview("desaturate")
    kit.reset_to_workspace()
    before, after = (fx.chroma(fx.patch(a, rect)).mean() for a in (base, grey))
    checks.expect(after < 0.5 * before, f"desaturate takes the colour out of the wallpaper ({after:.1f} against {before:.1f})")
    fx.only('backdrop { on; blur 0; desaturate 0; tint "#ff0000"; tint-strength 0.5; parallax 0; }')
    tinted = fx.at_overview("tint")
    kit.reset_to_workspace()
    red = fx.mean_color(tinted, rect) - fx.mean_color(base, rect)
    checks.expect(red[0] > 8 and red[0] > red[1] + 8 and red[0] > red[2] + 8, f"tint moves the wallpaper towards the tint colour ({[round(v, 1) for v in red]})")


def parallax(checks):
    fx.only('backdrop { on; blur 0; desaturate 0; tint "#000000"; tint-strength 0; parallax 0.1; }')
    before = fx.at_overview("parallax-before")
    for _ in range(3):
        wheel(15, 0)
        kit.quiet()
    after = fx.shot("parallax-after")
    screen = first_screen()
    moved = []
    for title in ("A", "B", "D", "E"):
        first, second = rect_of(title, before), rect_of(title, after)
        if first and second:
            moved.append(second[0] - first[0])
    if not checks.expect(bool(moved) and abs(float(np.median(moved))) >= 60, f"a horizontal wheel pans the canvas ({moved})"):
        kit.reset_to_workspace()
        return
    pan = float(np.median(moved))
    covers = fx.covered(before, after, radius=10)
    left, right = int(screen[0]) + 300, int(screen[0] + screen[2]) - 300
    rows = slice(int(screen[1]) + 120, int(screen[1] + screen[3]) - 120, 3)
    grey_before, grey_after = fx.luma(before), fx.luma(after)
    best = None
    for shift in range(-150, 151):
        columns = np.arange(left, right)
        valid = ~covers[rows][:, columns] & ~covers[rows][:, columns - shift]
        if valid.sum() < 2000:
            continue
        difference = np.abs(grey_after[rows][:, columns] - grey_before[rows][:, columns - shift])[valid].mean()
        if best is None or difference < best[0]:
            best = (difference, shift)
    margin = 0.1 * screen[2] / 2
    expected = margin * float(np.tanh(0.1 * pan / margin))
    checks.expect(best is not None and np.sign(best[1]) == np.sign(pan) and abs(best[1] - expected) <= max(5, 0.25 * abs(expected)), f"the wallpaper drifts {best} while the windows move {pan:.0f}, expected {expected:.1f}")
    for name, area in screens().items():
        bands = {"left": (slice(int(area[1]) + 150, int(area[1] + area[3]) - 150), slice(int(area[0]), int(area[0]) + 4)),
                 "right": (slice(int(area[1]) + 150, int(area[1] + area[3]) - 150), slice(int(area[0] + area[2]) - 4, int(area[0] + area[2])))}
        for side, (ys, xs) in bands.items():
            keep = ~covers[ys, xs]
            if keep.sum() < 100:
                continue
            seen = after[ys, xs][keep].mean(axis=0)
            reference = STATE["O"][ys, xs][keep].mean(axis=0)
            checks.expect(seen.max() > 15 and np.abs(seen - reference).max() < 14, f"{name} {side} border shows its own wallpaper, not black or the neighbour ({seen.round(0)} against {reference.round(0)})")
    kit.reset_to_workspace()


def profile(array, base, rect, screen):
    left = int(rect[0] + 0.2 * rect[2])
    right = int(rect[0] + 0.8 * rect[2])
    top = int(rect[1] + rect[3])
    limit = int(screen[1] + screen[3]) - 2
    if top + 40 > limit:
        return None
    darker = 1 - fx.luma(array[top : top + 60, left:right]).mean(axis=1) / fx.luma(base[top : top + 60, left:right]).mean(axis=1)
    return darker


def shadows(checks):
    fx.only("shadows { on; strength 0.8; radius 28; offset 10; }")
    shaded = {"overview": fx.at_overview("shadow-overview")}
    kit.reset_to_workspace()
    shaded["floor"] = fx.at_floor("shadow-floor")
    kit.reset_to_workspace()
    layout = STATE["layout"]
    screen = layout.screens[layout.windows["H"].output]
    widths = {}
    for level, base in (("overview", STATE["O"]), ("floor", STATE["F"])):
        rect = fx.window_rect(base, "H", screen)
        found = profile(shaded[level], base, rect, screen) if rect else None
        if found is None:
            continue
        for distance, expectation in ((12, 0.8 * np.exp(-((12 - 10) / 14) ** 2)), (24, 0.8 * np.exp(-((24 - 10) / 14) ** 2))):
            checks.expect(abs(found[distance] - expectation) <= 0.14, f"shadow at {distance} px below H at the {level} level is {found[distance]:.2f}, expected {expectation:.2f}")
        widths[level] = int((found >= 0.5 * found.max()).sum())
    checks.expect(bool(widths), "H has room below it to measure its shadow")
    if len(widths) == 2:
        checks.expect(abs(widths["overview"] - widths["floor"]) <= 3, f"the shadow band is as wide in pixels at two zoom levels ({widths})")


def depth(checks):
    fade, desaturate, reach = 0.5, 0.6, 0.0
    looks = f"depth {{ on; fade {fade}; desaturate {desaturate}; reach {reach}; }}"
    fx.only(looks)
    deep = fx.at_overview("depth")
    base = STATE["O"]
    d_rect, a_rect = rect_of("D"), rect_of("A")
    if not checks.expect(d_rect is not None and a_rect is not None, "A and D are measurable"):
        kit.reset_to_workspace()
        return
    kit.reset_to_workspace()
    recede = fx.smoothstep(reach, reach + 1.5, 1.0)
    for title, rect in (("D", d_rect), ("A", a_rect)):
        patch = fx.centre_patch(rect)
        light = fx.linear_luminance(fx.patch(deep, patch)).mean() / fx.linear_luminance(fx.patch(base, patch)).mean()
        colour = fx.chroma(fx.patch(deep, patch)).mean() / fx.chroma(fx.patch(base, patch)).mean()
        if title == "D":
            expected = 1 - fade * recede
            checks.expect(abs(light - expected) < 0.04 and colour < light - 0.1, f"D, one row from the view, is darker and greyer ({light:.2f} linear light against {expected:.2f}, {colour:.2f} colour)")
        else:
            checks.expect(abs(light - 1) < 0.04 and abs(colour - 1) < 0.05, f"A, in the view row, is unchanged ({light:.2f}, {colour:.2f})")
    fx.only(looks, "hover { on; lift 0.05; glow 0; glow-radius 22; glow-color \"#ff2020\"; pulse false; }")
    kit.open_overview()
    move(*(int(v) for v in fx.centre_patch(d_rect, 0)[:2]))
    kit.quiet()
    picked = fx.shot("depth-selected")
    patch = fx.centre_patch(d_rect)
    light = fx.luma(fx.patch(picked, patch)).mean() / fx.luma(fx.patch(base, patch)).mean()
    checks.expect(abs(light - 1) < 0.06, f"the hovered window in that row is not faded ({light:.2f})")
    kit.reset_to_workspace()


def hovered(name, point):
    kit.open_overview()
    move(*point)
    kit.quiet()
    return fx.shot(name)


def hover(checks):
    rect = rect_of("B")
    if not checks.expect(rect is not None, "B is measurable"):
        return
    point = tuple(int(v) for v in (rect[0] + rect[2] / 2, rect[1] + rect[3] / 2))
    fx.only()
    plain = hovered("hover-none", point)
    kit.reset_to_workspace()
    fx.only('hover { on; lift 0.08; glow 0; glow-radius 22; glow-color "#ff2020"; pulse false; }')
    lifted = hovered("hover-lift", point)
    kit.reset_to_workspace()
    before, after = fx.window_rect(plain, "B", first_screen()), fx.window_rect(lifted, "B", first_screen())
    if checks.expect(before is not None and after is not None, "B is found with and without the lift"):
        checks.expect(abs(after[2] / before[2] - 1.08) < 0.02 and abs(after[3] / before[3] - 1.08) < 0.02, f"the hovered window grows by the lift ({before[2:]} to {after[2:]})")
        checks.expect(abs((after[0] + after[2] / 2) - (before[0] + before[2] / 2)) <= 2 and abs((after[1] + after[3] / 2) - (before[1] + before[3] / 2)) <= 2, "about its centre")
        far = fx.share_over(plain, lifted, (0, 0, plain.shape[1], plain.shape[0]), 10)
        near = fx.share_over(plain, lifted, fx.grow(before, 70), 10)
        checks.expect(far - near * (fx.grow(before, 70)[2] * fx.grow(before, 70)[3]) / (plain.shape[0] * plain.shape[1]) < 0.0006, "nothing else changes")
    fx.only('hover { on; lift 0; glow 0.9; glow-radius 40; glow-color "#ff2020"; pulse false; }')
    glowing = hovered("hover-glow", point)
    kit.reset_to_workspace()
    covers = fx.covered(plain, glowing, radius=0)
    ring = np.zeros(covers.shape, dtype=bool)
    outer, inner = fx.grow(before, 36), fx.grow(before, 12)
    ring[int(outer[1]) : int(outer[1] + outer[3]), int(outer[0]) : int(outer[0] + outer[2])] = True
    ring[int(inner[1]) : int(inner[1] + inner[3]), int(inner[0]) : int(inner[0] + inner[2])] = False
    ring &= ~fx.covered(plain, glowing, radius=6)
    gain = (glowing.astype(float) - plain.astype(float))[ring].mean(axis=0)
    checks.expect(gain[0] > 6 and gain[0] > gain[1] + 4, f"a halo in the glow colour appears around the window ({gain.round(1)})")
    checks.expect(fx.share_over(plain, glowing, before, 3) < 0.002, "the window itself is unchanged by the glow")
    checks.expect(fx.share_over(plain, glowing, (0, 0, plain.shape[1], 80), 3) < 0.002, "the halo stays near the window")


def glide(checks):
    kit.replace_in_config(*SLOW_HOVER)
    try:
        for glides, label in ((True, "glides"), (False, "jumps")):
            fx.only(f"selection {{ glide {'true' if glides else 'false'}; style \"ring\"; }}")
            kit.open_overview()
            covers = fx.covered(STATE["O"], radius=30)
            free = fx.free_patch(first_screen(), covers, size=20)
            move(int(free[0]), int(free[1])) if free else None
            kit.quiet()
            start = fx.shot("glide-start")
            keys((KEY_CODES["Right"], 1), (KEY_CODES["Right"], 0))
            middle = []
            for index in range(6):
                time.sleep(0.12)
                middle.append(fx.shot(f"glide-{label}-{index}"))
            kit.quiet()
            end = fx.shot("glide-end")
            kit.reset_to_workspace()
            moved = fx.share_over(start, end, (0, 0, start.shape[1], start.shape[0]), 16)
            between = [float(((np.abs(m - start).max(axis=2) > 16) & (np.abs(m - end).max(axis=2) > 16)).mean()) for m in middle]
            checks.expect(moved > 0.0002, f"the Right key moves the selection ({moved:.5f})")
            checks.expect((max(between) > 0.0002) == glides, f"with glide {'on' if glides else 'off'} the ring {label} ({[round(b, 5) for b in between]})")
    finally:
        kit.replace_in_config(SLOW_HOVER[1], SLOW_HOVER[0])


def edge_glow(checks):
    fx.only('edge-glow { on; strength 0.9; size 64; color "#ff2020"; }')
    glowing = {"overview": fx.at_overview("edge-overview")}
    kit.reset_to_workspace()
    glowing["floor"] = fx.at_floor("edge-floor")
    kit.reset_to_workspace()
    for level, base in (("overview", STATE["O"]), ("floor", STATE["F"])):
        result = look.measure(checks, base, f"edge {level}")
        if result is None:
            continue
        for name, overhangs in look.hidden_sides(result).items():
            area = screens()[name]
            for side, overhang in overhangs.items():
                x, y, width, height = (int(v) for v in area)
                strip = {"left": (slice(y + height // 5, y + 4 * height // 5), slice(x, x + 40)), "right": (slice(y + height // 5, y + 4 * height // 5), slice(x + width - 40, x + width)),
                         "top": (slice(y, y + 40), slice(x + width // 5, x + 4 * width // 5)), "bottom": (slice(y + height - 40, y + height), slice(x + width // 5, x + 4 * width // 5))}[side]
                keep = ~fx.covered(base, glowing[level], radius=4)[strip]
                if keep.sum() < 100:
                    continue
                gain = float((glowing[level].astype(float)[strip][..., 0] - base.astype(float)[strip][..., 0])[keep].mean())
                if overhang > 2 * 64:
                    checks.expect(gain > 8, f"{level} {name} {side}: edge glow shows where content continues ({gain:.1f}, {overhang:.0f} px past)")
                elif overhang <= 0:
                    checks.expect(gain < 2, f"{level} {name} {side}: no edge glow where nothing continues ({gain:.1f})")


def separators(checks):
    fx.slow_zoom(True)
    try:
        samples = {}
        for reveal in (False, True):
            fx.only(f"separators {{ reveal {'true' if reveal else 'false'}; }}")
            kit.start_recording()
            konveyor_action("open-overview")
            fx.pause_at(0.28)
            samples[reveal] = fx.sample_paused(f"separators-{reveal}")
            kit.finish_recording()
            kit.settle_overview(True)
            samples[(reveal, "rest")] = fx.shot(f"separators-rest-{reveal}")
            kit.reset_to_workspace()
    finally:
        fx.slow_zoom(False)
    (u_off, _, off, _), (u_on, _, on, _) = samples[False], samples[True]
    checks.expect(abs(u_on - u_off) < 0.1, f"both mid-open frames are at about the same zoom ({u_on:.3f}, {u_off:.3f})")
    area = first_screen()
    rows = np.abs(on - off).max(axis=2)[int(area[1]) : int(area[1] + area[3]), int(area[0]) : int(area[0] + area[2])] > 10
    heaviest = int(rows.sum(axis=1).max())
    checks.expect(heaviest > 0.1 * area[2], f"mid-open the separator line is shorter with reveal on ({heaviest} px of the busiest row differ)")
    checks.expect(fx.share_over(samples[(False, "rest")], samples[(True, "rest")], (0, 0, on.shape[1], on.shape[0]), 10) < 0.0005, "at rest reveal changes nothing")


def teardown(checks):
    kit.reset_to_workspace()
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(setup, vignette, vignette_layers, blur, desaturate_and_tint, parallax, shadows, depth, hover, glide, edge_glow, separators, teardown)
