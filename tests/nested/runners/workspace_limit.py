#!/usr/bin/env python3
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from checks import Checks
from kwinsession import for_window, konveyor_action, open_client, run_script, wait_for

KWIN_MAXIMUM = 25
PRESSES = 3 * KWIN_MAXIMUM


def kde_count():
    return int(run_script('print("MARK|" + workspace.desktops.length);')[0])


def press_burst(checks):
    checks.equal(konveyor_action("focus-workspace", "1"), "", "start on the first workspace")
    open_client("Pinned")
    run_script(for_window("Pinned", "w.onAllDesktops = true;"))
    checks.expect(wait_for(lambda: kde_count() == 2), "the pinned window and the empty workspace give two desktops")
    peak = 0
    failed = []
    for _ in range(PRESSES):
        failed.append(konveyor_action("focus-window-or-workspace-down"))
        peak = max(peak, kde_count())
    checks.equal([reply for reply in failed if reply], [], f"all {PRESSES} focus-down presses succeed")
    checks.expect(peak <= KWIN_MAXIMUM, f"a burst of focus-down presses never asks for more than KWin's {KWIN_MAXIMUM} desktops (peak {peak})")
    checks.expect(wait_for(lambda: kde_count() == 2, 30), "the stale empty workspaces go away once the switch settles")


def main():
    Checks().run(press_burst)


if __name__ == "__main__":
    main()
