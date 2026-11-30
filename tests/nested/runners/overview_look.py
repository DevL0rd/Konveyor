#!/usr/bin/env python3
import math
import statistics
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_config as config
import overview_kit as kit
import overview_pixels as pix
import overview_scene as scene
import seams
from checks import Checks
from fakepointer import move, wheel
from kwinsession import frame, konveyor_action, wait_for

EDGE_TOLERANCE = 3
CLEAN_FILL = 0.93
WALLPAPER_TOLERANCE = 12
WALLPAPER_DEVIATING = 0.003
RING_RADIUS = 10
CHEVRON_ZONE = 56
CHEVRON_MARGIN = 24
SEPARATOR_BAND = 3
LABEL_BAND = 24
STATE = {}


def regions():
    return {name: tuple(geometry) for name, geometry in STATE["layout"].screens.items()}


def observe(array):
    layout = STATE["layout"]
    masks = pix.window_masks(array)
    found = {}
    for title, placed in layout.windows.items():
        rect = pix.blob(masks[title], pix.region_of(layout.screens[placed.output]))
        if rect is not None:
            found[title] = (rect, pix.area(masks[title], pix.region_of(rect)) / (rect[2] * rect[3]))
    return found


def fit(observed):
    layout = STATE["layout"]
    sizes, offsets = [], {name: ([], []) for name in layout.screens}
    clean = {}
    for title, (rect, fill) in observed.items():
        placed = layout.windows[title]
        if title == scene.STICKY or fill < CLEAN_FILL or not pix.inside(rect, layout.screens[placed.output], -EDGE_TOLERANCE):
            continue
        canvas = placed.canvas
        sizes += [rect[2] / canvas[2], rect[3] / canvas[3]]
        clean[title] = (rect, canvas, placed.output)
    if not sizes:
        return None
    zoom = statistics.median(sizes)
    for rect, canvas, output in clean.values():
        offsets[output][0].append(rect[0] - zoom * canvas[0])
        offsets[output][1].append(rect[1] - zoom * canvas[1])
    origins = {name: (statistics.median(xs), statistics.median(ys)) for name, (xs, ys) in offsets.items() if xs}
    return zoom, origins, sizes


def expected_rect(zoom, origin, canvas):
    return (origin[0] + zoom * canvas[0], origin[1] + zoom * canvas[1], zoom * canvas[2], zoom * canvas[3])


def measure(checks, array, label):
    layout = STATE["layout"]
    observed = observe(array)
    fitted = fit(observed)
    if not checks.expect(fitted is not None, f"{label}: windows are painted and measurable ({sorted(observed)})"):
        return None
    zoom, origins, sizes = fitted
    checks.expect(max(abs(size / zoom - 1) for size in sizes) < 0.02, f"{label}: every window has the same scale on every output ({zoom:.4f})")
    for name in layout.screens:
        checks.expect(name in origins, f"{label}: {name} has a clean window to measure from")
    expected = {}
    for title, placed in layout.windows.items():
        if placed.output not in origins or title == scene.STICKY:
            continue
        expected[title] = expected_rect(zoom, origins[placed.output], placed.canvas)
    return zoom, origins, expected, observed


def compare(checks, result, label, titles=None):
    zoom, origins, expected, observed = result
    layout = STATE["layout"]
    bad = []
    for title, rect in expected.items():
        if titles is not None and title not in titles:
            continue
        screen = layout.screens[layout.windows[title].output]
        visible = pix.intersect(rect, screen)
        if visible is None or visible[2] < 12 or visible[3] < 12:
            continue
        if title not in observed:
            bad.append(f"{title} missing")
            continue
        seen, fill = observed[title]
        if fill >= CLEAN_FILL and pix.edge_gap(seen, visible) > EDGE_TOLERANCE:
            bad.append(f"{title} {seen} against {tuple(round(v, 1) for v in visible)}")
        elif fill < CLEAN_FILL and not pix.inside(seen, visible, EDGE_TOLERANCE):
            bad.append(f"{title} covered but outside {seen} against {visible}")
    checks.expect(not bad, f"{label}: every window is where the canvas puts it, within {EDGE_TOLERANCE} px ({'; '.join(bad)})")


