#!/usr/bin/env bash

BIN_DIR="$HOME/.local/bin"
CONFIG_HOME="${XDG_CONFIG_HOME:-$HOME/.config}"
USER_UNITS="$CONFIG_HOME/systemd/user"
SHARED_DIR="$WIDGETS_DIR/shared/common"
PLASMA_SERVICE="plasma-plasmashell.service"
PLASMA_OVERRIDE_DIR="$USER_UNITS/$PLASMA_SERVICE.d"
SERVICE="konveyor-widgets.service"
LEGACY_NAMES=(linux-system-monitor linux-process-mon linux-router-monitor linux-log-monitor linux-plasma-portals)
LEGACY_SERVICES=(linux-system-monitor.service linux-process-mon.service linux-router-monitor.service linux-log-monitor.service portal-friends.service)
GAMES_DESKTOP_ID="org.devl0rd.portal.launcher.games.desktop"
LAUNCHER_SET_UP="${XDG_STATE_HOME:-$HOME/.local/state}/konveyor/launcher-set-up"
TASKBAR_SET_UP="${XDG_STATE_HOME:-$HOME/.local/state}/konveyor/taskbar-set-up"
KONTROL_PANEL_DIR="$WIDGETS_DIR/portals/kontrol-panel"
KONTROL_PANEL_UNIT="konveyor-kontrol-panel.service"
KONTROL_PANEL_BUS="org.devl0rd.KontrolPanel"
KONTROL_PANEL_DBUS_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/dbus-1/services"
KONTROL_PANEL_CONFIG="$CONFIG_HOME/konveyor/kontrolpanelrc"
KONTROL_PANEL_DESKTOP="${XDG_DATA_HOME:-$HOME/.local/share}/applications/$KONTROL_PANEL_BUS.desktop"
KONTROL_PANEL_PROGRAM_DESKTOP="${XDG_DATA_HOME:-$HOME/.local/share}/applications/konveyor-kontrol-panel.desktop"
PLASMA_LAUNCHER_ACTION=(plasmashell "activate application launcher" plasmashell "Activate Application Launcher")
KONTROL_PANEL_KEYS=(16777250 150994992)
KONTROL_PANEL_COMMANDS=(portals/bin/portal-launcher portals/bin/portal-games portals/bin/portal-packages portals/bin/portal-friends)
LAUNCHER_KEYS_STATE="${XDG_STATE_HOME:-$HOME/.local/state}/konveyor/launcher-keys"
GAMES_ACTION=("$GAMES_DESKTOP_ID" _launch "Kontrol Panel: Games" "Kontrol Panel: Games")
GRID_VIEW_ACTION=(kwin "Grid View" KWin "Toggle Grid View")
GAMES_KEYS_STATE="${XDG_STATE_HOME:-$HOME/.local/state}/konveyor/games-keys"
META_G=268435527

link_command() {
    chmod +x "$WIDGETS_DIR/$1"
    ln -sfn "$WIDGETS_DIR/$1" "$BIN_DIR/$(basename "$1")"
}

seed_config() {
    local directory="$CONFIG_HOME/$2"
    mkdir -p "$directory"
    [[ -f $directory/config.json ]] && return 0
    cp "$WIDGETS_DIR/$1/config.example.json" "$directory/config.json"
    say "Created $directory/config.json${3:+ — $3}"
}

read_router_config() {
    python3 -c "import json,sys; print(json.load(open(sys.argv[1])).get(sys.argv[2], sys.argv[3]))" \
        "$CONFIG_HOME/Linux-Router-Monitor/config.json" "$1" "${2:-}"
}

router_login() {
    ROUTER_HOST=$(read_router_config host)
    ROUTER_USER=$(read_router_config user)
    ROUTER_KEY=$(read_router_config ssh_key)
    ROUTER_KEY="${ROUTER_KEY/#\~/$HOME}"
    ROUTER_SCRIPT=$(read_router_config remote_script /jffs/lrm-collect.sh)
    [[ -n $ROUTER_HOST && -n $ROUTER_KEY ]]
}

