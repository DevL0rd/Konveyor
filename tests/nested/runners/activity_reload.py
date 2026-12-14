#!/usr/bin/env python3
import json
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from activities import activities, manager_running, switch_to
from checks import Checks
from kwinsession import activate, for_window, konveyor, konveyor_action, managed_titles, reload_konveyor, run_script, wait_for


def workspace_of(title):
    window = next(window["id"] for window in json.loads(konveyor("Windows")) if window["title"] == title)
    workspaces = json.loads(konveyor("Workspaces"))
    return next(index for index, workspace in enumerate(workspaces) if any(window in column for column in workspace["columns"]))


def hidden_workspace_survives_a_reload(checks):
    home = activities("CurrentActivity")
    away = activities("AddActivity", "Away")
    checks.expect(wait_for(lambda: away in run_script('print("MARK|" + workspace.activities.join(","));')[0]), "KWin knows the new activity")
    for title in ("A", "B", "C"):
        run_script(for_window(title, f'w.activities = ["{home}"];'))
    activate("B")
    checks.equal(konveyor_action("move-window-to-workspace-down"), "", "B moves to its own workspace")
    checks.expect(wait_for(lambda: workspace_of("B") > workspace_of("A")), "B sits below A")
    run_script(for_window("B", f'w.activities = ["{away}"];'))
    checks.expect(wait_for(lambda: "B" not in managed_titles()), "B leaves the layout with its activity")
    checks.expect(reload_konveyor(("A", "C")), "the reloaded effect manages the windows of this activity")
    switch_to(checks, away)
    checks.expect(wait_for(lambda: managed_titles() == ["B"]), f"B is managed again on its own activity ({managed_titles()})")
    switch_to(checks, home)
    run_script(for_window("B", "w.activities = [];"))
    checks.expect(wait_for(lambda: managed_titles() == ["A", "B", "C"]), f"B joins the row again ({managed_titles()})")


def main():
    manager = subprocess.Popen(["/usr/lib/kactivitymanagerd"])
    try:
        if not wait_for(manager_running, 30):
            print("kactivitymanagerd did not start\nRESULT: FAIL")
            return
        Checks().run(hidden_workspace_survives_a_reload)
    finally:
        manager.terminate()
        manager.wait(timeout=10)


if __name__ == "__main__":
    main()
