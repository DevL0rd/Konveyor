#!/usr/bin/env bash
set -euo pipefail

INSTALLER_WIDGETS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SOURCE_WIDGETS_DIR="$INSTALLER_WIDGETS_DIR"
WIDGETS_RUNTIME_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/konveyor/widgets"

say() {
    printf '\033[1;34m==>\033[0m %s\n' "$*"
}

die() {
    printf '\033[1;31merror:\033[0m %s\n' "$*" >&2
    exit 1
}

stage_runtime() {
    [[ -f $SOURCE_WIDGETS_DIR/lib.sh && -f $SOURCE_WIDGETS_DIR/service/konveyor-widgets ]] \
        || die "widget source is incomplete: $SOURCE_WIDGETS_DIR"
    if [[ $SOURCE_WIDGETS_DIR == "$WIDGETS_RUNTIME_DIR" ]]; then
        return
    fi
    local parent temporary previous
    parent=$(dirname "$WIDGETS_RUNTIME_DIR")
    mkdir -p "$parent"
    temporary=$(mktemp -d "$parent/.widgets.XXXXXX")
    previous="$parent/.widgets.previous.$$"
    cp -a "$SOURCE_WIDGETS_DIR/." "$temporary/"
    find "$temporary" -name .git -prune -exec rm -rf {} +
    if [[ -e $WIDGETS_RUNTIME_DIR ]]; then
        mv "$WIDGETS_RUNTIME_DIR" "$previous"
    fi
    mv "$temporary" "$WIDGETS_RUNTIME_DIR"
    rm -rf "$previous"
}

stage_runtime
WIDGETS_DIR="$WIDGETS_RUNTIME_DIR"
source "$WIDGETS_DIR/lib.sh"

RESTART_PLASMA=true
KONTROL_PANEL_ONLY=false
KONTROL_PANEL=true

usage() {
    cat <<EOF
Usage: widgets/install.sh [--no-restart] [--kontrol-panel-only | --no-kontrol-panel]

Installs the Konveyor widgets, the Kontrol Panel, their collector service and helper commands.
Run it again at any time to update them.

  --no-restart          Leave Plasma running; the new widgets load on its next start
  --kontrol-panel-only  Install only the Kontrol Panel: its service, shortcuts, helper commands and
                        friends collector, without the widgets and without restarting Plasma
  --no-kontrol-panel    Install the widgets without the Kontrol Panel; removes it if installed and
                        gives Meta and Alt+F1 back to the Plasma Application Launcher
EOF
}

for argument in "$@"; do
    case "$argument" in
    --no-restart) RESTART_PLASMA=false ;;
    --kontrol-panel-only) KONTROL_PANEL_ONLY=true ;;
    --no-kontrol-panel) KONTROL_PANEL=false ;;
    -h | --help) usage; exit 0 ;;
    *) die "unknown option: $argument" ;;
    esac
done

if $KONTROL_PANEL_ONLY && ! $KONTROL_PANEL; then
    die "--kontrol-panel-only and --no-kontrol-panel contradict each other; choose one"
fi

[[ $EUID -ne 0 ]] || die "run the widget installer as your normal user"
[[ -e $SHARED_DIR/FileWatcher.qml ]] || die "widgets/shared/common is empty; run: git submodule update --init --recursive"

REQUIRED_COMMANDS=(python3 kpackagetool6 kwriteconfig6 systemctl journalctl busctl gdbus kscreen-doctor jq ssh curl)
$KONTROL_PANEL_ONLY && REQUIRED_COMMANDS=(python3 systemctl busctl)

check_commands() {
    local missing=()
    for command_name in "${REQUIRED_COMMANDS[@]}"; do
        command -v "$command_name" >/dev/null || missing+=("$command_name")
    done
    if ((${#missing[@]})); then
        die "missing commands for the widgets: ${missing[*]} (run ./install.sh without --skip-deps, or install them)"
    fi
    python3 -c "import pynvml" >/dev/null 2>&1 || say "Note: install python-nvidia-ml-py for NVIDIA GPU stats in System and Process Monitor"
    grep -qwE 'systemd-journal|wheel|adm' <<<"$(id -nG)" \
        || say "Note: add yourself to systemd-journal to see every log in System Log: sudo usermod -aG systemd-journal $USER"
}

link_commands() {
    say "Linking widget commands into $BIN_DIR"
    mkdir -p "$BIN_DIR"
    link_command system-monitor/bin/sysmon-collect
    link_command process-monitor/bin/procmon-collect
    link_command router-monitor/bin/routermon-collect
    link_command router-monitor/bin/routermon-ctl
    link_command router-monitor/bin/routermon-config
    link_command router-monitor/bin/routermon-speedtest
    link_command system-log/bin/logmon-collect
    link_command service/monitor-overlay
    install -m755 "$WIDGETS_DIR/screen-rotate/bin/linux-plasma-screen-rotate" "$BIN_DIR/linux-plasma-screen-rotate"
}

create_configs() {
    seed_config system-monitor "Linux-System-Monitor"
    seed_config process-monitor "Linux-Process-Mon"
    seed_config router-monitor "Linux-Router-Monitor" "set your router host, user and AdGuard Home login there"
    chmod 0600 "$CONFIG_HOME/Linux-Router-Monitor/config.json"
}

install_kontrol_panel_alone() {
    check_commands
    prepare_kontrol_panel
    install_collector_service portals
    install_kontrol_panel_plasmoid
    install_kontrol_panel
    say "The Kontrol Panel is installed; the other Konveyor widgets are not"
}

main() {
    if $KONTROL_PANEL_ONLY; then
        install_kontrol_panel_alone
        return
    fi
    if ! $KONTROL_PANEL && ! $RESTART_PLASMA && [[ -e $LAUNCHER_SET_UP ]]; then
        die "the Kontrol Panel button is still in a Plasma panel; run ./install.sh --no-kontrol-panel so Plasma restarts and the Application Launcher comes back"
    fi
    check_commands
    remove_keyboard_toggle
    link_commands
    create_configs
    prepare_kontrol_panel
    push_router_collector
    configure_file_access
    install_collector_service
    install_plasmoids
    "$WIDGETS_DIR/desktop-hider/desktop-containment" install
    if $KONTROL_PANEL; then
        install_games_shortcut
        install_kontrol_panel
    else
        remove_games_shortcut
        remove_kontrol_panel_service
        restore_launcher_keys
    fi
    if $RESTART_PLASMA; then
        take_over_launcher_and_restart
    else
        python3 "$WIDGETS_DIR/service/overlay-hosts" install "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
        say "Plasma was left running; the widgets load on its next start"
    fi
    say "Konveyor widgets are installed. Add them from Add Widgets; configs live in ~/.config"
}

main
