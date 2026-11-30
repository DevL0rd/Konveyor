#!/usr/bin/env python3
"""The overview paints nothing at rest unless a look truly animates, holds still on battery and with reduced motion, stops soon after a hover settles, and the default look costs under a millisecond a frame on a 5120x1440 output."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))
sys.path.insert(0, str(HERE / "runners"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    import overview_config
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_effects_still.py", timeout=580, extra_kwinrc=KWINRC, global_shortcuts=True, width=5120, height=1440, system_bus=True, config_kdl=overview_config.plain_ring_config())


if __name__ == "__main__":
    sys.exit(main())