def hidden_sides(result):
    zoom, origins, expected, observed = result
    layout = STATE["layout"]
    sides = {}
    for name, screen in layout.screens.items():
        if name not in origins:
            continue
        band = [(layout.tile_top, row * layout.stride + layout.tile_top, screen[2] - 2 * layout.tile_top, layout.tile_height) for row in range(layout.rows[name])]
        rects = [placed.canvas for placed in layout.on_output(name)] + band
        left = min(rect[0] for rect in rects) - layout.gap
        top = min(rect[1] for rect in rects) - layout.gap
        right = max(rect[0] + rect[2] for rect in rects) + layout.gap
        bottom = max(rect[1] + rect[3] for rect in rects) + layout.gap
        ox, oy = origins[name]
        sides[name] = {
            "left": screen[0] - (ox + zoom * left),
            "right": ox + zoom * right - (screen[0] + screen[2]),
            "top": screen[1] - (oy + zoom * top),
            "bottom": oy + zoom * bottom - (screen[1] + screen[3]),
        }
    return sides


def chevron_zone(screen, side):
    x, y, width, height = screen
    half = CHEVRON_ZONE // 2
    centre = {"left": (x + 30, y + height / 2), "right": (x + width - 30, y + height / 2), "top": (x + width / 2, y + 30), "bottom": (x + width / 2, y + height - 30)}[side]
    return (centre[0] - half, centre[1] - half, centre[0] + half, centre[1] + half)


def separator_rows(result, name):
    zoom, origins, expected, observed = result
    layout = STATE["layout"]
    if name not in origins:
        return []
    return [origins[name][1] + zoom * (row * layout.stride + layout.tile_top - layout.gap / 2) for row in range(1, layout.rows[name])]


def skip_separators(skip, result, name, screen):
    left, top, width, height = (int(value) for value in screen)
    for y in separator_rows(result, name):
        if top <= y < top + height:
            skip[max(int(y) - SEPARATOR_BAND, top) : int(y) + SEPARATOR_BAND + 1, left : left + width] = True
            skip[max(int(y) - LABEL_BAND, top) : int(y) + LABEL_BAND, left : left + width] = True


def wallpaper_only(checks, array, result, label, dim):
    layout = STATE["layout"]
    exclude = pix.all_windows(array, RING_RADIUS)
    expected = pix.dimmed(STATE["reference"], dim)
    for name, screen in layout.screens.items():
        skip = exclude.copy()
        skip_separators(skip, result, name, screen)
        for side in ("left", "right", "top", "bottom"):
            left, top, right, bottom = (int(value) for value in chevron_zone(screen, side))
            skip[top:bottom, left:right] = True
        share = pix.deviation(array, expected, skip, pix.region_of(screen), WALLPAPER_TOLERANCE)
        checks.expect(share <= WALLPAPER_DEVIATING, f"{label}: on {name} everything but the windows is the one wallpaper at {1 - dim:.2f} brightness, no cards, frames or tints ({share:.4f} deviate)")


def separators_drawn(checks, array, result):
    layout = STATE["layout"]
    expected = pix.dimmed(STATE["reference"], STATE["dim"])
    for name, screen in layout.screens.items():
        for y in separator_rows(result, name):
            if not screen[1] + 4 <= y < screen[1] + screen[3] - 4:
                continue
            x = int(screen[0] + screen[2] / 2)
            line = [abs(array[int(y) + dy, x] - expected[int(y) + dy, x]).max() for dy in (-1, 0, 1, 2)]
            checks.expect(max(line) > 12, f"{name}: the workspace separator line is drawn at y {y:.0f}")
            edge = int(screen[0] + screen[2] - 4)
            faded = [abs(array[int(y) + dy, edge] - expected[int(y) + dy, edge]).max() for dy in (-1, 0, 1, 2)]
            checks.expect(max(faded) <= 12, f"{name}: the separator fades out before the screen edge at y {y:.0f}")


