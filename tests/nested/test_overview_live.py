#!/usr/bin/env python3
"""Windows on scrolled-off columns and other workspaces keep updating in the overview, and a client that acks late causes no jump."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_live.py", timeout=420, extra_kwinrc=KWINRC, global_shortcuts=True, client="live-client.qml")


if __name__ == "__main__":
    sys.exit(main())
