#!/usr/bin/env python3
"""The Meta-hold minimap shows after its delay on the focused output with every window of every workspace and no workspace sections, a tap opens the launcher, chords and fullscreen hide it, it sits under the cursor, its hint names the shortcut, it stays through a peek, and a click expands it into the overview."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "minimap.py", timeout=580, extra_kwinrc=KWINRC, global_shortcuts=True, output_count=2, clients=())


if __name__ == "__main__":
    sys.exit(main())
