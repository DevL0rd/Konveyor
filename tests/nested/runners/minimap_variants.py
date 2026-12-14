#!/usr/bin/env python3
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap as base
import minimap_support as support
import overview_kit as kit
import overview_pixels as pix
import overview_scene as scene
from checks import Checks, default_config, load_config
from fakepointer import Held, keys
from keycodes import KEY_CODES
from kwinsession import activate, frame, konveyor_action, run_script, wait_for
from minimap_hold import peek_config
from minimap_window_click import miniature_centre

STATE = support.STATE
RIGHT_BUTTON = 273
LEFT_BUTTON = 272
EFFECTS = (
    'backdrop { blur 0.7; desaturate 0.4; tint "#3050ff"; tint-strength 0.5; }',
    "vignette { strength 0.6; radius 0.4; }",
)


def outlines_config(workspaces="current"):
    config = default_config().replace('windows "live"', 'windows "outlines"')
    return config.replace('workspaces "current"', f'workspaces "{workspaces}"')


def close_overview(checks, message):
    keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
    checks.expect(kit.settle_overview(False), message)


def click_minimap_at(target, button=LEFT_BUTTON):
    with Held() as pointer:
        pointer.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        pointer.send(f"move:{target[0]}:{target[1]}")
        time.sleep(0.2)
        pointer.send(f"button:{button}:1", f"button:{button}:0")
        opened = kit.settle_overview(True) if button == LEFT_BUTTON else False
        still = support.region_changed(STATE["baseline"]) > support.SHOWN
        pointer.send((support.KEY_META, 0))
    kit.quiet()
    return opened, still


def drawn_area(image, rect):
    array = pix.pixels(image)
    region = pix.region_of(rect)
    return sum(pix.area(mask, region) for mask in pix.window_masks(array).values())


def outlines_replace_the_live_windows(checks):
    live = support.held_snapshot("minimap-live-windows")
    live_rect = support.minimap_rect(live)
    if not checks.expect(live_rect is not None, "the live minimap is found"):
        return
    live_area = drawn_area(live, live_rect)
    checks.expect(load_config(outlines_config()), "a config with outline windows loads")
    kit.quiet()
    flat = support.held_snapshot("minimap-outline-windows")
    flat_rect = support.minimap_rect(flat)
    if not checks.expect(flat_rect is not None, "the outline minimap is found"):
        return
    flat_area = drawn_area(flat, flat_rect)
    checks.expect(
        live_area > 0 and flat_area < live_area / 4,
        f"outlines draw flat rectangles where live windows were drawn ({flat_area} window pixels against {live_area})",
    )
    checks.expect(
        kit.changed_fraction(live, flat, pix.region_of(flat_rect)) > 0.01,
        "the outline minimap differs from the live one",
    )


def outline_click_opens_the_overview(checks):
    checks.expect(load_config(default_config()), "the default config loads")
    kit.quiet()
    target = miniature_centre(checks, "A")
    if target is None:
        return
    checks.expect(load_config(outlines_config()), "the outline config loads again")
    kit.quiet()
    opened, _ = click_minimap_at(target)
    checks.expect(opened, "clicking an outline expands the minimap into the overview")
    close_overview(checks, "Escape closes the overview opened from an outline")
    kit.reset_to_workspace()


def expansion_cancelled_midway(checks):
    placed = frame("A")
    rect = support.minimap_rect(support.held_snapshot("minimap-for-cancel"))
    if not checks.expect(
        rect is not None, "the minimap is found before the expansion is cancelled"
    ):
        return
    target = (round(rect[0] + rect[2] * 0.9), round(rect[1] + rect[3] * 0.8))
    with Held() as pointer:
        pointer.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        pointer.send(f"move:{target[0]}:{target[1]}")
        time.sleep(0.2)
        pointer.send(f"button:{LEFT_BUTTON}:1", f"button:{LEFT_BUTTON}:0")
        konveyor_action("close-overview")
        pointer.send((support.KEY_META, 0))
    checks.expect(
        wait_for(lambda: not kit.overview_open(), 30),
        "the overview is closed after the expansion was cancelled",
    )
    kit.quiet()
    checks.equal(frame("A"), placed, "cancelling the expansion did not move a window")
    checks.expect(
        support.hold_meta(support.AFTER_DELAY),
        "the minimap shows again after the cancelled expansion",
    )


