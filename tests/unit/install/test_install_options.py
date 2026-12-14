#!/usr/bin/env python3
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from harness import HarnessTest

STATE = Path(".local") / "state" / "konveyor"


class TestInstallOptions(HarnessTest):
    def plugins(self):
        return self.harness.config("kwinrc")[("Plugins",)]

    def test_a_second_install_changes_nothing(self):
        self.assertSucceeded(self.harness.install("--skip-deps"))
        before = self.harness.snapshot()
        first = self.harness.calls("sudo")
        self.assertSucceeded(self.harness.install("--skip-deps"))
        self.assertEqual(self.harness.snapshot(), before)
        self.assertEqual(self.harness.calls("sudo"), first)

    def test_install_enables_the_effect_and_the_telemetry(self):
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets", "--no-kontrol-panel"))
        self.assertEqual(self.plugins(), {"blurEnabled": "true", "konveyor_effectEnabled": "false",
                                          "konveyor_effect_1700000000Enabled": "true"})
        self.assertEqual(self.harness.stub_state("kwin")["loaded"], ["konveyor_effect_1700000000"])
        self.assertIn("Konveyor is live now", result.stdout)
        self.assertIn("Settings: open System Settings > Window Management > Konveyor", result.stdout)
        self.assertNotIn("Meta+K", result.stdout)
        self.assertEqual((self.harness.home / STATE / "install-options").read_text(),
                         f"widgets=false\nkontrol-panel=false\nprefix={self.harness.prefix}\n")

    def assertNoKontrolPanel(self):
        home = self.harness.home
        self.assertFalse((home / ".config" / "systemd" / "user" / "konveyor-kontrol-panel.service").exists())
        self.assertFalse((home / ".local" / "share" / "dbus-1" / "services" / "org.devl0rd.KontrolPanel.service").exists())
        self.assertFalse((home / ".local" / "share" / "applications" / "org.devl0rd.KontrolPanel.desktop").exists())
        self.assertFalse((home / ".local" / "share" / "applications" / "org.devl0rd.portal.launcher.games.desktop").exists())
        self.assertFalse((self.harness.home / STATE / "launcher-set-up").exists())
        self.assertNotIn("konveyor-kontrol-panel.service", self.harness.stub_state("systemd")["enabled"])
        self.assertEqual(self.harness.shortcut("plasmashell", "activate application launcher"), ["Meta", "Alt+F1"])
        self.assertIn(self.harness.shortcut("konveyor-kontrol-panel", "toggle"), (None, []))
        self.assertEqual(self.harness.shortcut("org.devl0rd.portal.launcher.games.desktop", "_launch"), None)

    def test_no_widgets_with_no_kontrol_panel_installs_only_the_window_manager(self):
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets", "--no-kontrol-panel"))
        home = self.harness.home
        self.assertNoKontrolPanel()
        self.assertFalse((home / ".local" / "share" / "konveyor" / "widgets").exists())
        self.assertFalse((home / ".config" / "systemd" / "user" / "konveyor-widgets.service").exists())
        self.assertEqual(self.harness.stub_state("systemd")["enabled"], ["konveyor-update.service"])
        for command in ("portal-launcher", "portal-games", "portal-packages", "portal-friends", "sysmon-collect", "procmon-collect",
                        "routermon-collect", "logmon-collect", "monitor-overlay"):
            self.assertFalse((home / ".local" / "bin" / command).exists(), command)
        self.assertFalse((home / ".local" / "share" / "plasma" / "plasmoids").exists())
        self.assertNotIn(["systemctl", "--user", "stop", "plasma-plasmashell.service"], self.harness.calls("systemctl"))

    def test_no_widgets_installs_the_kontrol_panel_and_none_of_the_other_widgets(self):
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        home = self.harness.home
        units = home / ".config" / "systemd" / "user"
        self.assertTrue((units / "konveyor-kontrol-panel.service").exists())
        self.assertIn(f"{home}/.local/share/konveyor/widgets/portals/kontrol-panel", (units / "konveyor-kontrol-panel.service").read_text())
        self.assertTrue((home / ".local" / "share" / "dbus-1" / "services" / "org.devl0rd.KontrolPanel.service").exists())
        self.assertTrue((home / ".local" / "share" / "applications" / "org.devl0rd.KontrolPanel.desktop").exists())
        self.assertTrue((home / ".local" / "share" / "konveyor" / "widgets" / "portals" / "kontrol-panel" / "Main.qml").exists())
        self.assertTrue((home / ".local" / "share" / "konveyor" / "widgets" / "portals" / "kontrol-panel" / "lib" / "FileWatcher.qml").exists())
        self.assertIn("portals", (units / "konveyor-widgets.service").read_text().split("ExecStart=")[1].splitlines()[0].split())
        self.assertEqual(self.harness.stub_state("systemd")["enabled"],
                         ["konveyor-kontrol-panel.service", "konveyor-update.service", "konveyor-widgets.service"])
        for command in ("portal-launcher", "portal-games", "portal-packages", "portal-friends"):
            self.assertTrue((home / ".local" / "bin" / command).is_symlink(), command)
        for other in ("sysmon-collect", "procmon-collect", "routermon-collect", "logmon-collect", "monitor-overlay"):
            self.assertFalse((home / ".local" / "bin" / other).exists(), other)
        self.assertEqual(sorted(path.name for path in (home / ".local" / "share" / "plasma" / "plasmoids").iterdir()), ["org.devl0rd.portal.launcher"])
        self.assertFalse((home / ".local" / "share" / "applications" / "org.devl0rd.portal.launcher.games.desktop").exists())
        self.assertEqual(self.harness.shortcut("konveyor-kontrol-panel", "toggle"), ["Meta", "Alt+F1"])
        self.assertEqual(self.harness.shortcut("plasmashell", "activate application launcher"), [])
        self.assertEqual((home / STATE / "install-options").read_text(), f"widgets=false\nkontrol-panel=true\nprefix={self.harness.prefix}\n")
        self.assertNotIn(["systemctl", "--user", "stop", "plasma-plasmashell.service"], self.harness.calls("systemctl"))

    def test_no_kontrol_panel_installs_the_widgets_and_leaves_meta_on_the_application_launcher(self):
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-kontrol-panel"))
        home = self.harness.home
        self.assertNoKontrolPanel()
        self.assertTrue((home / ".local" / "bin" / "sysmon-collect").is_symlink())
        self.assertIn("konveyor-widgets.service", self.harness.stub_state("systemd")["enabled"])
        self.assertEqual(self.plugins()["process_monitor_telemetry_1700000000Enabled"], "true")
        installed = [call[-1] for call in self.harness.calls("kpackagetool6") if call[:4] == ["kpackagetool6", "-t", "Plasma/Applet", "-i"]
                     or call[:4] == ["kpackagetool6", "-t", "Plasma/Applet", "-u"]]
        self.assertFalse([path for path in installed if path.endswith("org.devl0rd.portal.launcher")])
        self.assertIn("Settings: open System Settings > Window Management > Konveyor", result.stdout)
        self.assertEqual((home / STATE / "install-options").read_text(), f"widgets=true\nkontrol-panel=false\nprefix={self.harness.prefix}\n")

    def test_switching_to_no_kontrol_panel_gives_meta_and_the_panel_back_to_the_application_launcher(self):
        applets = self.harness.home / ".config" / "plasma-org.kde.plasma.desktop-appletsrc"
        self.harness.write(applets, "[Containments][1]\nplugin=org.kde.panel\n\n[Containments][1][Applets][2]\nplugin=org.kde.plasma.kickoff\n\n"
                                    "[Containments][1][Applets][3]\nplugin=org.kde.plasma.taskmanager\n\n[Containments][1][Applets][4]\n"
                                    "plugin=org.kde.plasma.systemtray\n\n[Containments][1][General]\nAppletOrder=2;3;4\n")
        self.assertSucceeded(self.harness.install("--skip-deps"))
        self.assertEqual(self.harness.shortcut("konveyor-kontrol-panel", "toggle"), ["Meta", "Alt+F1"])
        self.assertIn("plugin=org.devl0rd.portal.launcher", applets.read_text())
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-kontrol-panel"))
        self.assertNoKontrolPanel()
        self.assertIn("[Containments][1][Applets][2]\nplugin=org.kde.plasma.kickoff\n", applets.read_text())
        self.assertNotIn("org.devl0rd.portal.launcher", applets.read_text())
        self.assertFalse((self.harness.home / STATE / "launcher-set-up").exists())
        self.assertIn(["kpackagetool6", "-t", "Plasma/Applet", "-r", "org.devl0rd.portal.launcher"], self.harness.calls("kpackagetool6"))
        self.assertTrue((self.harness.home / ".local" / "bin" / "sysmon-collect").is_symlink())
        self.assertSucceeded(self.harness.install("--skip-deps"))
        self.assertEqual(self.harness.shortcut("konveyor-kontrol-panel", "toggle"), ["Meta", "Alt+F1"])
        self.assertIn("plugin=org.devl0rd.portal.launcher", applets.read_text())

    def test_switching_an_install_with_only_the_kontrol_panel_to_no_kontrol_panel_removes_it_without_restarting_plasma(self):
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertEqual(self.harness.shortcut("konveyor-kontrol-panel", "toggle"), ["Meta", "Alt+F1"])
        self.harness.calls()
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets", "--no-kontrol-panel"))
        self.assertIn("Removing the Kontrol Panel because of --no-kontrol-panel", result.stdout)
        self.assertNoKontrolPanel()
        self.assertFalse((self.harness.home / ".local" / "share" / "konveyor" / "widgets").exists())
        self.assertFalse((self.harness.home / ".local" / "bin" / "portal-launcher").exists())
        self.assertNotIn(["systemctl", "--user", "stop", "plasma-plasmashell.service"], self.harness.calls("systemctl"))

    def test_switching_to_no_widgets_removes_the_widgets_and_turns_the_telemetry_off(self):
        self.assertSucceeded(self.harness.install("--skip-deps"))
        self.assertEqual(self.plugins()["process_monitor_telemetry_1700000000Enabled"], "true")
        self.assertEqual((self.harness.home / STATE / "install-options").read_text(), f"widgets=true\nkontrol-panel=true\nprefix={self.harness.prefix}\n")
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertNotIn("process_monitor_telemetry_1700000000Enabled", self.plugins())
        self.assertEqual(self.harness.stub_state("kwin")["loaded"], ["konveyor_effect_1700000000"])
        self.assertIn("Removing the Konveyor widgets because of --no-widgets", result.stdout)
        home = self.harness.home
        self.assertEqual(sorted(path.name for path in (home / ".local" / "share" / "plasma" / "plasmoids").iterdir()), ["org.devl0rd.portal.launcher"])
        for command in ("sysmon-collect", "procmon-collect", "routermon-collect", "logmon-collect", "monitor-overlay", "linux-plasma-screen-rotate"):
            self.assertFalse((home / ".local" / "bin" / command).exists(), command)
        self.assertTrue((home / ".local" / "bin" / "portal-launcher").is_symlink())
        self.assertTrue((home / ".config" / "systemd" / "user" / "konveyor-kontrol-panel.service").exists())
        self.assertTrue((home / ".local" / "share" / "konveyor" / "widgets" / "portals" / "kontrol-panel" / "Main.qml").exists())
        self.assertIn("portals", (home / ".config" / "systemd" / "user" / "konveyor-widgets.service").read_text().split("ExecStart=")[1].splitlines()[0].split())
        self.assertEqual(self.harness.shortcut("konveyor-kontrol-panel", "toggle"), ["Meta", "Alt+F1"])
        self.assertEqual(self.harness.shortcut("org.devl0rd.portal.launcher.games.desktop", "_launch"), None)
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertNotIn("Removing the Konveyor widgets", result.stdout)

    def test_switching_to_no_widgets_and_no_kontrol_panel_removes_the_widgets_and_the_kontrol_panel(self):
        self.assertSucceeded(self.harness.install("--skip-deps"))
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets", "--no-kontrol-panel"))
        self.assertIn("Removing the Konveyor widgets and the Kontrol Panel because of --no-widgets and --no-kontrol-panel", result.stdout)
        home = self.harness.home
        self.assertFalse((home / ".local" / "share" / "plasma" / "plasmoids").exists())
        self.assertFalse((home / ".local" / "share" / "konveyor" / "widgets").exists())
        self.assertFalse((home / ".local" / "bin" / "portal-launcher").exists())
        self.assertNoKontrolPanel()
        self.assertEqual((home / STATE / "install-options").read_text(), f"widgets=false\nkontrol-panel=false\nprefix={self.harness.prefix}\n")

    def test_no_widgets_gives_the_task_manager_back(self):
        applets = self.harness.home / ".config" / "plasma-org.kde.plasma.desktop-appletsrc"
        self.harness.write(applets, "[Containments][1]\nplugin=org.kde.panel\n\n[Containments][1][Applets][2]\nplugin=org.kde.plasma.kickoff\n\n"
                                    "[Containments][1][Applets][3]\nplugin=org.kde.plasma.taskmanager\n\n[Containments][1][Applets][4]\n"
                                    "plugin=org.kde.plasma.systemtray\n\n[Containments][1][General]\nAppletOrder=2;3;4\n")
        self.assertSucceeded(self.harness.install("--skip-deps"))
        self.assertIn("plugin=org.devl0rd.taskbar", applets.read_text())
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertIn("[Containments][1][Applets][3]\nplugin=org.kde.plasma.taskmanager\n", applets.read_text())
        self.assertFalse((self.harness.home / STATE / "taskbar-set-up").exists())

    def test_a_refused_effect_asks_for_a_new_login(self):
        self.harness.set_stub_state("kwin", {"running": True, "loaded": [], "refuse": ["konveyor_effect_1700000000"]})
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertIn("Log out and back in to start it", result.stdout)

    def test_dependencies_are_installed_unless_skipped(self):
        self.assertSucceeded(self.harness.install("--no-widgets"))
        self.assertEqual([call[:5] for call in self.harness.calls("sudo") if call[1] == "pacman"],
                         [["sudo", "pacman", "-S", "--needed", "--noconfirm"]])
        self.assertSucceeded(self.harness.install("--no-widgets", "--skip-deps"))
        self.assertEqual([call for call in self.harness.calls("sudo") if call[1] == "pacman"], [])

    def test_install_pulls_the_checkout_unless_told_not_to(self):
        self.harness.push_upstream_commit()
        head = self.harness.git("rev-parse", "HEAD")
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets", "--no-pull"))
        self.assertEqual(self.harness.git("rev-parse", "HEAD"), head)
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertIn("Updating source checkout", result.stdout)
        self.assertEqual(self.harness.git("rev-parse", "HEAD"), self.harness.git("rev-parse", "origin/main"))

    def test_a_branch_without_upstream_is_not_pulled(self):
        self.harness.git("checkout", "-q", "-b", "local")
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertNotIn("Updating source checkout", result.stdout)

    def test_a_diverged_checkout_stops_the_install(self):
        self.harness.push_upstream_commit()
        (self.harness.source / "local.txt").write_text("local")
        self.harness.git("add", "local.txt")
        self.harness.git("commit", "-qm", "Local")
        result = self.harness.install("--skip-deps", "--no-widgets")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(self.harness.calls("cmake"), [])

    def test_aur_installs_register_no_update_hook(self):
        for arguments, environment in ((["--aur"], {}), ([], {"KONVEYOR_AUR": "true"}), ([], {"KONVEYOR_AUR": "yes"})):
            with self.subTest(arguments=arguments, environment=environment):
                self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets", *arguments, env=environment))
                installs = [call[-1] for call in self.harness.calls("sudo") if call[1] == "install"]
                self.assertFalse([target for target in installs if "libalpm" in target or target.endswith("/install")])
                self.assertFalse((self.harness.home / ".local" / "share" / "konveyor" / "source").exists())
                self.assertFalse((self.harness.home / ".config" / "systemd" / "user" / "konveyor-update.service").exists())

    def test_an_aur_install_removes_an_earlier_update_hook(self):
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertTrue((self.harness.home / ".config" / "systemd" / "user" / "konveyor-update.service").exists())
        self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets", "--aur"))
        self.assertFalse((self.harness.home / ".config" / "systemd" / "user" / "konveyor-update.service").exists())
        self.assertFalse((self.harness.home / ".local" / "share" / "konveyor" / "source").exists())
        self.assertNotIn("konveyor-update.service", self.harness.stub_state("systemd")["enabled"])

    def test_options(self):
        usage = self.assertSucceeded(self.harness.install("--help")).stdout
        self.assertIn("--no-widgets", usage)
        self.assertIn("--no-kontrol-panel", usage)
        result = self.harness.install("--bogus")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("unknown option: --bogus", result.stderr)
        result = self.harness.install("--skip-deps", root=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("run install.sh as your normal user", result.stderr)
        self.assertEqual(self.harness.calls("cmake"), [])


class TestWidgetInstallerOptions(HarnessTest):
    def widgets(self, script, *arguments, root=False):
        return self.harness.run(str(self.harness.source / "widgets" / script), *arguments, root=root)

    def test_options(self):
        self.assertIn("--no-restart", self.assertSucceeded(self.widgets("install.sh", "--help")).stdout)
        self.assertIn("--no-kontrol-panel", self.assertSucceeded(self.widgets("install.sh", "--help")).stdout)
        for script, arguments in (("install.sh", ("--kontrol-panel-only", "--no-kontrol-panel")),
                                  ("uninstall.sh", ("--keep-kontrol-panel", "--kontrol-panel-only"))):
            result = self.widgets(script, *arguments)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("contradict each other", result.stderr)
        self.assertEqual(self.harness.calls("systemctl"), [])
        result = self.widgets("install.sh", "--bogus")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("unknown option: --bogus", result.stderr)
        for script in ("install.sh", "uninstall.sh"):
            result = self.widgets(script, root=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("as your normal user", result.stderr)

    def test_the_monitor_overlays_get_the_panel_ui_and_settings(self):
        self.assertSucceeded(self.widgets("install.sh", "--no-restart"))
        widgets = self.harness.home / ".local" / "share" / "konveyor" / "widgets"
        for monitor, plugin in (("system-monitor", "org.devl0rd.sysmon"), ("process-monitor", "org.devl0rd.procmon")):
            panel = widgets / monitor / "plasmoids" / f"{plugin}.panel" / "contents"
            overlay = widgets / monitor / "plasmoids" / f"{plugin}.overlay" / "contents"
            for name in ("ui/main.qml", "ui/FullView.qml", "ui/configGeneral.qml", "config/main.xml", "config/config.qml"):
                self.assertEqual((overlay / name).read_text(), (panel / name).read_text(), f"{plugin}.overlay {name}")

    def test_the_router_collector_is_pushed_on_install_and_removed_on_uninstall(self):
        self.assertSucceeded(self.widgets("install.sh", "--no-restart"))
        self.assertEqual(self.harness.calls("ssh"), [])
        config = self.harness.home / ".config" / "Linux-Router-Monitor" / "config.json"
        config.write_text('{"host": "router", "user": "root", "ssh_key": "~/.ssh/router", "remote_script": "/jffs/c.sh"}')
        self.assertSucceeded(self.widgets("install.sh", "--no-restart"))
        push = self.harness.calls("ssh")
        self.assertEqual(len(push), 1)
        self.assertEqual(push[0][-3:], [str(self.harness.home / ".ssh" / "router"), "root@router", "cat > /jffs/c.sh && chmod +x /jffs/c.sh"])
        self.assertSucceeded(self.widgets("uninstall.sh"))
        remove = self.harness.calls("ssh")
        self.assertEqual(remove[0][-3:], [str(self.harness.home / ".ssh" / "router"), "root@router", "rm -f /jffs/c.sh"])

    def test_an_update_without_the_kontrol_panel_does_not_pull_its_panel_button_out_under_a_running_plasma(self):
        self.harness.write(self.harness.home / STATE / "launcher-set-up", "")
        result = self.widgets("install.sh", "--no-restart", "--no-kontrol-panel")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("the Kontrol Panel button is still in a Plasma panel; run ./install.sh --no-kontrol-panel", result.stderr)
        self.assertEqual(self.harness.calls("systemctl"), [])

    def test_missing_commands_are_named(self):
        for name in ("kscreen-doctor", "jq"):
            (self.harness.stubs / name).unlink()
        result = self.widgets("install.sh", "--no-restart")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("missing commands for the widgets: kscreen-doctor jq", result.stderr)


class TestInstallFromAnArchive(HarnessTest):
    checkout = False

    def test_an_archive_install_registers_no_updates(self):
        result = self.assertSucceeded(self.harness.install("--skip-deps", "--no-widgets"))
        self.assertNotIn("Registering Konveyor with system updates", result.stdout)
        self.assertFalse((self.harness.home / ".config" / "systemd" / "user" / "konveyor-update.service").exists())


class TestBuild(HarnessTest):
    def build(self, prefix):
        built_for = self.harness.root / "built-for"
        self.assertSucceeded(self.harness.functions(f"KONVEYOR_PREFIX={prefix}; KONVEYOR_BUILT_FOR={built_for}; build"))
        return self.harness.calls("cmake")

    def test_the_build_is_clean_only_when_the_system_changed(self):
        self.assertIn("--clean-first", self.build(self.harness.prefix)[1])
        self.harness.write(self.harness.root / "built-for", self.harness.functions("system_fingerprint").stdout)
        self.assertNotIn("--clean-first", self.build(self.harness.prefix)[1])
        self.harness.write(self.harness.system / "usr" / "lib" / "libQt6Core.so.6.10.0", "")
        (self.harness.system / "usr" / "lib" / "libQt6Core.so.6").unlink()
        (self.harness.system / "usr" / "lib" / "libQt6Core.so.6").symlink_to("libQt6Core.so.6.10.0")
        self.assertIn("--clean-first", self.build(self.harness.prefix)[1])

    def test_the_fingerprint_names_what_the_build_depends_on(self):
        self.assertEqual(self.harness.functions("system_fingerprint").stdout.splitlines()[:2], ["kwin=6.7.0", "qt=6.9.1"])

    def test_a_usr_prefix_uses_the_system_qt_paths(self):
        self.assertIn("-DKDE_INSTALL_USE_QT_SYS_PATHS=ON", self.build("/usr")[0])
        self.assertIn("-DKDE_INSTALL_USE_QT_SYS_PATHS=OFF", self.build(self.harness.prefix)[0])
        self.assertIn(f"-DCMAKE_INSTALL_PREFIX={self.harness.prefix}", self.build(self.harness.prefix)[0])


if __name__ == "__main__":
    unittest.main()
