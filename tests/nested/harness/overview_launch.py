import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "runners"))

import overview_config
from nested import run_runner

KWINRC = "zoomEnabled=true\noverviewEnabled=true\nkonveyor_test_touchpadEnabled=true\n"


def run_overview(runner, **session):
    return run_runner(ROOT / "runners" / runner, timeout=580, extra_kwinrc=KWINRC, global_shortcuts=True, config_kdl=overview_config.plain_ring_config(), **session)