push_router_collector() {
    router_login || return 0
    local host=$ROUTER_HOST user=$ROUTER_USER key=$ROUTER_KEY remote=$ROUTER_SCRIPT
    say "Pushing the Router Monitor collector to $user@$host:$remote"
    if ! ssh -o BatchMode=yes -o ConnectTimeout=8 -o StrictHostKeyChecking=accept-new -i "$key" "$user@$host" \
        "cat > $remote && chmod +x $remote" <"$WIDGETS_DIR/router-monitor/router/collect.sh"; then
        say "Could not reach the router; fix SSH in $CONFIG_HOME/Linux-Router-Monitor/config.json and run the installer again"
    fi
}

configure_file_access() {
    say "Letting Plasma widgets read their collector snapshots"
    [[ ! -L $PLASMA_OVERRIDE_DIR/konveyor-widgets.conf ]] || die "refusing to overwrite symbolic link $PLASMA_OVERRIDE_DIR/konveyor-widgets.conf"
    mkdir -p "$PLASMA_OVERRIDE_DIR" "$CONFIG_HOME/environment.d"
    printf '[Service]\nEnvironment=QML_XHR_ALLOW_FILE_READ=1\n' >"$PLASMA_OVERRIDE_DIR/konveyor-widgets.conf"
    printf 'QML_XHR_ALLOW_FILE_READ=1\n' >"$CONFIG_HOME/environment.d/konveyor-widgets.conf"
    local name
    for name in "${LEGACY_NAMES[@]}"; do
        rm -f "$PLASMA_OVERRIDE_DIR/$name.conf" "$CONFIG_HOME/environment.d/$name.conf" "$CONFIG_HOME/plasma-workspace/env/$name.sh"
    done
    systemctl --user set-environment QML_XHR_ALLOW_FILE_READ=1
}

install_collector_service() {
    say "Installing $SERVICE (${*:-every widget collector} in one process)"
    local unit
    for unit in "${LEGACY_SERVICES[@]}"; do
        if [[ -f $USER_UNITS/$unit ]]; then
            systemctl --user disable --now "$unit" >/dev/null 2>&1 || true
            rm -f "$USER_UNITS/$unit"
        fi
    done
    local affinity
    affinity=$(python3 -S "$WIDGETS_DIR/service/konveyor-widgets-ecores" 2>/dev/null || true)
    mkdir -p "$USER_UNITS"
    cat >"$USER_UNITS/$SERVICE" <<EOF
[Unit]
Description=Konveyor widget collectors
After=graphical-session.target

[Service]
Type=simple
ExecStart=/usr/bin/python3 $WIDGETS_DIR/service/konveyor-widgets${*:+ $*}
Restart=always
RestartSec=3
Nice=19
${affinity:+CPUAffinity=$affinity}

[Install]
WantedBy=default.target
EOF
    systemctl --user daemon-reload
    systemctl --user enable "$SERVICE" >/dev/null 2>&1
    systemctl --user restart "$SERVICE"
}

stage_lib_into() {
    local lib="$1"
    shift
    rm -rf "${lib:?}"
    mkdir -p "$lib"
    cp "$SHARED_DIR/"*.qml "$SHARED_DIR/"*.js "$lib/"
    cp "$WIDGETS_DIR/shared/"*.qml "$lib/"
    local extra
    for extra in "$@"; do
        cp -r "$extra/." "$lib/"
    done
}

stage_lib() {
    local plasmoid="$1"
    shift
    stage_lib_into "$plasmoid/contents/ui/lib" "$@"
}

stage_kontrol_panel() {
    cp -r "$WIDGETS_DIR/portals/shared/launcher/." "$KONTROL_PANEL_DIR/"
    stage_lib_into "$KONTROL_PANEL_DIR/lib" "$WIDGETS_DIR/portals/shared/lib"
}

