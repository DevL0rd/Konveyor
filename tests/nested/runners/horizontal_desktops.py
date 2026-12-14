#!/usr/bin/env python3
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from checks import Checks, load_config
from kwinsession import konveyor_action, open_client, qdbus, run_script, wait_for

KWIN_MAXIMUM_DESKTOPS = 25


def rows():
    return int(qdbus("org.kde.KWin", "/VirtualDesktopManager", "org.freedesktop.DBus.Properties.Get", "org.kde.KWin.VirtualDesktopManager", "rows"))


def desktop_count():
    return int(run_script('print("MARK|" + workspace.desktops.length);')[0])


def horizontal(checks):
    checks.equal(konveyor_action("focus-workspace", "1"), "", "start on the first workspace")
    open_client("Horizontal A")
    checks.expect(wait_for(lambda: desktop_count() == 2), "an occupied workspace and the empty one give two desktops")
    checks.equal(rows(), 1, "the desktops sit in one row")
    konveyor_action("focus-workspace", "2")
    open_client("Horizontal B")
    checks.expect(wait_for(lambda: desktop_count() == 3), "a third desktop appears")
    checks.equal(rows(), 1, "adding a desktop keeps the one row")


def toggle(checks):
    checks.expect(load_config("layout { }\n"), "turn horizontal desktops off live")
    checks.expect(wait_for(lambda: rows() == desktop_count()), "the desktops go back to one column")
    checks.expect(load_config("layout { horizontal-desktops; }\n"), "turn them on again live")
    checks.expect(wait_for(lambda: rows() == 1), "the desktops return to one row")


def workspace_limit(checks):
    for index in range(3, 27):
        konveyor_action("focus-workspace", str(index))
        open_client(f"Limit {index}", width=200, height=150)
    checks.expect(wait_for(lambda: desktop_count() == KWIN_MAXIMUM_DESKTOPS, 20), f"KWin stops at {KWIN_MAXIMUM_DESKTOPS} desktops ({desktop_count()})")
    checks.expect(wait_for(lambda: "because the compositor supports at most" in Path(os.environ["KONVEYOR_KWIN_LOG"]).read_text(), 20),
                  "Konveyor reports that it will not add a workspace beyond what KWin supports")
    checks.equal(konveyor_action("focus-workspace", "1"), "", "Konveyor still switches workspaces after hitting the limit")


def main():
    Checks().run(horizontal, toggle, workspace_limit)


if __name__ == "__main__":
    main()
