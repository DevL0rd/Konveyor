#!/usr/bin/env bash
set -euo pipefail

SCRIPT_WIDGETS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIDGETS_RUNTIME_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/konveyor/widgets"
WIDGETS_DIR="$SCRIPT_WIDGETS_DIR"
[[ -f $WIDGETS_RUNTIME_DIR/lib.sh ]] && WIDGETS_DIR="$WIDGETS_RUNTIME_DIR"

say() {
    printf '\033[1;34m==>\033[0m %s\n' "$*"
}

die() {
    printf '\033[1;31merror:\033[0m %s\n' "$*" >&2
    exit 1
}

source "$WIDGETS_DIR/lib.sh"

PLASMOIDS=(
    org.devl0rd.sysmon org.devl0rd.sysmon.panel org.devl0rd.sysmon.overlay
    org.devl0rd.procmon org.devl0rd.procmon.panel org.devl0rd.procmon.overlay
    org.devl0rd.routermon.system org.devl0rd.routermon.network org.devl0rd.routermon.wifi org.devl0rd.routermon.dns
    org.devl0rd.routermon.clients org.devl0rd.routermon.speedtest org.devl0rd.routermon.panel org.devl0rd.routermon.overlay
    org.devl0rd.logmon.journal
    org.devl0rd.portal org.devl0rd.portal.friends org.devl0rd.portal.launcher
    dev.devl0rd.screenrotate org.devl0rd.taskbar
)
COMMANDS=(sysmon-collect procmon-collect routermon-collect routermon-ctl routermon-config routermon-speedtest logmon-collect
    monitor-overlay linux-plasma-screen-rotate)
RUNTIME_DIRS=(Linux-System-Monitor Linux-Process-Mon Linux-Router-Monitor Linux-Log-Monitor Plasma-App-Portal Konveyor-Monitor-Overlay)

KEEP_KONTROL_PANEL=false
KONTROL_PANEL_ONLY=false
for argument in "$@"; do
    case "$argument" in
    --keep-kontrol-panel) KEEP_KONTROL_PANEL=true ;;
    --kontrol-panel-only) KONTROL_PANEL_ONLY=true ;;
    -h | --help)
        printf 'Usage: widgets/uninstall.sh [--keep-kontrol-panel | --kontrol-panel-only]\n\nRemoves the Konveyor widgets, the Kontrol Panel and their commands.\n\n  --keep-kontrol-panel  Leave the Kontrol Panel, its shortcuts and its commands installed\n  --kontrol-panel-only  Only the Kontrol Panel is installed, without the widgets: remove it and give Meta and Alt+F1 back to the Application Launcher\n'
        exit 0
        ;;
    *) die "unknown option: $argument" ;;
    esac
done
if $KEEP_KONTROL_PANEL && $KONTROL_PANEL_ONLY; then
    die "--keep-kontrol-panel and --kontrol-panel-only contradict each other; choose one"
fi

[[ $EUID -ne 0 ]] || die "run the widget uninstaller as your normal user"

remove_router_collector() {
    [[ -f $CONFIG_HOME/Linux-Router-Monitor/config.json ]] || return 0
    router_login || return 0
    ssh -o BatchMode=yes -o ConnectTimeout=6 -i "$ROUTER_KEY" "$ROUTER_USER@$ROUTER_HOST" "rm -f $ROUTER_SCRIPT" 2>/dev/null \
        && say "Removed the Router Monitor collector from $ROUTER_HOST" || true
}

stop_collector_service() {
    say "Stopping $SERVICE"
    systemctl --user disable --now "$SERVICE" >/dev/null 2>&1 || true
    rm -f "$USER_UNITS/$SERVICE"
    systemctl --user daemon-reload
}

remove_empty_directories() {
    local item
    for item in "$(dirname "$WIDGETS_RUNTIME_DIR")" "$(dirname "$LAUNCHER_SET_UP")" "$BIN_DIR" "${XDG_DATA_HOME:-$HOME/.local/share}/applications" "${XDG_DATA_HOME:-$HOME/.local/share}/plasma/plasmoids" "${XDG_DATA_HOME:-$HOME/.local/share}/plasma"; do
        [[ -d $item ]] && rmdir --ignore-fail-on-non-empty "$item"
    done
    return 0
}

remove_kontrol_panel_alone() {
    [[ ! -L $BIN_DIR/sysmon-collect ]] || die "the Konveyor widgets are installed too; run widgets/uninstall.sh without --kontrol-panel-only"
    stop_collector_service
    say "Removing the Kontrol Panel and giving Meta and Alt+F1 back to the Application Launcher"
    remove_kontrol_panel
    if [[ -e $LAUNCHER_SET_UP ]]; then
        say "Restoring the application launcher in the panel"
        systemctl --user stop "$PLASMA_SERVICE" 2>/dev/null || true
        trap start_plasma EXIT
        python3 "$WIDGETS_DIR/service/panel-launcher" uninstall "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
        rm -f "$LAUNCHER_SET_UP"
        trap - EXIT
        start_plasma
    fi
    kpackagetool6 -t Plasma/Applet -r org.devl0rd.portal.launcher >/dev/null 2>&1 && say "  removed org.devl0rd.portal.launcher" || true
    rm -rf "$WIDGETS_RUNTIME_DIR"
    remove_empty_directories
    say "The Kontrol Panel config in ~/.config (Steam credentials) was kept"
}

main() {
    if $KONTROL_PANEL_ONLY; then
        remove_kontrol_panel_alone
        return
    fi
    stop_collector_service

    remove_router_collector
    remove_games_shortcut
    $KEEP_KONTROL_PANEL || remove_kontrol_panel

    say "Removing widget commands and snapshots"
    local item
    for item in "${COMMANDS[@]}"; do
        rm -f "$BIN_DIR/$item"
    done
    for item in "${RUNTIME_DIRS[@]}"; do
        rm -rf "${XDG_RUNTIME_DIR:-/tmp}/$item"
    done
    rm -f "$PLASMA_OVERRIDE_DIR/konveyor-widgets.conf" "$CONFIG_HOME/environment.d/konveyor-widgets.conf"
    [[ -d $PLASMA_OVERRIDE_DIR ]] && rmdir --ignore-fail-on-non-empty "$PLASMA_OVERRIDE_DIR"

    say "Restoring the application launcher and removing the widgets"
    systemctl --user stop "$PLASMA_SERVICE" 2>/dev/null || true
    trap start_plasma EXIT
    python3 "$WIDGETS_DIR/service/overlay-hosts" uninstall "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
    $KEEP_KONTROL_PANEL || python3 "$WIDGETS_DIR/service/panel-launcher" uninstall "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
    $KEEP_KONTROL_PANEL || rm -f "$LAUNCHER_SET_UP"
    python3 "$WIDGETS_DIR/service/panel-taskbar" uninstall "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" "$CONFIG_HOME/konveyor/taskbarrc"
    rm -f "$TASKBAR_SET_UP"
    "$WIDGETS_DIR/desktop-hider/desktop-containment" uninstall
    for item in "${PLASMOIDS[@]}"; do
        $KEEP_KONTROL_PANEL && [[ $item == org.devl0rd.portal.launcher ]] && continue
        kpackagetool6 -t Plasma/Applet -r "$item" >/dev/null 2>&1 && say "  removed $item" || true
    done
    trap - EXIT
    start_plasma 2>/dev/null || true

    rm -rf "$WIDGETS_RUNTIME_DIR"
    systemctl --user unset-environment QML_XHR_ALLOW_FILE_READ
    remove_empty_directories
    say "Widget configs in ~/.config (router and Steam credentials) were kept"
}

main
