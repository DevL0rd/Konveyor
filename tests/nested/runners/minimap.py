#!/usr/bin/env python3
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import dbus
import overview_kit as kit
from PIL import Image
from screenshot import RAW_MODES
from checks import Checks, default_config, load_config
from fakepointer import Held, move
from kwinsession import activate, frame, konveyor_action, marked_lines, qdbus, wait_for

KEY_META = kit.SUPER
KEY_SHIFT = 42
KEY_S = 31
KEY_PAGE_DOWN = 109
SCREEN = (1920, 1080)
REGION = (SCREEN[0] - 440, SCREEN[1] - 280, SCREEN[0], SCREEN[1])
OUTPUT_REGIONS = {}
CURSOR_BOX = (12, 18)
CURSOR_PIXELS = 15
SHOWN = 0.08
DELAY = 0.2
AFTER_DELAY = DELAY + 0.35
LAUNCHER = """registerShortcut("KonveyorMinimapLauncher", "Minimap test launcher", "Meta", function () { print("MINIMAPLAUNCHER|fired"); });"""


def launcher_count():
    return len(marked_lines("MINIMAPLAUNCHER|"))


def register_launcher(checks):
    script = kit.ROOT / "minimap-launcher.js"
    script.write_text(LAUNCHER)
    script_id = qdbus("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting.loadScript", str(script), "minimap-launcher")
    qdbus("org.kde.KWin", f"/Scripting/Script{script_id}", "org.kde.kwin.Script.run")
    time.sleep(1.0)
    before = launcher_count()
    with Held() as keys:
        keys.send((KEY_META, 1), (KEY_META, 0))
    checks.expect(wait_for(lambda: launcher_count() == before + 1, 5), "a Meta tap fires the modifier-only test shortcut")


def snapshot_with_cursor(name):
    bus = dbus.SessionBus()
    iface = dbus.Interface(bus.get_object("org.kde.KWin.ScreenShot2", "/org/kde/KWin/ScreenShot2"), "org.kde.KWin.ScreenShot2")
    read_fd, write_fd = os.pipe()
    results = iface.CaptureWorkspace(dbus.Dictionary({"native-resolution": True, "include-cursor": True}, signature="sv"), dbus.types.UnixFd(write_fd))
    os.close(write_fd)
    with os.fdopen(read_fd, "rb") as pipe:
        data = pipe.read()
    width, height, stride = int(results["width"]), int(results["height"]), int(results["stride"])
    rows = b"".join(data[y * stride : y * stride + width * 4] for y in range(height))
    image = Image.frombytes("RGBA", (width, height), rows, "raw", RAW_MODES[int(results["format"])])
    image.save(kit.ROOT / f"{name}.png")
    return image


def cursor_pixels(with_cursor, without_cursor, at):
    differing = 0
    for y in range(at[1], at[1] + CURSOR_BOX[1]):
        for x in range(at[0], at[0] + CURSOR_BOX[0]):
            first, second = with_cursor.getpixel((x, y))[:3], without_cursor.getpixel((x, y))[:3]
            differing += max(abs(a - b) for a, b in zip(first, second)) > 48
    return differing


def region_changed(baseline):
    return kit.changed_fraction(baseline, kit.snapshot("minimap"), REGION)


def hold_meta(seconds):
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(seconds)
        shown = region_changed(BASELINE[0]) > SHOWN
        keys.send((KEY_META, 0))
    return shown


BASELINE = [None]


def log_count(text):
    with open(os.environ["KONVEYOR_KWIN_LOG"], errors="replace") as log:
        return sum(1 for line in log if text in line)


def minimap_region(geometry):
    x, y, width, height = geometry
    return (x + width - 440, y + height - 280, x + width, y + height)


def setup(checks):
    screens = kit.outputs()
    checks.equal(len(screens), 2, f"two outputs are present ({screens})")
    first = min(screens.values())
    checks.equal(first, (0.0, 0.0, float(SCREEN[0]), float(SCREEN[1])), "the first output sits at the origin")
    OUTPUT_REGIONS.update({name: minimap_region(geometry) for name, geometry in screens.items()})
    activate("C")
    konveyor_action("move-column-to-monitor-right")
    checks.expect(wait_for(lambda: frame("C")[0] >= SCREEN[0]), "C moved to the second output, so both outputs have a window")
    activate("A")
    move(*kit.CENTER)
    register_launcher(checks)
    kit.quiet()
    BASELINE[0] = kit.snapshot("baseline")
    checks.expect(kit.status()["enabled"], "the overview is on")