def other_buttons_do_not_expand(checks):
    rect = support.minimap_rect(support.held_snapshot("minimap-for-buttons"))
    if not checks.expect(
        rect is not None, "the minimap is found before the button checks"
    ):
        return
    inside = (round(rect[0] + rect[2] * 0.6), round(rect[1] + rect[3] * 0.5))
    opened, still = click_minimap_at(inside, RIGHT_BUTTON)
    checks.expect(
        not opened and not kit.overview_open(),
        "a right click on the minimap does not open the overview",
    )
    checks.expect(still, "the minimap stays shown after a right click")
    with Held() as pointer:
        pointer.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        pointer.send(f"move:{inside[0]}:{inside[1]}", f"button:{RIGHT_BUTTON}:1")
        pointer.glide(inside, (inside[0] - 20, inside[1] - 10), steps=4)
        pointer.send(f"button:{RIGHT_BUTTON}:0")
        checks.expect(
            support.region_changed(STATE["baseline"]) > support.SHOWN,
            "the minimap follows a right-button drag across it",
        )
        pointer.send((support.KEY_META, 0))
    kit.quiet()
    checks.expect(
        not kit.overview_open(),
        "dragging across the minimap with the right button does not open the overview",
    )


def outlines_follow_every_workspace(checks):
    checks.expect(
        load_config(outlines_config("all")),
        "a config with outlines on every workspace loads",
    )
    kit.quiet()
    image = support.held_snapshot("minimap-outlines-all")
    rect = support.minimap_rect(image)
    checks.expect(rect is not None, "the outline minimap with every workspace is found")
    checks.expect(load_config(default_config()), "the default config loads")
    kit.quiet()


def backdrop_card_during_expansion(checks):
    kit.set_effects("default", *EFFECTS)
    kit.quiet()
    before = support.log_count("could not draw its overview backdrop")
    rect = support.minimap_rect(support.held_snapshot("minimap-for-card"))
    target = (
        (round(rect[0] + rect[2] * 0.9), round(rect[1] + rect[3] * 0.8))
        if rect
        else (1800, 1000)
    )
    opened, _ = click_minimap_at(target)
    checks.expect(
        opened, "the minimap expands into the overview with backdrop effects on"
    )
    checks.equal(
        support.log_count("could not draw its overview backdrop"),
        before,
        "the expanding minimap draws its backdrop card",
    )
    close_overview(checks, "Escape closes the overview opened with backdrop effects")
    kit.reset_to_workspace()
    kit.set_effects("none")
    kit.quiet()


def output_removed_while_shown(checks):
    screens = kit.outputs()
    home = min(screens, key=lambda name: screens[name][0])
    with Held() as pointer:
        pointer.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        checks.expect(
            support.region_changed(STATE["baseline"]) > support.SHOWN,
            "the minimap is shown on the output about to go away",
        )
        subprocess.run(
            ["kscreen-doctor", f"output.{home}.disable"], capture_output=True, text=True
        )
        checks.expect(
            wait_for(lambda: len(kit.outputs()) == 1, 60),
            "the output with the minimap went away",
        )
        time.sleep(0.5)
        pointer.send((support.KEY_META, 0))
    kit.quiet()
    subprocess.run(
        ["kscreen-doctor", f"output.{home}.enable"], capture_output=True, text=True
    )
    checks.expect(wait_for(lambda: len(kit.outputs()) == 2, 60), "the output came back")
    kit.quiet()


def shown_with(checks, config, name, message):
    checks.expect(load_config(config), f"a config for the {name} loads")
    kit.quiet()
    checks.expect(
        support.minimap_rect(support.held_snapshot(f"minimap-{name}")) is not None,
        message,
    )
    checks.expect(load_config(default_config()), "the default config loads")
    kit.quiet()


def outlines_with_other_border_colors(checks):
    plain = outlines_config()
    inactive = 'inactive-color "#505050"'
    checks.expect(
        inactive in plain, "the default config gives the border an inactive color"
    )
    shown_with(
        checks,
        plain.replace(
            inactive, 'inactive-gradient from="#202020" to="#ffffff" angle=90'
        ),
        "gradient-outlines",
        "outlines with a gradient border are drawn",
    )
    shown_with(
        checks,
        plain.replace(inactive, ""),
        "unset-outlines",
        "outlines without an inactive border color are drawn",
    )


