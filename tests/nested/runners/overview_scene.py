import os
import subprocess
import time
from dataclasses import dataclass

import overview_config as config
import overview_kit as kit
import overview_pixels as pix
from fakepointer import move
from kwinsession import CLIENTS, activate, frame, frames, konveyor_action, konveyor_windows, open_client, run_script, wait_for
from sessionguard import popen

STICKY = "P"


@dataclass
class Placed:
    title: str
    output: str
    row: int
    floating: bool
    workspace: int
    canvas: tuple


@dataclass
class Layout:
    windows: dict
    screens: dict
    stride: float
    tile_height: float
    tile_top: float
    gap: float
    rows: dict
    active_rows: dict

    def canvas_rect(self, title):
        return self.windows[title].canvas

    def on_output(self, output):
        return [placed for placed in self.windows.values() if placed.output == output]


def wallpaper_visible(screens):
    image = kit.snapshot("wallpaper-wait")
    pixels = pix.pixels(image)
    return all(pixels[int(y + height / 2), int(x + width / 2)].max() > 8 for x, y, width, height in screens.values())


def desktop_outputs():
    return run_script('for (const w of workspace.stackingOrder) { if (w.desktopWindow) { print("MARK|" + w.output.name); } }')


def start_wallpapers(checks, client="wallpaper-client.qml", label="wallpaper"):
    screens = kit.outputs()
    log = open(os.environ["KONVEYOR_KWIN_LOG"], "a")
    processes = []
    for name, (x, y, width, height) in screens.items():
        move(x + width / 2, y + height / 2)
        processes.append(popen(["qml6", str(CLIENTS / client)], stdout=log, stderr=subprocess.STDOUT))
        checks.expect(wait_for(lambda: name in desktop_outputs(), 60), f"the {label} of {name} opens on {name}")
    move(*kit.CENTER)
    checks.expect(wait_for(lambda: wallpaper_visible(screens), 60), "a wallpaper is drawn on every output")
    return processes


def stop_wallpapers(processes):
    for process in processes:
        process.terminate()
        process.wait(timeout=30)


def make_sticky(title):
    run_script(f'for (const w of workspace.windowList()) {{ if (w.caption == "{title}") {{ w.onAllDesktops = true; }} }}')


def build(checks, sticky=True):
    move(*kit.CENTER)
    for title in ("A", "B", "C", "G"):
        open_client(title, client="solid-client.qml")
    activate("C")
    konveyor_action("move-column-to-monitor-right")
    checks.expect(wait_for(lambda: frame("C")[0] >= 1920), "C moved to the second output")
    activate("A")
    konveyor_action("focus-workspace", "2")
    for title in ("D", "E", "F"):
        open_client(title, client="solid-client.qml")
    activate("F")
    konveyor_action("toggle-window-floating")
    konveyor_action("set-window-width", "30%")
    konveyor_action("set-window-height", "40%")
    if sticky:
        open_client(STICKY, client="solid-client.qml")
        activate(STICKY)
        make_sticky(STICKY)
    konveyor_action("focus-workspace", "3")
    open_client("H", client="solid-client.qml")
    konveyor_action("focus-workspace", "1")
    activate("A")
    konveyor_action("focus-column-first")
    move(*kit.CENTER)
    time.sleep(0.5)
    kit.quiet()


def pair(value):
    return float(value[0]), float(value[1])


def read_layout():
    screens = kit.outputs()
    spaces = {workspace["id"]: workspace for workspace in kit.workspaces()}
    active = {workspace["output"]: workspace["idx"] for workspace in spaces.values() if workspace["is_active"]}
    windows = konveyor_windows()
    gap = config.number("gaps")
    tiles = [window for window in windows if not window["is_floating"]]
    tile_height = max(pair(window["layout"]["tile_size"])[1] for window in tiles)
    reference = None
    for window in tiles:
        workspace = spaces[window["workspace_id"]]
        if workspace["idx"] == active[workspace["output"]]:
            reference = pair(window["layout"]["tile_pos_in_workspace_view"])[1] - screens[workspace["output"]][1]
            break
    if reference is None:
        raise RuntimeError("no tile sits on an active workspace")
    stride_y = 0.0
    for window in tiles:
        workspace = spaces[window["workspace_id"]]
        steps = workspace["idx"] - active[workspace["output"]]
        if steps != 0:
            top = pair(window["layout"]["tile_pos_in_workspace_view"])[1] - screens[workspace["output"]][1]
            stride_y = (top - reference) / steps
            break
    placed = {}
    for window in windows:
        workspace = spaces[window["workspace_id"]]
        origin = screens[workspace["output"]]
        (x, y), (width, height) = pair(window["layout"]["tile_pos_in_workspace_view"]), pair(window["layout"]["tile_size"])
        steps = workspace["idx"] - active[workspace["output"]]
        row = workspace["idx"] - 1
        stride = tile_height + gap
        placed[window["title"]] = Placed(window["title"], workspace["output"], row, window["is_floating"], window["workspace_id"],
                                         (x - origin[0], y - origin[1] - steps * stride_y + row * stride, width, height))
    rows = {}
    for workspace in spaces.values():
        rows[workspace["output"]] = rows.get(workspace["output"], 0) + 1
    return Layout(placed, screens, tile_height + gap, tile_height, reference, gap, rows, {name: index - 1 for name, index in active.items()})


def expect_engine_frames(checks, layout):
    real = frames()
    for title, placed in layout.windows.items():
        if placed.row != layout.active_rows[placed.output] or title == STICKY:
            continue
        origin = layout.screens[placed.output]
        left, top, width, height = placed.canvas
        mine = (left + origin[0], top + origin[1] - placed.row * layout.stride, width, height)
        if any(kit.intersection(mine, screen) for name, screen in layout.screens.items() if name != placed.output):
            continue
        checks.expect(pix.edge_gap(mine, real[title]) <= 1.5, f"the engine frame of {title} matches its real frame ({mine} against {real[title]})")


def reference_image(name="wallpaper-reference"):
    return pix.pixels(kit.snapshot(name))