def shows_on_every_output(checks):
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY)
        held = kit.snapshot("every-output")
        keys.send((KEY_META, 0))
    for name, region in OUTPUT_REGIONS.items():
        checks.expect(kit.changed_fraction(BASELINE[0], held, region) > SHOWN, f"the minimap shows on {name}")
    kit.quiet()


def under_the_software_cursor(checks):
    inside = (REGION[2] - 120, REGION[1] + 100)
    beside = (REGION[2] - 50, REGION[3] - 40)
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY)
        keys.send(f"move:{inside[0]}:{inside[1]}")
        time.sleep(0.3)
        with_cursor = snapshot_with_cursor("cursor-over-minimap")
        keys.send(f"move:{beside[0]}:{beside[1]}")
        time.sleep(0.3)
        without_cursor = snapshot_with_cursor("cursor-beside")
        keys.send((KEY_META, 0))
    checks.expect(kit.changed_fraction(BASELINE[0], without_cursor, REGION) > SHOWN, "the minimap stays shown while the pointer moves over it")
    covered = cursor_pixels(with_cursor, without_cursor, inside)
    checks.expect(covered >= CURSOR_PIXELS, f"the cursor is drawn above the minimap ({covered} pixels differ under it)")
    move(*kit.CENTER)
    kit.quiet()


def shows_after_the_delay(checks):
    checks.expect(not hold_meta(DELAY / 4), "the minimap is not shown before the delay")
    time.sleep(0.5)
    launched = launcher_count()
    checks.expect(hold_meta(AFTER_DELAY), "holding Meta alone shows the minimap after the delay")
    time.sleep(1.0)
    checks.equal(launcher_count(), launched, "a long hold does not open the launcher")
    kit.quiet()
    checks.expect(region_changed(BASELINE[0]) < SHOWN, "the minimap is gone after the release")


def tap_opens_the_launcher(checks):
    launched = launcher_count()
    with Held() as keys:
        keys.send((KEY_META, 1), (KEY_META, 0))
    checks.expect(wait_for(lambda: launcher_count() == launched + 1, 5), "a tap of Meta opens the launcher")


def chord_never_shows_it(checks):
    with Held() as keys:
        keys.send((KEY_META, 1), (KEY_SHIFT, 1), (KEY_S, 1), (KEY_S, 0), (KEY_SHIFT, 0))
        time.sleep(AFTER_DELAY)
        shown = region_changed(BASELINE[0]) > SHOWN
        keys.send((KEY_META, 0))
    checks.expect(not shown, "Meta+Shift+S never shows the minimap")


def follows_workspace_switches(checks):
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY)
        before = kit.snapshot("before-switch")
        keys.send((KEY_PAGE_DOWN, 1), (KEY_PAGE_DOWN, 0))
        kit.quiet()
        time.sleep(0.4)
        after = kit.snapshot("after-switch")
        keys.send((KEY_META, 0))
    checks.expect(kit.changed_fraction(before, after, REGION) > 0.01, "Meta+PageDown updates the minimap")
    konveyor_action("focus-workspace-up")
    kit.quiet()


def hidden_over_fullscreen(checks):
    konveyor_action("fullscreen-window")
    kit.quiet()
    time.sleep(0.5)
    full = kit.snapshot("fullscreen-baseline")
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY)
        during = kit.snapshot("fullscreen-held")
        keys.send((KEY_META, 0))
    checks.expect(kit.changed_fraction(full, during, REGION) < SHOWN, "the minimap is hidden over a fullscreen window")
    konveyor_action("fullscreen-window")
    kit.quiet()


def click_expands_without_moving_a_window(checks):
    placed = frame("A")
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY)
        target = (REGION[2] - 80, REGION[1] + 175)
        keys.send(f"move:{target[0]}:{target[1]}")
        time.sleep(0.2)
        checks.expect(region_changed(BASELINE[0]) > SHOWN, "the minimap stays shown under the pointer")
        keys.send("button:272:1", "button:272:0")
        checks.expect(kit.settle_overview(True), "clicking the minimap expands it into the overview")
        keys.send((KEY_META, 0))
    after_click = kit.snapshot("expanded")
    kit.reset_to_workspace()
    konveyor_action("open-overview")
    kit.settle_overview(True)
    move(*kit.CENTER)
    time.sleep(0.3)
    after_shortcut = kit.snapshot("shortcut")
    checks.expect(kit.changed_fraction(after_click, after_shortcut) < 0.05, "the overview after a minimap click matches the one after the shortcut")
    kit.reset_to_workspace()
    checks.equal(frame("A"), placed, "the click did not move a window")


