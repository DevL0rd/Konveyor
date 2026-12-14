#!/usr/bin/env python3
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap_support as support
import overview_kit as kit
from checks import Checks, default_config, load_config
from fakepointer import move
from kwinsession import (
    CLIENTS,
    kwin_titles,
    managed_titles,
    open_client,
    run_script,
    wait_for,
)

HOST = "W-Main"
TRANSIENTS = ("W-Transient", "W-Modal")
UNTITLED = 2
BIND = 'Mod+W hotkey-overlay-title="Toggle Overview" { toggle-overview; }'


def centers():
    printed = run_script(
        "for (const w of workspace.windowList()) { if (!w.deleted) { const g = w.frameGeometry; "
        'print("MARK|" + w.caption + "|" + (g.x + g.width / 2) + "|" + (g.y + g.height / 2)); } }'
    )
    result = []
    for line in printed:
        title, x, y = line.split("|")
        result.append((title, (round(float(x)), round(float(y)))))
    return result


def hover_each(checks, titles, what):
    points = [(title, point) for title, point in centers() if title in titles]
    checks.expect(len(points) == len(titles), f"every {what} has a frame ({points})")
    for title, point in points:
        move(*point)
        time.sleep(0.3)
        checks.expect(
            kit.overview_open(),
            f"the overview stays open with the pointer over {what} {title!r}",
        )
    move(*kit.CENTER)


def hint_names_the_open_overview_bind(checks):
    config = default_config().replace(
        BIND, BIND.replace("toggle-overview", "open-overview")
    )
    if not checks.expect(
        config != default_config(), "the default config carries the Mod+W overview bind"
    ):
        return
    checks.expect(load_config(config), "a config binding Mod+W to open-overview loads")
    kit.quiet()
    support.held_snapshot("open-overview-hint")
    checks.expect(
        support.log_count('the minimap hint reads "Super+W  Overview"') > 0,
        "the minimap hint names an open-overview bind by its key",
    )
    load_config(default_config())
    kit.quiet()


def pointer_over_unmanaged_and_transient_windows(checks):
    move(*kit.CENTER)
    open_client("S", client="solid-client.qml", managed=False)
    log = open(os.environ["KONVEYOR_KWIN_LOG"], "a")
    host = subprocess.Popen(
        ["qml6", str(CLIENTS / "types-client.qml")],
        stdout=log,
        stderr=subprocess.STDOUT,
    )
    try:
        checks.expect(
            wait_for(lambda: HOST in managed_titles(), 60), "the host window is managed"
        )
        checks.expect(
            wait_for(
                lambda: (
                    all(title in kwin_titles() for title in TRANSIENTS)
                    and kwin_titles().count("") >= UNTITLED
                ),
                30,
            ),
            "its transient windows open",
        )
        checks.expect(kit.open_overview(), "the overview opens")
        hover_each(checks, ("S",), "unmanaged window")
        hover_each(checks, TRANSIENTS + ("",) * UNTITLED, "transient window")
        kit.reset_to_workspace()
        checks.expect(not kit.overview_open(), "the overview closes")
    finally:
        host.terminate()
        host.wait(10)
        run_script(
            'for (const w of workspace.windowList()) { if (!w.deleted && w.caption == "S") { w.closeWindow(); } }'
        )
        wait_for(lambda: HOST not in kwin_titles() and "S" not in kwin_titles(), 30)
        kit.quiet()


if __name__ == "__main__":
    Checks().run(
        hint_names_the_open_overview_bind, pointer_over_unmanaged_and_transient_windows
    )
