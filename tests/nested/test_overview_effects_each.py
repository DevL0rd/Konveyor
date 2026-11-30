#!/usr/bin/env python3
"""Each overview look on its own against the plain overview: vignette, blur, desaturate and tint, parallax, shadows, depth, hover lift and glow, selection glide, edge glow and separator reveal match their formulas and touch nothing else."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))
sys.path.insert(0, str(HERE / "runners"))

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def main():
    import overview_config
    from nested import run_runner

    return run_runner(HERE / "runners" / "overview_effects_each.py", timeout=580, extra_kwinrc=KWINRC, global_shortcuts=True, output_count=2, clients=(), config_kdl=overview_config.plain_ring_config())


if __name__ == "__main__":
    sys.exit(main())