def hint_on_and_off(checks):
    with_hint = [None]

    def shown_with(config):
        load_config(config)
        kit.quiet()
        move(*kit.CENTER)
        with Held() as keys:
            keys.send((KEY_META, 1))
            time.sleep(AFTER_DELAY)
            image = kit.snapshot("hint")
            keys.send((KEY_META, 0))
        return image

    with_hint[0] = shown_with(default_config())
    checks.expect(log_count('the minimap hint reads "Super+W  Overview"') > 0, "the hint names the Mod+W overview shortcut by its key label")
    without = shown_with(default_config().replace("shortcut-hint true", "shortcut-hint false"))
    strip = (REGION[0], REGION[1] - 60, REGION[2], REGION[3])
    checks.expect(kit.changed_fraction(with_hint[0], without, strip) > 0.002, "the shortcut hint is drawn only when shortcut-hint is on")
    unbound = default_config().replace('Mod+W hotkey-overlay-title="Toggle Overview" { toggle-overview; }', "")
    checks.expect(unbound != default_config(), "the default config carries the Mod+W overview bind")
    shown_with(unbound)
    checks.expect(log_count('the minimap hint reads "Click for overview"') > 0, "without an overview shortcut the hint reads Click for overview")
    load_config(default_config())


def peek_config(minimap=True):
    config = default_config() + "\nexperiments { peek-desktop { on; delay-ms 700; }; }\n"
    return config if minimap else config.replace("minimap {\n    on\n", "minimap {\n    off\n", 1)


def peek_image(name):
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY + 0.9)
        image = kit.snapshot(name)
        keys.send((KEY_META, 0))
    kit.quiet()
    return image


def peek_after_the_minimap(checks):
    checks.expect(load_config(peek_config(minimap=False)), "a config with only the peek loads")
    kit.quiet()
    peek_only = peek_image("peek-only")
    checks.expect(load_config(peek_config()), "a config with peek-desktop after the minimap delay loads")
    kit.quiet()
    peeks = log_count("konveyor: peeking at the desktop")
    overs = log_count("konveyor: peek over")
    with Held() as keys:
        keys.send((KEY_META, 1))
        time.sleep(AFTER_DELAY)
        minimap = region_changed(BASELINE[0]) > SHOWN
        time.sleep(0.9)
        during = kit.snapshot("peek")
        peeking = kit.changed_fraction(BASELINE[0], during) > 0.2
        keys.send((KEY_SHIFT, 1), (KEY_SHIFT, 0))
        ended = wait_for(lambda: log_count("konveyor: peek over") > overs, 5)
        time.sleep(0.4)
        after_key = kit.snapshot("peek-ended-by-key")
        keys.send((KEY_META, 0))
    checks.expect(minimap, "the minimap shows first")
    checks.expect(peeking and log_count("konveyor: peeking at the desktop") > peeks, "then the desktop peek starts while Meta is still held")
    checks.expect(kit.changed_fraction(peek_only, during, REGION) > SHOWN, "the minimap is still drawn during the peek")
    checks.expect(ended, "another key ends the peek")
    checks.expect(kit.changed_fraction(BASELINE[0], after_key, REGION) > SHOWN, "the minimap stays after the key ends the peek")
    kit.quiet()
    checks.expect(wait_for(lambda: kit.changed_fraction(BASELINE[0], kit.snapshot("after-peek")) < 0.02, 10), "everything returns after the release")
    load_config(default_config())


if __name__ == "__main__":
    Checks().run(
        setup,
        shows_after_the_delay,
        shows_on_every_output,
        under_the_software_cursor,
        tap_opens_the_launcher,
        chord_never_shows_it,
        follows_workspace_switches,
        hidden_over_fullscreen,
        click_expands_without_moving_a_window,
        hint_on_and_off,
        peek_after_the_minimap,
    )
