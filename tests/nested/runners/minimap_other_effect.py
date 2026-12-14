#!/usr/bin/env python3
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap as base
import minimap_support as support
import overview_kit as kit
from checks import Checks
from fakepointer import Held
from kwinsession import qdbus, run_script, wait_for

STATE = support.STATE


def hidden_while_another_effect_is_fullscreen(checks):
    handles = run_script(
        'for (const w of workspace.windowList()) { if (!w.deleted && w.normalWindow) { print("MARK|" + w.internalId); } }'
    )
    if not checks.expect(handles, "a window has a handle for the Window View effect"):
        return
    qdbus(
        "org.kde.KWin",
        "/org/kde/KWin/Effect/WindowView1",
        "org.kde.KWin.Effect.WindowView1.activate",
        handles[0],
    )
    checks.expect(
        wait_for(lambda: "windowview" in kit.kde_effects(), 10),
        f"Window View is active ({kit.kde_effects()})",
    )
    time.sleep(1.0)
    kit.quiet()
    shown = kit.snapshot("windowview-open")
    with Held() as keys:
        keys.send((support.KEY_META, 1))
        time.sleep(support.AFTER_DELAY + 0.3)
        held = kit.snapshot("windowview-held")
        keys.send((support.KEY_META, 0))
    checks.expect(
        kit.changed_fraction(shown, held, support.REGION) < support.SHOWN,
        "the minimap stays hidden while another fullscreen effect is active",
    )
    kit.key_tap("Escape")
    checks.expect(
        wait_for(lambda: "windowview" not in kit.kde_effects(), 10),
        "Window View closes",
    )
    kit.quiet()
    checks.expect(
        support.hold_meta(support.AFTER_DELAY),
        "the minimap shows again once the other effect is gone",
    )


def teardown(checks):
    base.scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(base.setup, hidden_while_another_effect_is_fullscreen, teardown)