def rows_without_workspace_shortcuts(checks):
    config = default_config().replace('workspaces "current"', 'workspaces "all"')
    bare = re.sub(
        r"^[^\n]*\{\s*focus-workspace [^}]*\}[^\n]*\n", "", config, flags=re.M
    )
    checks.expect(bare != config, "the default config binds focus-workspace to numbers")
    shown_with(
        checks,
        bare,
        "bare-rows",
        "the minimap with every workspace and no workspace shortcuts is drawn",
    )


def held_without_a_minimap(checks):
    checks.expect(
        load_config(peek_config(minimap=False)), "a config with the minimap off loads"
    )
    kit.quiet()
    checks.expect(
        not support.hold_meta(support.AFTER_DELAY),
        "holding Meta shows no minimap while it is off",
    )
    checks.expect(load_config(default_config()), "the default config loads")
    kit.quiet()
    checks.expect(kit.open_overview(), "the overview opens")
    with Held() as keys_held:
        keys_held.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        keys_held.send((support.KEY_META, 0))
    kit.reset_to_workspace()
    checks.expect(
        not kit.overview_open(), "the overview closes after a Meta hold inside it"
    )


def hidden_over_a_kwin_fullscreen_window(checks):
    set_fullscreen = 'for (const w of workspace.windowList()) {{ if (!w.deleted && w.caption == "A") {{ w.fullScreen = {state}; }} }}'
    activate("A")
    run_script(set_fullscreen.format(state="true"))
    checks.expect(
        wait_for(
            lambda: (
                run_script(
                    'for (const w of workspace.windowList()) { if (w.caption == "A") { print("MARK|" + w.fullScreen); } }'
                )
                == ["true"]
            ),
            30,
        ),
        "A is a KWin fullscreen window",
    )
    kit.quiet()
    full = kit.snapshot("kwin-fullscreen")
    with Held() as keys_held:
        keys_held.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        during = kit.snapshot("kwin-fullscreen-held")
        keys_held.send((support.KEY_META, 0))
    checks.expect(
        kit.changed_fraction(full, during, support.REGION) < support.SHOWN,
        "the minimap is hidden over a KWin fullscreen window",
    )
    run_script(set_fullscreen.format(state="false"))
    kit.quiet()
    checks.expect(
        support.hold_meta(support.AFTER_DELAY),
        "the minimap shows again once the window leaves fullscreen",
    )
    with Held() as keys_held:
        keys_held.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        checks.expect(
            support.region_changed(STATE["baseline"]) > support.SHOWN,
            "the minimap is shown before the window goes fullscreen",
        )
        run_script(set_fullscreen.format(state="true"))
        checks.expect(
            wait_for(
                lambda: (
                    kit.changed_fraction(
                        full, kit.snapshot("kwin-fullscreen-mid-hold"), support.REGION
                    )
                    < support.SHOWN
                ),
                10,
            ),
            "the shown minimap hides when the window under it goes fullscreen",
        )
        keys_held.send((support.KEY_META, 0))
    run_script(set_fullscreen.format(state="false"))
    kit.quiet()


def wallpaper_missing(checks):
    process = STATE["processes"][0]
    process.terminate()
    process.wait(timeout=30)
    home = min(kit.outputs(), key=lambda name: kit.outputs()[name][0])
    checks.expect(
        wait_for(lambda: home not in scene.desktop_outputs(), 60),
        f"the wallpaper of {home} is gone",
    )
    kit.quiet()
    checks.expect(
        support.hold_meta(support.AFTER_DELAY),
        "the minimap still shows over an output without a wallpaper",
    )
    checks.expect(
        support.log_count("the minimap finds no desktop window on") > 0,
        "the missing wallpaper is reported once",
    )


def teardown(checks):
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(
        base.setup,
        outlines_replace_the_live_windows,
        outline_click_opens_the_overview,
        expansion_cancelled_midway,
        other_buttons_do_not_expand,
        outlines_follow_every_workspace,
        backdrop_card_during_expansion,
        outlines_with_other_border_colors,
        rows_without_workspace_shortcuts,
        held_without_a_minimap,
        hidden_over_a_kwin_fullscreen_window,
        wallpaper_missing,
        output_removed_while_shown,
        teardown,
    )
