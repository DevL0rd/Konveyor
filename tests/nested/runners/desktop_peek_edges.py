#!/usr/bin/env python3
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from checks import Checks
from desktop_peek import HOLD, SETTLE, SUPER, log_count, peek_count, setup
from fakepointer import Held, move
from kwinsession import CLIENTS, activate, for_window, konveyor_action, run_script, wait_for

RIGHT_SUPER = 126


def hold_meta(checks, context, key=SUPER):
    peeks, over = peek_count(), log_count("konveyor: peek over")
    with Held() as held:
        held.send((key, 1))
        checks.expect(wait_for(lambda: peek_count() == peeks + 1, 3), f"holding Meta starts a peek {context}")
        time.sleep(SETTLE)
        held.send((key, 0))
    checks.expect(wait_for(lambda: log_count("konveyor: peek over") == over + 1, 5), f"releasing Meta ends the peek {context}")
    time.sleep(SETTLE)


def set_minimized(title, value):
    run_script(for_window(title, f"w.minimized = {value};"))


def panels_and_minimized_windows_stay_out_of_the_peek(checks):
    panel = subprocess.Popen(["qml6", str(CLIENTS / "top-panel.qml")], stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    try:
        checks.expect(wait_for(lambda: run_script('print("MARK|" + workspace.windowList().some(w => w.dock));')[0] == "true", 30), "the panel is open")
        set_minimized("C", "true")
        checks.expect(activate("B"), "B is focused")
        hold_meta(checks, "with a panel and a minimized window")
        set_minimized("C", "false")
    finally:
        panel.terminate()
        panel.wait(timeout=10)


def a_peek_without_a_focused_window_still_comes_back(checks):
    for title in ("A", "B", "C"):
        set_minimized(title, "true")
    time.sleep(SETTLE)
    hold_meta(checks, "with every window minimized")
    for title in ("A", "B", "C"):
        set_minimized(title, "false")
    checks.expect(activate("B"), "B is focused again")


def a_peek_on_another_output_leaves_the_focused_window_alone(checks):
    move(2880, 540)
    time.sleep(HOLD)
    hold_meta(checks, "on the second output")
    move(960, 540)


def the_right_meta_key_peeks_too(checks):
    checks.expect(activate("B"), "B is focused")
    hold_meta(checks, "with the right Meta key", RIGHT_SUPER)


def an_open_overview_blocks_the_peek(checks):
    checks.equal(konveyor_action("toggle-overview"), "", "the overview opens")
    time.sleep(SETTLE)
    peeks = peek_count()
    with Held() as held:
        held.send((SUPER, 1))
        time.sleep(HOLD + SETTLE)
        held.send((SUPER, 0))
    checks.equal(peek_count(), peeks, "holding Meta over the overview does not peek")
    checks.equal(konveyor_action("toggle-overview"), "", "the overview closes")
    time.sleep(SETTLE)


if __name__ == "__main__":
    Checks().run(
        setup,
        panels_and_minimized_windows_stay_out_of_the_peek,
        a_peek_without_a_focused_window_still_comes_back,
        a_peek_on_another_output_leaves_the_focused_window_alone,
        the_right_meta_key_peeks_too,
        an_open_overview_blocks_the_peek,
    )
