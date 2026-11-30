import time

import overview_kit as kit
import minimap_support as support
from checks import default_config, load_config
from fakepointer import Held, move
from kwinsession import activate, konveyor_action, wait_for

STATE = support.STATE


def shows_on_the_focused_output(checks):
    image = support.held_snapshot("focused-output")
    rect = support.minimap_rect(image)
    checks.expect(rect is not None, "the minimap shows on the focused output")
    checks.expect(support.region_changed(STATE["baseline"]) < support.SHOWN, "it is gone after the release")


def under_the_software_cursor(checks):
    rect = support.minimap_rect(support.held_snapshot("rect-for-cursor"))
    if rect is None:
        checks.expect(False, "the minimap rect was found for the cursor test")
        return
    inside = (round(rect[0] + rect[2] - 40), round(rect[1] + rect[3] / 2))
    beside = (round(rect[0] - 60), round(rect[1] + rect[3] / 2))
    with Held() as keys:
        keys.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        keys.send(f"move:{inside[0]}:{inside[1]}")
        time.sleep(0.3)
        with_cursor = support.snapshot_with_cursor("cursor-over-minimap")
        keys.send(f"move:{beside[0]}:{beside[1]}")
        time.sleep(0.3)
        without_cursor = support.snapshot_with_cursor("cursor-beside")
        keys.send((support.KEY_META, 0))
    checks.expect(kit.changed_fraction(STATE["baseline"], without_cursor, support.REGION) > support.SHOWN, "the minimap stays shown while the pointer moves over it")
    covered = support.cursor_pixels(with_cursor, without_cursor, inside)
    checks.expect(covered >= support.CURSOR_PIXELS, f"the cursor is drawn above the minimap ({covered} pixels differ under it)")
    move(*kit.CENTER)
    kit.quiet()


def shows_after_the_delay(checks):
    checks.expect(not support.hold_meta(support.DELAY / 4), "the minimap is not shown before the delay")
    time.sleep(0.5)
    launched = support.launcher_count()
    checks.expect(support.hold_meta(support.AFTER_DELAY), "holding Meta alone shows the minimap after the delay")
    time.sleep(1.0)
    checks.equal(support.launcher_count(), launched, "a long hold does not open the launcher")
    kit.quiet()
    checks.expect(support.region_changed(STATE["baseline"]) < support.SHOWN, "the minimap is gone after the release")


def tap_opens_the_launcher(checks):
    launched = support.launcher_count()
    with Held() as keys:
        keys.send((support.KEY_META, 1), (support.KEY_META, 0))
    checks.expect(wait_for(lambda: support.launcher_count() == launched + 1, 5), "a tap of Meta opens the launcher")


def chord_still_shows_it(checks):
    with Held() as keys:
        keys.send((support.KEY_META, 1), (support.KEY_SHIFT, 1), (support.KEY_S, 1), (support.KEY_S, 0), (support.KEY_SHIFT, 0))
        time.sleep(support.AFTER_DELAY)
        shown = support.region_changed(STATE["baseline"]) > support.SHOWN
        keys.send((support.KEY_META, 0))
    kit.quiet()
    checks.expect(shown, "Meta+Shift+S during the hold still shows the minimap after the delay")
    checks.expect(support.region_changed(STATE["baseline"]) < support.SHOWN, "the minimap is gone after the release")


def follows_shortcuts_during_the_hold(checks):
    activate("A")
    kit.quiet()
    start = kit.focused_title()
    seen = []
    with Held() as keys:
        keys.send((support.KEY_META, 1))
        for _ in range(2):
            keys.send((support.KEY_RIGHT, 1), (support.KEY_RIGHT, 0))
            kit.quiet()
            seen.append(kit.focused_title())
        time.sleep(support.AFTER_DELAY)
        first = kit.snapshot("hold-right-twice")
        shown = support.region_changed(STATE["baseline"]) > support.SHOWN
        keys.send((support.KEY_LEFT, 1), (support.KEY_LEFT, 0))
        kit.quiet()
        time.sleep(0.2)
        moved_back = kit.focused_title()
        second = kit.snapshot("hold-right-then-left")
        keys.send((support.KEY_META, 0))
    kit.quiet()
    checks.expect(len(set([start] + seen)) == 3, f"Meta+Right twice moved the focus twice while Meta stayed held ({start} -> {seen})")
    checks.expect(shown, "the minimap appears after the delay although Meta+Right was pressed during the hold")
    checks.expect(moved_back == seen[0], f"Meta+Left still works while the minimap is up ({moved_back})")
    checks.expect(kit.changed_fraction(first, second, support.REGION) > 0.002, "the minimap follows the new focus")
    activate("A")
    konveyor_action("focus-column-first")
    kit.quiet()
    time.sleep(0.5)
    checks.expect(kit.changed_fraction(STATE["baseline"], kit.snapshot("after-hold-shortcuts")) < 0.02, "the minimap is gone after the release and the desktop is back")


