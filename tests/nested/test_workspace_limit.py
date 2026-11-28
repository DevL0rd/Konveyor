#!/usr/bin/env python3
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "harness"))


def main():
    from nested import run_runner

    return run_runner(HERE / "runners" / "workspace_limit.py", timeout=300,
                      config_kdl='animations { workspace-switch { duration-ms 4000; }; }\n', clients=())


if __name__ == "__main__":
    sys.exit(main())
