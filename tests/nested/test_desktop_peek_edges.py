#!/usr/bin/env python3
"""Hold Meta with the peek-desktop experiment on while a panel is open and a window is minimized, while no window is focused, and with the pointer on another output."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import run_runner

    return run_runner(
        HERE / "runners" / "desktop_peek_edges.py",
        timeout=300,
        global_shortcuts=True,
        output_count=2,
        extra_config="experiments { peek-desktop { on; delay-ms 300; }; }\n",
    )


if __name__ == "__main__":
    sys.exit(main())
