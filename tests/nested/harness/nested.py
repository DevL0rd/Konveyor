#!/usr/bin/env python3
import argparse
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import textwrap
from pathlib import Path

BREEZE_DECORATION = """
[org.kde.kdecoration2]
NoPlugin=false
library=org.kde.breeze
theme=Breeze
"""

NARROW_COLUMNS = """
window-rule {
    default-column-width { proportion 0.3; }
}
"""

REPO = Path(__file__).resolve().parents[3]
HARNESS = Path(__file__).resolve().parent

BUS_CONFIG = """<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <keep_umask/>
  <listen>unix:tmpdir=/tmp</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
"""

NOTIFICATIONS_PRELUDE = """
python3 {server} "{log}" &
for _ in $(seq 200); do [ -e "{log}.ready" ] && break; sleep 0.05; done
"""


SYSTEM_BUS_PRELUDE = """
dbus-daemon --config-file="{config}" --address="unix:path={path}" --nofork &
for _ in $(seq 200); do [ -S "{path}" ] && break; sleep 0.05; done
"""

PLASMASHELL = """
/usr/lib/kactivitymanagerd > "$KONVEYOR_TEST_ROOT/kactivitymanagerd.log" 2>&1 &
for _ in $(seq 600); do qdbus6 org.kde.ActivityManager > /dev/null 2>&1 && break; sleep 0.1; done
plasmashell --no-respawn > "$KONVEYOR_TEST_ROOT/plasmashell.log" 2>&1 &
"""

def build_dir():
    return Path(os.environ.get("KONVEYOR_BUILD_DIR", REPO / "build"))


def link_konveyor_imports(imports):
    konveyor = Path(imports) / "org" / "kde" / "konveyor"
    konveyor.mkdir(parents=True, exist_ok=True)
    (konveyor / "settings").symlink_to(build_dir() / "bin" / "org" / "kde" / "konveyor" / "settings")
    (konveyor / "components").symlink_to(REPO / "src" / "components")
    return imports


def run_in_plasmashell(runner, **options):
    with tempfile.TemporaryDirectory(prefix="konveyor-imports-") as imports:
        return run_runner(runner, setup=f'export QML_IMPORT_PATH="{link_konveyor_imports(imports)}"\n' + PLASMASHELL, **options)


