#!/usr/bin/env python3
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from kwinsession import managed_titles, konveyor, activate, for_window, open_client, run_script, wait_for, window_state

ROOT = Path(os.environ["KONVEYOR_TEST_ROOT"])
CONFIG = """animations { off; }
layout {
    gaps 0
    default-column-width { proportion 1.0; }
}
experiments { prevent-fullscreen-minimize; prevent-fullscreen-exit; }
"""
COVER = "A"
SMALL = "Small"


def set_no_border(title, value):
    print(title, run_script(for_window(title, f"w.noBorder = {value}; print('MARK|' + w.noBorder);")))


def covers_output(title):
    return (window_state(title) or "").split("|")[1].startswith("0,0 1920x1080")


def main():
    problems = []
    config = ROOT / "config" / "konveyor" / "config.kdl"
    config.write_text(CONFIG)
    error = konveyor("LoadConfigFile", str(config))
    if error:
        raise RuntimeError(error)
    activate(COVER)
    set_no_border(COVER, "true")
    small = open_client(SMALL, 300, 200)
    set_no_border(SMALL, "true")
    activate(COVER)
    if not wait_for(lambda: covers_output(COVER), 30):
        problems.append(f"the borderless window did not fill the output ({window_state(COVER)})")
    print(f"cover {window_state(COVER)} small {window_state(SMALL)}")
    small.terminate()
    wait_for(lambda: SMALL not in managed_titles(), 30)
    print("RESULT:", "FAIL" if problems else "PASS")


if __name__ == "__main__":
    main()