install_kontrol_panel_service() {
    local binary
    binary=$(PATH="$HOME/.local/bin:$PATH" command -v konveyor-kontrol-panel) \
        || die "konveyor-kontrol-panel is missing; install Konveyor with ./install.sh first"
    say "Installing the Kontrol Panel service"
    stage_kontrol_panel
    mkdir -p "$USER_UNITS" "$KONTROL_PANEL_DBUS_DIR"
    cat >"$USER_UNITS/$KONTROL_PANEL_UNIT" <<EOF
[Unit]
Description=Konveyor Kontrol Panel
PartOf=graphical-session.target
After=graphical-session.target

[Service]
Type=dbus
BusName=$KONTROL_PANEL_BUS
ExecStart=$binary $KONTROL_PANEL_DIR
Environment=QML_XHR_ALLOW_FILE_READ=1
Restart=on-failure
RestartSec=2

[Install]
WantedBy=graphical-session.target
EOF
    cat >"$KONTROL_PANEL_DBUS_DIR/$KONTROL_PANEL_BUS.service" <<EOF
[D-BUS Service]
Name=$KONTROL_PANEL_BUS
Exec=$binary $KONTROL_PANEL_DIR
SystemdService=$KONTROL_PANEL_UNIT
EOF
    mkdir -p "$(dirname "$KONTROL_PANEL_DESKTOP")"
    cat >"$KONTROL_PANEL_DESKTOP" <<EOF
[Desktop Entry]
Type=Application
Name=Kontrol Panel
Comment=Apps, games, files, friends and system actions
Exec=$BIN_DIR/portal-launcher toggle
Icon=start-here-kde-plasma-symbolic
NoDisplay=true
StartupNotify=false
EOF
    cat >"$KONTROL_PANEL_PROGRAM_DESKTOP" <<EOF
[Desktop Entry]
Type=Application
Name=Kontrol Panel service
Comment=Lets the Kontrol Panel list open windows in its search
Exec=$binary $KONTROL_PANEL_DIR
Icon=start-here-kde-plasma-symbolic
NoDisplay=true
X-KDE-Wayland-Interfaces=org_kde_plasma_window_management
EOF
    kbuildsycoca6 >/dev/null 2>&1 || true
    busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus ReloadConfig >/dev/null
    systemctl --user daemon-reload
    systemctl --user enable "$KONTROL_PANEL_UNIT" >/dev/null 2>&1
    systemctl --user restart "$KONTROL_PANEL_UNIT"
}

remove_kontrol_panel_service() {
    systemctl --user disable --now "$KONTROL_PANEL_UNIT" >/dev/null 2>&1 || true
    rm -f "${USER_UNITS:?}/${KONTROL_PANEL_UNIT:?}" "${KONTROL_PANEL_DBUS_DIR:?}/${KONTROL_PANEL_BUS:?}.service" "${KONTROL_PANEL_DESKTOP:?}" \
        "${KONTROL_PANEL_PROGRAM_DESKTOP:?}"
    rmdir --ignore-fail-on-non-empty "$KONTROL_PANEL_DBUS_DIR" "$(dirname "$KONTROL_PANEL_DBUS_DIR")" 2>/dev/null || true
    kbuildsycoca6 >/dev/null 2>&1 || true
    busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus ReloadConfig >/dev/null 2>&1 || true
    systemctl --user daemon-reload
}

prepare_kontrol_panel() {
    local command_path
    mkdir -p "$BIN_DIR"
    for command_path in "${KONTROL_PANEL_COMMANDS[@]}"; do
        link_command "$command_path"
    done
    seed_config portals "Plasma-App-Portal" "paste your free Steam Web API key there (https://steamcommunity.com/dev/apikey)"
    chmod 0600 "$CONFIG_HOME/Plasma-App-Portal/config.json"
}

kglobalaccel() {
    busctl --user call org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel "$@"
}

release_foreign_keys() {
    local state="$1" taken="$2" reply codes kept=() code
    shift 2
    reply=$(kglobalaccel shortcut as 4 "$@")
    mkdir -p "$(dirname "$state")"
    printf '%s\n' "$reply" >"$state"
    read -r -a codes <<<"${reply#ai }"
    for code in "${codes[@]:1}"; do
        [[ " $taken " == *" $code "* ]] || kept+=("$code")
    done
    kglobalaccel setForeignShortcut asai 4 "$@" "${#kept[@]}" "${kept[@]}" >/dev/null
}

give_back_foreign_keys() {
    local state="$1" codes
    shift
    [[ -f $state ]] || return 0
    read -r -a codes <<<"$(sed 's/^ai //' "$state")"
    kglobalaccel setForeignShortcut asai 4 "$@" "${codes[@]}" >/dev/null 2>&1 || true
    rm -f "${state:?}"
}

take_launcher_keys() {
    [[ -e $LAUNCHER_KEYS_STATE ]] && return 0
    release_foreign_keys "$LAUNCHER_KEYS_STATE" "${KONTROL_PANEL_KEYS[*]}" "${PLASMA_LAUNCHER_ACTION[@]}"
    say "Meta and Alt+F1 open the Kontrol Panel"
}