class NestedSession:
    def __init__(self, width=1920, height=1080, config_kdl=None, extra_kwinrc="", global_shortcuts=False, xwayland=False, output_count=1,
                 input_method=None, files=None, notifications=False, hidden_data=(), effect_copies=(), permission_checks=False, lockscreen=False,
                 force_animations=False, system_bus=False):
        self.output_count = output_count
        self.width = width
        self.height = height
        self.root = Path(tempfile.mkdtemp(prefix="konveyor-test-"))
        self.socket = f"konveyor-test-{os.getpid()}-{self.root.name}"
        self.config_home = self.root / "config"
        self.data_home = self.root / "data"
        self.state_home = self.root / "state"
        self.home = self.root / "home"
        self.cache_home = self.root / "cache"
        self.runtime = self.root / "runtime"
        for directory in (self.config_home, self.data_home, self.state_home, self.home, self.cache_home, self.runtime):
            directory.mkdir(mode=0o700)
        (self.config_home / "kwinrc").write_text(textwrap.dedent(f"""\
            [org.kde.kdecoration2]
            NoPlugin=true

            [Plugins]
            konveyor_effectEnabled=true
            slideEnabled=false
            {extra_kwinrc}
            """))
        if config_kdl is not None:
            (self.config_home / "konveyor").mkdir()
            (self.config_home / "konveyor" / "config.kdl").write_text(config_kdl)
        for relative, text in (files or {}).items():
            path = self.root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        (self.root / "bus.conf").write_text(BUS_CONFIG)
        self.data_dirs = self.hide_data(hidden_data) if hidden_data else None
        self.plugins = self.root / "plugins"
        for name in effect_copies:
            copy = self.plugins / "kwin" / "effects" / "plugins" / f"{name}.so"
            copy.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(build_dir() / "bin" / "kwin" / "effects" / "plugins" / "konveyor_effect.so", copy)
        self.global_shortcuts = global_shortcuts
        self.xwayland = xwayland
        self.input_method = input_method
        self.notifications = notifications
        self.notifications_log = self.root / "notifications.jsonl"
        self.permission_checks = permission_checks
        self.lockscreen = lockscreen
        self.system_bus = system_bus
        self.force_animations = force_animations
        self.proc = None
        self.log_path = self.root / "kwin.log"

    def hide_data(self, hidden):
        overlays = []
        for index, directory in enumerate(os.environ.get("XDG_DATA_DIRS", "/usr/local/share:/usr/share").split(":")):
            overlay = self.root / "data-dirs" / str(index)
            overlay.mkdir(parents=True)
            for entry in Path(directory).glob("*"):
                if entry.name not in hidden:
                    (overlay / entry.name).symlink_to(entry)
            overlays.append(str(overlay))
        return ":".join(overlays)

    def env(self):
        env = {k: v for k, v in os.environ.items() if k not in ("WAYLAND_DISPLAY", "DISPLAY", "DBUS_SESSION_BUS_ADDRESS", "QT_QPA_PLATFORM", "KDE_FULL_SESSION", "XDG_CURRENT_DESKTOP", "SESSION_MANAGER")}
        env["HOME"] = str(self.home)
        env["XDG_CONFIG_HOME"] = str(self.config_home)
        env["XDG_DATA_HOME"] = str(self.data_home)
        env["XDG_STATE_HOME"] = str(self.state_home)
        env["XDG_CACHE_HOME"] = str(self.cache_home)
        env["XDG_RUNTIME_DIR"] = str(self.runtime)
        env["KONVEYOR_OUTSIDE_DIRS"] = ":".join(dict.fromkeys(filter(None, (os.environ.get("HOME"), os.environ.get("XDG_RUNTIME_DIR"), f"/run/user/{os.getuid()}"))))
        env["XDG_CONFIG_DIRS"] = "/etc/xdg"
        env["QT_WAYLAND_DISABLE_WINDOWDECORATION"] = "1"
        env["QT_WAYLAND_FRAME_CALLBACK_TIMEOUT"] = "0"
        if self.data_dirs:
            env["XDG_DATA_DIRS"] = self.data_dirs
        env["KONVEYOR_TEST_ROOT"] = str(self.root)
        env["KONVEYOR_NOTIFICATIONS_LOG"] = str(self.notifications_log)
        env["QT_PLUGIN_PATH"] = f"{self.plugins}:{build_dir() / 'bin'}:{os.environ.get('QT_PLUGIN_PATH', '/usr/lib/qt6/plugins')}"
        env["KWIN_SCREENSHOT_NO_PERMISSION_CHECKS"] = "1"
        if not self.permission_checks:
            env["KWIN_WAYLAND_NO_PERMISSION_CHECKS"] = "1"
        env["QT_LOGGING_RULES"] = "kwin_*.debug=false"
        env["QT_FORCE_STDERR_LOGGING"] = "1"
        env["KSCREEN_BACKEND_INPROCESS"] = "1"
        if self.lockscreen or self.system_bus:
            env["DBUS_SYSTEM_BUS_ADDRESS"] = f"unix:path={self.runtime / 'system-bus'}"
        if self.force_animations:
            env["KWIN_EFFECTS_FORCE_ANIMATIONS"] = "1"
        return env

    def kwin_arguments(self, script):
        arguments = ["--virtual"] if self.lockscreen else ["--virtual", "--no-lockscreen"]
        if not self.global_shortcuts:
            arguments.append("--no-global-shortcuts")
        if self.xwayland:
            arguments.append("--xwayland")
        if self.input_method:
            arguments += ["--inputmethod", self.input_method]
        return arguments + ["--socket", self.socket, "--width", str(self.width), "--height", str(self.height),
                            "--output-count", str(self.output_count), "--exit-with-session", str(script)]

    def start(self, session_script):
        script = self.root / "session.sh"
        script.write_text("#!/bin/sh\n" + session_script)
        script.chmod(0o755)
        prelude = NOTIFICATIONS_PRELUDE.format(server=HARNESS / "notifications.py", log=self.notifications_log) if self.notifications else ""
        if self.system_bus:
            prelude += SYSTEM_BUS_PRELUDE.format(config=self.root / "bus.conf", path=self.runtime / "system-bus")
        log = open(self.log_path, "a")
        command = ["dbus-run-session", f"--config-file={self.root / 'bus.conf'}", "--", "sh", "-c", prelude + 'exec kwin_wayland "$@"', "kwin",
                   *self.kwin_arguments(script)]
        self.proc = subprocess.Popen(command, env=self.env(), stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        return self.proc

    def wait(self, timeout):
        try:
            return self.proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(self.proc.pid, signal.SIGTERM)
            self.proc.wait(timeout=10)
            raise

    def log(self):
        return self.log_path.read_text(errors="replace")

    def cleanup(self):
        if self.system_bus:
            try:
                os.killpg(self.proc.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
        shutil.rmtree(self.root, ignore_errors=True)


RUNNER_SCRIPT = """
export QT_QPA_PLATFORM=wayland
{setup}{prelude}python3 {runner} {arguments} > "$KONVEYOR_REPORT" 2>&1
"""


def wrapped_config():
    config = (REPO / "data" / "default-config.kdl").read_text()
    wrapped = config.replace("    wrap-columns false\n", "    wrap-columns\n", 1)
    if wrapped == config:
        raise RuntimeError("the default config no longer has the wrap-columns line these tests rewrite")
    return wrapped


def run_runner(runner, timeout, extra_config="", client="client.qml", arguments="", clients=("A", "B", "C"), setup="", **session):
    prelude = f'python3 {HARNESS / "clients.py"} {client} {" ".join(clients)} > "$KONVEYOR_REPORT" 2>&1 && ' if clients else ""
    script = RUNNER_SCRIPT.format(setup=setup, prelude=prelude, runner=runner, arguments=arguments)
    return run_script(script, timeout, extra_config, **session)


def run_script(script, timeout, extra_config="", config_kdl=None, write_config=True, **session):
    config = (REPO / "data" / "default-config.kdl").read_text() + extra_config if config_kdl is None else config_kdl
    session = NestedSession(config_kdl=config if write_config else None, **session)
    report = session.root / "report.txt"
    session.start(f'export KONVEYOR_REPORT="{report}"\nexport KONVEYOR_KWIN_LOG="{session.log_path}"\n' + script)
    try:
        session.wait(timeout=timeout)
    except Exception as error:
        print(f"nested session did not finish: {error}")
    if not report.exists():
        print("the nested session produced no report")
        print("\n".join(session.log().splitlines()[-25:]))
        session.cleanup()
        return 2
    text = report.read_text()
    print(text.strip())
    passed = "RESULT: PASS" in text
    if not passed:
        print("\n".join(session.log().splitlines()[-40:]))
    session.cleanup()
    return 0 if passed else 1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("script", help="shell snippet run inside the nested session")
    parser.add_argument("--timeout", type=int, default=60)
    parser.add_argument("--keep", action="store_true")
    args = parser.parse_args()
    session = NestedSession()
    session.start(Path(args.script).read_text())
    try:
        code = session.wait(args.timeout)
    finally:
        print(session.log())
        if not args.keep:
            session.cleanup()
        else:
            print("kept", session.root)
    sys.exit(code)


if __name__ == "__main__":
    main()