def follows_workspace_switches(checks):
    with Held() as keys:
        keys.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        before = kit.snapshot("before-switch")
        keys.send((support.KEY_PAGE_DOWN, 1), (support.KEY_PAGE_DOWN, 0))
        kit.quiet()
        time.sleep(0.4)
        after = kit.snapshot("after-switch")
        keys.send((support.KEY_META, 0))
    checks.expect(kit.changed_fraction(before, after, support.REGION) > 0.01, "Meta+PageDown updates the minimap")
    konveyor_action("focus-workspace-up")
    kit.quiet()


def hidden_over_fullscreen(checks):
    konveyor_action("fullscreen-window")
    kit.quiet()
    time.sleep(0.5)
    full = kit.snapshot("fullscreen-baseline")
    with Held() as keys:
        keys.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        during = kit.snapshot("fullscreen-held")
        keys.send((support.KEY_META, 0))
    checks.expect(kit.changed_fraction(full, during, support.REGION) < support.SHOWN, "the minimap is hidden over a fullscreen window")
    konveyor_action("fullscreen-window")
    kit.quiet()


def hint_on_and_off(checks):
    def shown_with(config):
        load_config(config)
        kit.quiet()
        move(*kit.CENTER)
        return support.held_snapshot("hint")

    with_hint = shown_with(default_config())
    rect = support.minimap_rect(with_hint)
    checks.expect(support.log_count('the minimap hint reads "Super+W  Overview"') > 0, "the hint names the Mod+W overview shortcut by its key label")
    without = shown_with(default_config().replace("shortcut-hint true", "shortcut-hint false"))
    strip = (rect[0], rect[1] - 60, rect[0] + rect[2], rect[1]) if rect else support.REGION
    checks.expect(kit.changed_fraction(with_hint, without, strip) > 0.002, "the shortcut hint is drawn only when shortcut-hint is on")
    unbound = default_config().replace('Mod+W hotkey-overlay-title="Toggle Overview" { toggle-overview; }', "")
    checks.expect(unbound != default_config(), "the default config carries the Mod+W overview bind")
    shown_with(unbound)
    checks.expect(support.log_count('the minimap hint reads "Click for overview"') > 0, "without an overview shortcut the hint reads Click for overview")
    load_config(default_config())


def peek_config(minimap=True):
    config = default_config() + "\nexperiments { peek-desktop { on; delay-ms 700; }; }\n"
    return config if minimap else config.replace("minimap {\n    on\n", "minimap {\n    off\n", 1)


def peek_image(name):
    with Held() as keys:
        keys.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY + 0.9)
        image = kit.snapshot(name)
        keys.send((support.KEY_META, 0))
    kit.quiet()
    return image


def peek_after_the_minimap(checks):
    checks.expect(load_config(peek_config(minimap=False)), "a config with only the peek loads")
    kit.quiet()
    peek_only = peek_image("peek-only")
    checks.expect(load_config(peek_config()), "a config with peek-desktop after the minimap delay loads")
    kit.quiet()
    peeks = support.log_count("konveyor: peeking at the desktop")
    overs = support.log_count("konveyor: peek over")
    baseline = STATE["baseline"]
    with Held() as keys:
        keys.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY)
        minimap = support.region_changed(baseline) > support.SHOWN
        time.sleep(0.9)
        during = kit.snapshot("peek")
        peeking = kit.changed_fraction(baseline, during) > 0.2
        keys.send((support.KEY_SHIFT, 1), (support.KEY_SHIFT, 0))
        ended = wait_for(lambda: support.log_count("konveyor: peek over") > overs, 5)
        time.sleep(0.4)
        after_key = kit.snapshot("peek-ended-by-key")
        keys.send((support.KEY_META, 0))
    checks.expect(minimap, "the minimap shows first")
    checks.expect(peeking and support.log_count("konveyor: peeking at the desktop") > peeks, "then the desktop peek starts while Meta is still held")
    checks.expect(kit.changed_fraction(peek_only, during, support.REGION) > support.SHOWN, "the minimap is still drawn during the peek")
    checks.expect(ended, "another key ends the peek")
    checks.expect(kit.changed_fraction(baseline, after_key, support.REGION) > support.SHOWN, "the minimap stays after the key ends the peek")
    kit.quiet()
    checks.expect(wait_for(lambda: kit.changed_fraction(baseline, kit.snapshot("after-peek")) < 0.02, 10), "everything returns after the release")
    load_config(default_config())