restore_launcher_keys() {
    kglobalaccel unregister ss konveyor-kontrol-panel toggle >/dev/null 2>&1 || true
    give_back_foreign_keys "$LAUNCHER_KEYS_STATE" "${PLASMA_LAUNCHER_ACTION[@]}"
}

install_kontrol_panel() {
    python3 "$WIDGETS_DIR/service/panel-launcher" migrate "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" "$KONTROL_PANEL_CONFIG"
    take_launcher_keys
    install_kontrol_panel_service
}

remove_kontrol_panel() {
    remove_kontrol_panel_service
    restore_launcher_keys
    local command_path
    for command_path in "${KONTROL_PANEL_COMMANDS[@]}"; do
        rm -f "$BIN_DIR/$(basename "$command_path")"
    done
}

install_plasmoid() {
    local id
    id=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['KPlugin']['Id'])" "$1/metadata.json")
    local installed="${XDG_DATA_HOME:-$HOME/.local/share}/plasma/plasmoids/$id"
    if [[ $id == *.overlay && ${RESTART_PLASMA:-true} == false && -d $installed ]]; then
        cp -r "$1/." "$installed/"
        say "  updated $id in place"
    elif kpackagetool6 -t Plasma/Applet -u "$1" >/dev/null 2>&1; then
        say "  upgraded $id"
    else
        kpackagetool6 -t Plasma/Applet -i "$1" >/dev/null
        say "  installed $id"
    fi
}

copy_panel_ui() {
    local source="$1" target="$2"
    shift 2
    mkdir -p "$target/contents/ui" "$target/contents/config"
    cp "$source/contents/ui/"*.qml "$target/contents/ui/"
    local name
    for name in "$@"; do
        cp -r "$source/contents/ui/$name" "$target/contents/ui/"
    done
    cp "$source/contents/config/main.xml" "$source/contents/config/config.qml" "$target/contents/config/"
}

install_kontrol_panel_plasmoid() {
    local plasmoid="$WIDGETS_DIR/portals/plasmoids/org.devl0rd.portal.launcher"
    find "$plasmoid/contents/ui" -mindepth 1 -maxdepth 1 ! -name main.qml ! -name configButton.qml -exec rm -rf {} +
    install_plasmoid "$plasmoid"
}

remove_kontrol_panel_plasmoid() {
    kpackagetool6 -t Plasma/Applet -r org.devl0rd.portal.launcher >/dev/null 2>&1 && say "  removed org.devl0rd.portal.launcher" || true
}

install_plasmoids() {
    say "Installing the widgets"
    local root="$WIDGETS_DIR" plasmoid
    for plasmoid in "$root"/system-monitor/plasmoids/org.devl0rd.sysmon*; do
        [[ $plasmoid == */org.devl0rd.sysmon.panel ]] || copy_panel_ui "$root/system-monitor/plasmoids/org.devl0rd.sysmon.panel" "$plasmoid"
        stage_lib "$plasmoid"
        install_plasmoid "$plasmoid"
    done
    for plasmoid in "$root"/process-monitor/plasmoids/org.devl0rd.procmon*; do
        [[ $plasmoid == */org.devl0rd.procmon.panel ]] || copy_panel_ui "$root/process-monitor/plasmoids/org.devl0rd.procmon.panel" "$plasmoid" proc.worker.mjs
        stage_lib "$plasmoid"
        install_plasmoid "$plasmoid"
    done
    for plasmoid in "$root"/router-monitor/plasmoids/org.devl0rd.routermon.*; do
        if [[ $plasmoid != */org.devl0rd.routermon.panel ]]; then
            rm -rf "$plasmoid/contents/ui/tabs"
            copy_panel_ui "$root/router-monitor/plasmoids/org.devl0rd.routermon.panel" "$plasmoid" tabs
        fi
        stage_lib "$plasmoid" "$root/router-monitor/shared/lib"
        install_plasmoid "$plasmoid"
    done
    for plasmoid in "$root"/system-log/plasmoids/org.devl0rd.logmon.*; do
        stage_lib "$plasmoid" "$root/system-log/shared/lib"
        install_plasmoid "$plasmoid"
    done
    for plasmoid in "$root"/portals/plasmoids/org.devl0rd.portal*; do
        case "$(basename "$plasmoid")" in
        org.devl0rd.portal)
            stage_lib "$plasmoid" "$root/portals/shared/lib"
            rm -rf "$plasmoid/contents/ui/pages" "$plasmoid/contents/ui/search" "$plasmoid/contents/ui/shortcuts" "$plasmoid/contents/ui/settings"
            cp -r "$root/portals/shared/launcher/." "$plasmoid/contents/ui/"
            ;;
        org.devl0rd.portal.launcher)
            if $KONTROL_PANEL; then
                install_kontrol_panel_plasmoid
            else
                remove_kontrol_panel_plasmoid
            fi
            continue
            ;;
        *)
            stage_lib "$plasmoid" "$root/portals/shared/lib"
            ;;
        esac
        install_plasmoid "$plasmoid"
    done
    install_plasmoid "$root/screen-rotate/plasmoid"
    install_plasmoid "$root/taskbar/plasmoids/org.devl0rd.taskbar"
}

