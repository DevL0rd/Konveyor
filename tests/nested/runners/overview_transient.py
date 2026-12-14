#!/usr/bin/env python3
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks
from fakepointer import move
from kwinsession import CLIENTS, kwin_titles, managed_titles, wait_for

HOST = "W-Main"
TRANSIENTS = ("W-Transient", "W-Modal")
UNTITLED = 2


def all_open():
    titles = kwin_titles()
    return all(title in titles for title in TRANSIENTS) and titles.count("") >= UNTITLED


def launch_host():
    log = open(os.environ["KONVEYOR_KWIN_LOG"], "a")
    return subprocess.Popen(["qml6", str(CLIENTS / "types-client.qml")], stdout=log, stderr=subprocess.STDOUT)


def overview_with_transient_windows(checks):
    move(*kit.CENTER)
    host = launch_host()
    try:
        checks.expect(wait_for(lambda: HOST in managed_titles(), 60), "the host window is managed")
        checks.expect(wait_for(lambda: all_open(), 30), f"its transient windows open ({kwin_titles()})")
        time.sleep(0.5)
        before = kit.snapshot("transients-before")
        checks.expect(kit.open_overview(), "the overview opens with transient windows on the host")
        during = kit.snapshot("transients-overview")
        checks.expect(kit.changed_fraction(before, during) > 0.1, "the overview is drawn over the host and its transient windows")
        checks.expect(all_open(), "the transient windows stay open in the overview")
        kit.reset_to_workspace()
        checks.expect(not kit.overview_open(), "the overview closes with the transient windows still open")
        checks.expect(all_open(), "the transient windows survive the overview")
    finally:
        host.terminate()
        host.wait(10)
        wait_for(lambda: HOST not in kwin_titles(), 30)
        kit.quiet()


if __name__ == "__main__":
    Checks().run(overview_with_transient_windows)
