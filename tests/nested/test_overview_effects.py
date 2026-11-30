#!/usr/bin/env python3
"""The overview looks are identical to the plain desktop at zoom 1 and after landing, change smoothly through every open and close including the minimap expand, and leave the Meta+W frame the same whichever way the overview opens."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))
sys.path.insert(0, str(HERE / "runners"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    import overview_config
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_effects.py", timeout=580, extra_kwinrc=KWINRC, global_shortcuts=True, output_count=2, clients=(), config_kdl=overview_config.plain_ring_config())


if __name__ == "__main__":
    sys.exit(main())
