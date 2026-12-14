#!/usr/bin/env python3
"""Opening, toggling and refusing the overview around KDE Zoom: a request while the magnifier is on waits for it, a second toggle cancels it, another fullscreen effect refuses it and a missing magnifier is reported."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "harness"))
sys.path.insert(0, str(Path(__file__).resolve().parent / "runners"))


def main():
    import overview_config
    import overview_launch
    from nested import run_runner

    return run_runner(overview_launch.ROOT / "runners" / "zoom_requests.py", timeout=580, extra_kwinrc=overview_launch.KWINRC + "windowviewEnabled=true\n", global_shortcuts=True,
                      config_kdl=overview_config.plain_ring_config())


if __name__ == "__main__":
    sys.exit(main())
