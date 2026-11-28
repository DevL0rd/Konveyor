#!/usr/bin/env python3
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks
from fakepointer import Held, move, wheel
from kwinsession import konveyor_action, managed_now, managed_titles, qdbus, reload_konveyor, run_script, wait_for

LEFT_BUTTON = 0x110
SCREENSAVER = ("org.freedesktop.ScreenSaver", "/ScreenSaver", "org.freedesktop.ScreenSaver")
TITLES = ("A", "B", "C")


def effects_call(method, name):
    return qdbus("org.kde.KWin", "/Effects", f"org.kde.kwin.Effects.{method}", name)


def desktop_count():
    return int(run_script('print("MARK|" + workspace.desktops.length);')[0])


def screens():
    return kit.outputs()


def on_some_screen(title):
    printed = run_script(f'for (const w of workspace.windowList()) {{ if (!w.deleted && w.caption == "{title}") {{ const g = w.frameGeometry; print("MARK|" + g.x + "|" + g.y + "|" + g.width + "|" + g.height); }} }}')
    if not printed:
        return False
    x, y, width, height = (float(value) for value in printed[0].split("|"))
    return any(x < sx + sw and sx < x + width and y < sy + sh and sy < y + height for sx, sy, sw, sh in screens().values())


def kde_zoom_unloaded(checks):
    effects_call("unloadEffect", "zoom")
    checks.expect(wait_for(lambda: not kit.status()["kde_zoom"], 10), "the status reports KDE Zoom missing")
    move(*kit.CENTER)
    wheel(0, -15, kit.ZOOM_MODIFIERS)
    kit.quiet()
    checks.expect(not kit.overview_open() and set(TITLES) <= managed_now(), "zooming in without KDE Zoom changes nothing and the effect stays")
    wheel(0, 15, kit.ZOOM_MODIFIERS)
    checks.expect(kit.settle_overview(True), "the overview still opens with the wheel")
    kit.reset_to_workspace()
    checks.expect(effects_call("loadEffect", "zoom") == "true" and wait_for(lambda: kit.status()["kde_zoom"], 10), "KDE Zoom loads again and the status follows")


def effect_reload_mid_overview(checks):
    kit.open_overview()
    reloaded = reload_konveyor(TITLES)
    checks.expect(reloaded, "the effect reloads while the overview is open and manages the windows again")
    checks.expect(not kit.overview_open(), "the overview is closed after the reload")
    checks.expect(all(on_some_screen(title) for title in TITLES), "every window is back on a screen")


def close_while_dragging(checks):
    konveyor_action("focus-column-first")
    kit.quiet()
    opened, trace, rects = kit.open_with_rects()
    if "A" not in rects:
        checks.expect(False, f"A, the first column, is painted in the overview ({sorted(rects)})")
        return
    source = tuple(round(value) for value in kit.center(rects["A"]))
    with Held() as pointer:
        pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(source, (source[0] + 60, source[1] + 60), steps=8)
        run_script('for (const w of workspace.windowList()) { if (!w.deleted && w.caption == "A") { w.closeWindow(); } }')
        checks.expect(wait_for(lambda: "A" not in managed_titles(), 30), "the dragged window closes")
        pointer.glide((source[0] + 60, source[1] + 60), (source[0] + 100, source[1] + 100), steps=4)
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    checks.expect(sorted(managed_titles()) == ["B", "C"], f"the other windows are still managed ({managed_titles()})")
    kit.reset_to_workspace()
    checks.expect(not kit.overview_open(), "the overview still closes")


def output_unplugged_mid_overview(checks):
    before = screens()
    left, right = sorted(before, key=lambda name: before[name][0])
    kit.open_overview()
    subprocess.run(["kscreen-doctor", f"output.{right}.disable"], capture_output=True, text=True)
    checks.expect(wait_for(lambda: len(screens()) == 1, 60), "the second output went away during the overview")
    kit.quiet()
    checks.expect(set(("B", "C")) <= managed_now(), "the windows are still managed")
    kit.reset_to_workspace()
    checks.expect(not kit.overview_open(), "the overview closes on the remaining output")
    subprocess.run(["kscreen-doctor", f"output.{right}.enable"], capture_output=True, text=True)
    checks.expect(wait_for(lambda: len(screens()) == 2, 60), "the output came back")
    kit.quiet()


def reinitialize_restores_desktops(checks):
    count = desktop_count()
    kit.open_overview()
    qdbus("org.kde.KWin", "/Compositor", "org.kde.kwin.Compositing.reinitialize")
    time.sleep(2.0)
    checks.expect(wait_for(lambda: set(("B", "C")) <= managed_now(), 60), "Konveyor is back after the compositor reinitialises")
    checks.expect(desktop_count() == count, f"the virtual desktops are restored ({count} -> {desktop_count()})")
    kit.reset_to_workspace()


def lock_mid_zoom(checks):
    move(*kit.CENTER)
    kit.start_recording()
    wheel(0, 15, kit.ZOOM_MODIFIERS, settle=False)
    service, path, interface = SCREENSAVER
    subprocess.run(["qdbus6", service, path, f"{interface}.Lock"], capture_output=True, text=True)
    active = wait_for(lambda: subprocess.run(["qdbus6", service, path, f"{interface}.GetActive"], capture_output=True, text=True).stdout.strip() == "true", 60)
    checks.expect(active, "the screen locks in the middle of the zoom")
    quiet = kit.quiet()
    trace = kit.finish_recording()
    checks.expect(quiet, "the zoom settles while locked and keeps no frames coming")
    checks.expect(set(("B", "C")) <= managed_now(), "Konveyor stays loaded")
    phase = trace[-1]["phase"] if trace else None
    checks.equal(phase, "rest", "the zoom ended at a rest")


if __name__ == "__main__":
    Checks().run(kde_zoom_unloaded, effect_reload_mid_overview, close_while_dragging, output_unplugged_mid_overview, reinitialize_restores_desktops, lock_mid_zoom)