def chevrons(checks, array, result, dim):
    layout = STATE["layout"]
    expected = pix.dimmed(STATE["reference"], dim)
    exclude = pix.all_windows(array, 2)
    for name, overhangs in hidden_sides(result).items():
        for side, overhang in overhangs.items():
            if abs(overhang) <= CHEVRON_MARGIN:
                continue
            left, top, right, bottom = (int(value) for value in chevron_zone(layout.screens[name], side))
            differing = pix.changed(array[top:bottom, left:right], expected[top:bottom, left:right], 40) & ~exclude[top:bottom, left:right]
            present = int(differing.sum()) >= 10
            checks.expect(present == (overhang > 0), f"{name} {side}: a chevron shows exactly when content is past that side ({overhang:.0f} px past, {int(differing.sum())} chevron pixels)")


def rest_camera(checks, result):
    zoom, origins, expected, observed = result
    layout = STATE["layout"]
    for name, screen in layout.screens.items():
        if name not in origins:
            continue
        row = layout.active_rows[name]
        tiles = [placed.canvas for placed in layout.on_output(name) if placed.row == row and not placed.floating]
        if not tiles:
            continue
        ox, oy = origins[name]
        centre_y = oy + zoom * (row * layout.stride + layout.tile_top + layout.tile_height / 2)
        checks.expect(abs(centre_y - (screen[1] + screen[3] / 2)) <= EDGE_TOLERANCE, f"{name}: the active row is centred vertically ({centre_y:.1f})")
        left, right = min(rect[0] for rect in tiles), max(rect[0] + rect[2] for rect in tiles)
        if zoom * (right - left) <= screen[2]:
            centre_x = ox + zoom * (left + right) / 2
            checks.expect(abs(centre_x - (screen[0] + screen[2] / 2)) <= EDGE_TOLERANCE, f"{name}: the active row's content is centred horizontally ({centre_x:.1f})")


def setup(checks):
    STATE["processes"] = scene.start_wallpapers(checks)
    STATE["reference"] = scene.reference_image()
    scene.build(checks)
    layout = scene.read_layout()
    STATE["layout"] = layout
    STATE["dim"] = config.number("backdrop-dim")
    scene.expect_engine_frames(checks, layout)
    checks.equal(len(layout.screens), 2, "two outputs are present")
    checks.expect(max(layout.rows.values()) >= 3, f"an output has at least three workspaces ({layout.rows})")
    first = min(layout.screens, key=lambda name: layout.screens[name][0])
    spill = [title for title, placed in layout.windows.items() if placed.canvas[0] + placed.canvas[2] > layout.screens[first][2]]
    checks.expect(bool(spill), f"a column spills past the right edge of the output at zoom 1 ({spill})")
    checks.expect(any(placed.floating for placed in layout.windows.values()), "a floating window is on a workspace")
    STATE["closed"] = pix.pixels(kit.snapshot("closed-before"))


def opens_and_closes_without_a_jump(checks):
    opened, trace, rests = kit.open_with_rects()
    locals_, titles = kit.trace_context()
    found = seams.jumps(trace, locals_, titles, seams.spring_peak_speed(trace, locals_, titles))
    checks.expect(opened and not found, f"Meta+W opens in one continuous motion ({found[:3]})")
    kit.start_recording()
    kit.reset_to_workspace()
    trace = kit.finish_recording()
    checks.expect(seams.is_identity(trace[-1], locals_, titles), "the painted windows are the identity once closed")
    after = pix.pixels(kit.snapshot("closed-after"))
    share = float(pix.changed(STATE["closed"], after).mean())
    checks.expect(share < 0.001, f"at zoom 1 the frame is the normal desktop pixel for pixel ({share:.5f} differ)")


