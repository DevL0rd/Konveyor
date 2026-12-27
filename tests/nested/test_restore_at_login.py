#!/usr/bin/env python3
"""Arrange windows, log out, log in again in a new KWin with the same home, and check the windows return to where they were."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

PHASE = """
export KONVEYOR_REPORT="{report}"
export KONVEYOR_KWIN_LOG="{log}"
export QT_QPA_PLATFORM=wayland
python3 {runner} {phase} >> "$KONVEYOR_REPORT" 2>&1
"""


def main():
    from nested import REPO, NestedSession

    config = (REPO / "data" / "default-config.kdl").read_text()
    restoring = config.replace("    restore-windows-at-login false\n", "    restore-windows-at-login\n", 1)
    if restoring == config:
        raise RuntimeError("the default config no longer has the restore-windows-at-login line this test rewrites")
    session = NestedSession(config_kdl=restoring)
    report = session.root / "report.txt"
    phases = ("logout", "login")
    for phase in phases:
        session.start(PHASE.format(report=report, log=session.log_path, runner=HERE / "runners" / "restore_at_login.py", phase=phase))
        try:
            session.wait(timeout=240)
        except Exception as error:
            print(f"the {phase} session did not finish: {error}")
    text = report.read_text() if report.exists() else ""
    print(text.strip())
    passed = text.count("RESULT: PASS") == len(phases)
    if not passed:
        print("\n".join(session.log().splitlines()[-60:]))
    session.cleanup()
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
