#!/usr/bin/env python3
import json
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from checks import Checks
from kwinsession import activate, active_title, konveyor, konveyor_action, konveyor_windows, managed_now, open_client, qdbus, wait_for

SAVE_DELAY = 3
SAVED = Path(os.environ["XDG_STATE_HOME"]) / "konveyor" / "saved-layout.json"
EXPECTED = Path(os.environ["KONVEYOR_TEST_ROOT"]) / "expected-layout.json"


def layout():
    workspaces = {workspace["id"]: workspace for workspace in json.loads(konveyor("Workspaces"))}
    return {window["title"]: [workspaces[window["workspace_id"]]["idx"], window["is_floating"], window["layout"]["pos_in_scrolling_layout"],
                              round(window["layout"]["tile_size"][0])] for window in konveyor_windows()}


def saved_titles():
    if not SAVED.exists():
        return []
    return sorted(window["title"] for window in json.loads(SAVED.read_text())["windows"])


def arrange(checks):
    for title in "ABCDEF":
        open_client(title)
    steps = [("C", "move-column-left"), ("C", "move-column-left"), ("A", "set-column-width", "30%"), ("F", "toggle-window-floating"),
             ("D", "move-window-to-workspace", "2"), ("E", "move-window-to-workspace", "2"), ("E", "consume-or-expel-window-left"),
             ("B", "focus-workspace", "1"), ("B", None)]
    for title, *action in steps:
        activate(title)
        if action[0]:
            checks.equal(konveyor_action(*action), "", f"{' '.join(action)} on {title}")
    checks.expect(wait_for(lambda: layout()["D"][0] == 2 and layout()["E"][2] == [1, 2] and layout()["F"][1]),
                  f"the windows are arranged ({layout()})")
    EXPECTED.write_text(json.dumps(layout()))


def layout_is_saved(checks):
    checks.expect(wait_for(lambda: saved_titles() == list("ABCDEF"), 15), f"the layout is saved with every window ({saved_titles()})")


def saved_workspace(title):
    return next(window["workspace"] for window in json.loads(SAVED.read_text())["windows"] if window["title"] == title)


def a_cancelled_logout_resumes_saving_with_the_next_window(checks):
    qdbus("org.kde.KWin", "/Session", "org.kde.KWin.Session.setState", "1")
    qdbus("org.kde.KWin", "/Session", "org.kde.KWin.Session.setState", "0")
    activate("C")
    checks.equal(konveyor_action("move-window-to-workspace", "2"), "", "C moves to the second workspace after the logout began")
    time.sleep(SAVE_DELAY + 2)
    checks.equal(saved_workspace("C"), 1, "the saved layout is left alone while the session may be ending")
    checks.equal(konveyor_action("move-window-to-workspace", "1"), "", "C moves back")
    checks.equal(konveyor_action("move-column-to-first"), "", "C is the first column again")
    extra = open_client("G")
    checks.expect(wait_for(lambda: "G" in saved_titles(), 15), f"a window opening shows the session goes on, and saving resumes ({saved_titles()})")
    extra.terminate()
    checks.expect(wait_for(lambda: saved_titles() == list("ABCDEF"), 15), f"the layout is saved without the closed window ({saved_titles()})")
    activate("B")
    EXPECTED.write_text(json.dumps(layout()))


def logging_out_keeps_the_saved_layout(checks):
    qdbus("org.kde.KWin", "/Session", "org.kde.KWin.Session.setState", "1")
    qdbus("org.kde.KWin", "/Session", "org.kde.KWin.Session.setState", "2")
    checks.equal(qdbus("org.kde.KWin", "/Session", "org.kde.KWin.Session.closeWaylandWindows"), "true", "KWin closes every window for the logout")
    checks.expect(wait_for(lambda: not managed_now()), f"no window is left ({managed_now()})")
    time.sleep(SAVE_DELAY + 2)
    checks.equal(saved_titles(), list("ABCDEF"), "the saved layout still has every window after they closed")


def windows_return(checks):
    expected = json.loads(EXPECTED.read_text())
    for title in "EBFDAC":
        open_client(title)
    checks.expect(wait_for(lambda: layout() == expected, 15), f"every window is back where it was ({expected} -> {layout()})")
    checks.expect(wait_for(lambda: active_title() == "B", 5), f"the window that had focus at logout has it again ({active_title()})")
    focused = [workspace["idx"] for workspace in json.loads(konveyor("Workspaces")) if workspace["is_focused"]]
    checks.equal(focused, [1], "its workspace is the one shown")


def later_windows_open_normally(checks):
    activate("B")
    open_client("G")
    checks.equal(layout()["G"][0], 1, "a window that was not open at logout opens on the focused workspace")


def main():
    phases = {"logout": (arrange, layout_is_saved, a_cancelled_logout_resumes_saving_with_the_next_window, logging_out_keeps_the_saved_layout), "login": (windows_return, later_windows_open_normally)}
    Checks().run(*phases[sys.argv[1]])


if __name__ == "__main__":
    main()