install_games_shortcut() {
    local apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
    mkdir -p "$apps"
    cat >"$apps/$GAMES_DESKTOP_ID" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Kontrol Panel: Games
Comment=Open the Kontrol Panel on its Games page
Exec=$BIN_DIR/portal-launcher games
Icon=input-gamepad-symbolic
NoDisplay=true
StartupNotify=false
X-KDE-Shortcuts=Meta+G
DESKTOP
    kbuildsycoca6 >/dev/null 2>&1 || true
    kglobalaccel doRegister as 4 "${GAMES_ACTION[@]}" >/dev/null
    [[ -e $GAMES_KEYS_STATE ]] && return 0
    release_foreign_keys "$GAMES_KEYS_STATE" "$META_G" "${GRID_VIEW_ACTION[@]}"
    kglobalaccel setShortcut asaiu 4 "${GAMES_ACTION[@]}" 1 "$META_G" 2 >/dev/null
    say "Meta+G opens the Kontrol Panel on Games"
}

remove_games_shortcut() {
    kglobalaccel unregister ss "$GAMES_DESKTOP_ID" _launch >/dev/null 2>&1 || true
    give_back_foreign_keys "$GAMES_KEYS_STATE" "${GRID_VIEW_ACTION[@]}"
    rm -f "${XDG_DATA_HOME:-$HOME/.local/share}/applications/$GAMES_DESKTOP_ID"
    kbuildsycoca6 >/dev/null 2>&1 || true
}

remove_keyboard_toggle() {
    if kpackagetool6 -t Plasma/Applet -r dev.devl0rd.keyboardtoggle >/dev/null 2>&1; then
        say "Removed the Keyboard Toggle widget; it now lives in KBoard"
    fi
    rm -f "$BIN_DIR/linux-plasma-keyboard-toggle"
    rm -rf "${XDG_STATE_HOME:-$HOME/.local/state}/linux-plasma-keyboard-toggle"
}

start_plasma() {
    systemctl --user reset-failed "$PLASMA_SERVICE" 2>/dev/null || true
    systemctl --user start "$PLASMA_SERVICE"
}

take_over_launcher_and_restart() {
    say "Restarting Plasma"
    systemctl --user stop "$PLASMA_SERVICE"
    trap start_plasma EXIT
    python3 "$WIDGETS_DIR/service/overlay-hosts" install "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
    if ! $KONTROL_PANEL; then
        python3 "$WIDGETS_DIR/service/panel-launcher" uninstall "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
        rm -f "$LAUNCHER_SET_UP"
    elif [[ ! -e $LAUNCHER_SET_UP ]]; then
        python3 "$WIDGETS_DIR/service/panel-launcher" install "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
        mkdir -p "$(dirname "$LAUNCHER_SET_UP")"
        touch "$LAUNCHER_SET_UP"
        kwriteconfig6 --file "$KONTROL_PANEL_CONFIG" --group General --key openPageOnStart shortcuts
        systemctl --user restart "$KONTROL_PANEL_UNIT"
    fi
    if [[ ! -e $TASKBAR_SET_UP ]]; then
        python3 "$WIDGETS_DIR/service/panel-taskbar" install "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc"
        mkdir -p "$(dirname "$TASKBAR_SET_UP")"
        touch "$TASKBAR_SET_UP"
    fi
    python3 "$WIDGETS_DIR/service/panel-taskbar" settings "$CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" "$CONFIG_HOME/konveyor/taskbarrc"
    trap - EXIT
    start_plasma
}