def one_canvas_one_wallpaper(checks):
    kit.open_overview()
    kit.quiet()
    array = pix.pixels(kit.snapshot("overview-look"))
    result = measure(checks, array, "overview")
    if result is None:
        return
    STATE["u"] = math.log(result[0])
    zoom = result[0]
    layout = STATE["layout"]
    first = min(layout.screens, key=lambda name: layout.screens[name][0])
    low, high = kit.zoom_range(layout.tile_height, layout.gap, layout.screens[first][3])
    checks.expect(low - 0.01 <= zoom <= high + 0.01, f"the overview level is between three rows and two rows of the output ({zoom:.3f} in {low:.3f} to {high:.3f})")
    compare(checks, result, "overview")
    for title in ("G", "F"):
        checks.expect(title in result[3], f"{title} (the spilled column, the floating window) is painted")
    rest_camera(checks, result)
    wallpaper_only(checks, array, result, "overview", STATE["dim"])
    separators_drawn(checks, array, result)
    chevrons(checks, array, result, STATE["dim"])


def zoom_floor(checks):
    layout = STATE["layout"]
    kit.start_recording()
    move(*kit.CENTER)
    previous = None
    for _ in range(60):
        wheel(0, 15, kit.ZOOM_MODIFIERS)
        kit.quiet()
        current = seams.frames()[-1]["u"]
        if previous is not None and abs(current - previous) < 0.003:
            break
        previous = current
    floor = seams.frames()[-1]["u"]
    for _ in range(3):
        wheel(0, 15, kit.ZOOM_MODIFIERS)
        kit.quiet()
    checks.expect(abs(seams.frames()[-1]["u"] - floor) < 0.01, f"more notches do not go lower ({floor:.3f})")
    checks.expect(floor <= STATE["u"] + 0.01, f"the floor is at or under the overview level ({floor:.3f} against {STATE['u']:.3f})")
    kit.finish_recording()
    array = pix.pixels(kit.snapshot("floor"))
    result = measure(checks, array, "floor")
    if result is None:
        return
    compare(checks, result, "floor")
    for title, rect in result[2].items():
        screen = layout.screens[layout.windows[title].output]
        checks.expect(pix.inside(rect, screen, EDGE_TOLERANCE), f"floor: {title} is wholly on its output ({tuple(round(v) for v in rect)})")
    STATE["floor"] = result


def zoom_in_lands_under_the_pointer(checks):
    result = STATE["floor"]
    layout = STATE["layout"]
    target = "H"
    rect = result[2][target]
    move(round(rect[0] + rect[2] / 2), round(rect[1] + rect[3] / 2))
    for _ in range(80):
        if not kit.overview_open():
            break
        wheel(0, -15, kit.ZOOM_MODIFIERS)
        kit.quiet()
    checks.expect(not kit.overview_open(), "zooming in far enough leaves the overview")
    checks.expect(wait_for(lambda: kit.workspace_of(target) in {entry["id"] for entry in kit.workspaces() if entry["is_active"]}, 10), "it lands in the workspace under the pointer")
    kit.quiet()
    array = pix.pixels(kit.snapshot("landed"))
    seen = pix.blob(pix.window_masks(array)[target], pix.region_of(layout.screens[layout.windows[target].output]))
    real = frame(target)
    checks.expect(seen is not None and pix.edge_gap(seen, real) <= 2, f"the landed frame is that workspace's desktop ({seen} against {real})")
    konveyor_action("focus-workspace", "1")
    kit.quiet()


def teardown(checks):
    kit.reset_to_workspace()
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(setup, opens_and_closes_without_a_jump, one_canvas_one_wallpaper, zoom_floor, zoom_in_lands_under_the_pointer, teardown)
