#!/usr/bin/env bash
set -euo pipefail

INSTALL_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SOURCE_DIR="${KONVEYOR_SOURCE_DIR:-$INSTALL_DIR}"
INSTALL_SUPPORT="${KONVEYOR_INSTALL_SUPPORT:-$SOURCE_DIR/extras/packaging}"
source "$INSTALL_SUPPORT/common.sh"
source "$INSTALL_SUPPORT/updates.sh"

BUILD_DIR="${KONVEYOR_BUILD_DIR:-$SOURCE_DIR/build-release}"
SKIP_DEPS=false
SKIP_PULL=false
WIDGETS=true
KONTROL_PANEL=true
AUR=false
[[ ${KONVEYOR_AUR:-} == @(1|true|yes) ]] && AUR=true
MODE=install
OPTIONS_FILE="$KONVEYOR_OPTIONS_FILE"
WIDGETS_RUNTIME_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/konveyor/widgets"
UPDATE_PENDING="$HOME/.local/state/konveyor/update-pending"

usage() {
    cat <<EOF
Usage: ./install.sh [--skip-deps] [--no-pull] [--no-widgets] [--no-kontrol-panel] [--aur]

Builds and installs Konveyor, enables it in KWin, installs the Konveyor widgets and the Kontrol Panel
and keeps a git checkout updated: every system update pulls new commits and reinstalls, and KWin, Qt
or Plasma updates rebuild it. Run it again at any time to update; updates keep the options you chose.

  --skip-deps         Do not install build and widget dependencies with the system package manager
  --no-pull           Do not update the source checkout with git pull
  --no-widgets        Install the window manager and the Kontrol Panel but not the other Konveyor
                      widgets; removes those widgets if installed
  --no-kontrol-panel  Do not install the Kontrol Panel; removes it if installed and gives Meta back to
                      the Plasma Application Launcher. With --no-widgets, only the window manager is installed
  --aur               Installed by a package (also KONVEYOR_AUR=true); the package manager handles
                      updates, so no update hook is registered
EOF
}

parse_arguments() {
    for argument in "$@"; do
        case "$argument" in
        --skip-deps) SKIP_DEPS=true ;;
        --no-pull) SKIP_PULL=true ;;
        --no-widgets) WIDGETS=false ;;
        --no-kontrol-panel) KONTROL_PANEL=false ;;
        --aur) AUR=true ;;
        --system-update) MODE=system-update ;;
        --finish-update) MODE=finish-update ;;
        --login-update) MODE=login-update ;;
        --login-rebuild) MODE=login-rebuild ;;
        -h | --help) usage; exit 0 ;;
        *) die "unknown option: $argument" ;;
        esac
    done
}

update_checkout() {
    git -C "$SOURCE_DIR" rev-parse --git-dir >/dev/null 2>&1 || return 0
    if ! $SKIP_PULL && git -C "$SOURCE_DIR" rev-parse --abbrev-ref '@{upstream}' >/dev/null 2>&1; then
        say "Updating source checkout"
        git -C "$SOURCE_DIR" pull --ff-only
    fi
    git -C "$SOURCE_DIR" submodule update --init --recursive
}

install_dependencies() {
    $SKIP_DEPS && return
    say "Installing build dependencies"
    "$SOURCE_DIR/extras/packaging/dependencies.sh"
}

build() {
    say "Building (this takes a minute)"
    local system_paths=OFF
    [[ $KONVEYOR_PREFIX == /usr ]] && system_paths=ON
    as_owner "${KONVEYOR_BUILD_ENV[@]}" cmake -S "$SOURCE_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$KONVEYOR_PREFIX" \
        -DKDE_INSTALL_USE_QT_SYS_PATHS="$system_paths" -DKONVEYOR_BUILD_TESTS=OFF >/dev/null
    local clean=()
    [[ $(system_fingerprint) == "$(cat "$KONVEYOR_BUILT_FOR" 2>/dev/null)" ]] || clean=(--clean-first)
    as_owner "${KONVEYOR_BUILD_ENV[@]}" cmake --build "$BUILD_DIR" "${clean[@]}"
}

check_host_libraries() {
    ((${#KONVEYOR_BUILD_ENV[@]})) || return 0
    local missing
    missing=$({ find "$BUILD_DIR/bin" -type f \( -perm -u+x -o -name '*.so' \) -exec ldd {} + 2>/dev/null || true; } | awk '/not found/ { print $1 }' | sort -u | tr '\n' ' ')
    [[ -z $missing ]] || die "the build in $KONVEYOR_BUILD_BOX needs libraries this system doesn't have: ${missing}Update the system, reboot and run ./install.sh again"
}

reclaim_files() {
    local paths=("$BUILD_DIR") manifest existing=() path foreign
    if $KONVEYOR_ATOMIC; then
        paths+=("$KONVEYOR_STATE_DIR")
        for manifest in "$BUILD_DIR/install_manifest.txt" "$KONVEYOR_STATE_DIR/install_manifest.txt"; do
            [[ -r $manifest ]] && mapfile -t -O "${#paths[@]}" paths <"$manifest"
        done
    fi
    for path in "${paths[@]}"; do
        [[ -e $path || -L $path ]] && existing+=("$path")
    done
    ((${#existing[@]})) || return 0
    foreign=$(find "${existing[@]}" ! -user "$(id -u)" -print -quit)
    [[ -n $foreign ]] || return 0
    say "Taking back files an earlier install left owned by another user, like $foreign"
    run_root chown -R "$(id -u):$(id -g)" "${existing[@]}"
}

remove_stale_files() {
    local previous="$KONVEYOR_STATE_DIR/install_manifest.txt" current="$BUILD_DIR/install_manifest.txt" file
    [[ -f $previous ]] || return 0
    while IFS= read -r file; do
        [[ $file == "$KONVEYOR_PREFIX"/* && $file != *..* && ( -f $file || -L $file ) ]] || continue
        run_prefix rm -f "$file"
    done < <(comm -23 <(sort -u "$previous") <(sort -u "$current"))
}

install_files() {
    say "Installing to $KONVEYOR_PREFIX"
    run_prefix "${KONVEYOR_BUILD_ENV[@]}" cmake --install "$BUILD_DIR" >/dev/null
    remove_stale_files
    run_prefix install -Dm644 "$BUILD_DIR/install_manifest.txt" "$KONVEYOR_STATE_DIR/install_manifest.txt"
    KONVEYOR_PLUGIN_DIR=$(konveyor_plugin_dir)
}

install_versioned_plugin() {
    PLUGIN_ID="konveyor_effect_$(date +%s)"
    run_prefix install -Dm755 "$BUILD_DIR/bin/kwin/effects/plugins/konveyor_effect.so" "$KONVEYOR_PLUGIN_DIR/${PLUGIN_ID}.so"
    run_prefix rm -f "$KONVEYOR_PLUGIN_DIR/konveyor_effect.so"
    printf '%s\n' "$PLUGIN_ID" | run_prefix tee "$KONVEYOR_STATE_DIR/plugin-id" >/dev/null
    if $WIDGETS; then
        TELEMETRY_PLUGIN_ID="process_monitor_telemetry_$(date +%s)"
        run_prefix install -Dm755 "$BUILD_DIR/bin/kwin/effects/plugins/process_monitor_telemetry.so" "$KONVEYOR_PLUGIN_DIR/${TELEMETRY_PLUGIN_ID}.so"
        printf '%s\n' "$TELEMETRY_PLUGIN_ID" | run_prefix tee "$KONVEYOR_STATE_DIR/telemetry-plugin-id" >/dev/null
    fi
    run_prefix rm -f "$KONVEYOR_PLUGIN_DIR/process_monitor_telemetry.so"
}

remove_previous_plugin_files() {
    local file
    for file in "$KONVEYOR_PLUGIN_DIR"/konveyor_effect*.so; do
        [[ -e $file && $(basename "$file" .so) != "$PLUGIN_ID" ]] && run_prefix rm -f "$file"
    done
    for file in "$KONVEYOR_PLUGIN_DIR"/process_monitor_telemetry*.so; do
        [[ -e $file && $(basename "$file" .so) != "${TELEMETRY_PLUGIN_ID:-}" ]] && run_prefix rm -f "$file"
    done
    remove_misplaced_plugins
}

configure_kwin() {
    local previous
    for previous in $(konveyor_loaded_plugin_ids | sort -u); do
        [[ $previous == "$PLUGIN_ID" ]] || konveyor_disable_plugin_id "$previous"
    done
    say "Enabling Konveyor in KWin"
    disable_conflicting_scripts
    kwinrc_write Plugins konveyor_effectEnabled false
    kwinrc_write Plugins "${PLUGIN_ID}Enabled" true
    if $WIDGETS; then
        say "Enabling Process Monitor frame telemetry in KWin"
        for previous in $(process_monitor_telemetry_plugin_ids | sort -u); do
            [[ $previous == "$TELEMETRY_PLUGIN_ID" ]] || {
                kwinrc_delete Plugins "${previous}Enabled"
                kwin_dbus /Effects org.kde.kwin.Effects.unloadEffect "$previous"
            }
        done
        kwinrc_write Plugins process_monitor_telemetryEnabled false
        kwinrc_write Plugins "${TELEMETRY_PLUGIN_ID}Enabled" true
    else
        for previous in $(process_monitor_telemetry_plugin_ids | sort -u); do
            kwinrc_delete Plugins "${previous}Enabled"
            kwin_dbus /Effects org.kde.kwin.Effects.unloadEffect "$previous"
        done
    fi
    kwin_dbus /KWin org.kde.KWin.reconfigure
}

add_session_path() {
    local current
    current=$(systemctl --user show-environment | sed -n "s/^$1=//p")
    [[ ":$current:" == *":$2:"* ]] || systemctl --user set-environment "$1=$2${current:+:$current}"
}

configure_session_paths() {
    [[ $KONVEYOR_PREFIX != /usr ]] || return 0
    local plugins qml
    plugins="${KONVEYOR_PLUGIN_DIR%/kwin/effects/plugins}"
    qml=$(manifest_entry "$KONVEYOR_STATE_DIR/install_manifest.txt" '/org/kde/konveyor/settings/qmldir$')
    qml="${qml%/org/kde/konveyor/settings/qmldir}"
    say "Adding Konveyor to the session's Qt plugin and QML paths"
    mkdir -p "$(dirname "$KONVEYOR_SESSION_ENV")"
    printf 'QT_PLUGIN_PATH=%s${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}\nQML_IMPORT_PATH=%s${QML_IMPORT_PATH:+:$QML_IMPORT_PATH}\n' \
        "$plugins" "$qml" >"$KONVEYOR_SESSION_ENV"
    add_session_path QT_PLUGIN_PATH "$plugins"
    add_session_path QML_IMPORT_PATH "$qml"
}

effect_loaded() {
    [[ $(gdbus call --session --dest org.kde.KWin --object-path /Effects --method org.kde.kwin.Effects.isEffectLoaded "$1" 2>/dev/null) == *true* ]]
}

activate() {
    kwin_dbus /Effects org.kde.kwin.Effects.loadEffect "$PLUGIN_ID"
    $WIDGETS && kwin_dbus /Effects org.kde.kwin.Effects.loadEffect "$TELEMETRY_PLUGIN_ID"
    sleep 1
    if effect_loaded "$PLUGIN_ID"; then
        say "Konveyor is live now — no logout needed. Press Super+K for the shortcut cheatsheet."
    else
        say "Installed. Log out and back in to start it."
    fi
    if $WIDGETS && effect_loaded "$TELEMETRY_PLUGIN_ID"; then
        say "Process Monitor frame telemetry is live now"
    fi
}

install_option() {
    local value
    value=$(sed -n "s/^$2=//p" "$1")
    [[ -z $value || $value == @(true|false) ]] || die "$1 has an invalid $2 option: $value; run ./install.sh again to record your install options"
    printf '%s' "$value"
}

read_install_options() {
    local file="$1"
    [[ -f $file && -r $file ]] || die "the install options file $file is missing or unreadable; run ./install.sh again to record your install options"
    WIDGETS=$(install_option "$file" widgets)
    [[ -n $WIDGETS ]] || die "$file does not say whether the widgets are installed; run ./install.sh again to record your install options"
    KONTROL_PANEL=$(install_option "$file" kontrol-panel)
    if [[ -z $KONTROL_PANEL ]]; then
        KONTROL_PANEL=true
        printf 'kontrol-panel=%s\n' "$KONTROL_PANEL" >>"$file"
        say "Recorded kontrol-panel=$KONTROL_PANEL in $file"
    fi
}

widget_installer_options() {
    $KONTROL_PANEL || printf '%s\n' --no-kontrol-panel
}

finish_update() {
    KONVEYOR_PLUGIN_DIR=$(konveyor_plugin_dir)
    PLUGIN_ID=$(<"$KONVEYOR_STATE_DIR/plugin-id")
    read_install_options "$OPTIONS_FILE"
    if $WIDGETS; then
        TELEMETRY_PLUGIN_ID=$(<"$KONVEYOR_STATE_DIR/telemetry-plugin-id")
    fi
    configure_kwin
    configure_session_paths
    activate
    if $WIDGETS; then
        local options
        mapfile -t options < <(widget_installer_options)
        PATH="$KONVEYOR_PREFIX/bin:$PATH" "$SOURCE_DIR/widgets/install.sh" --no-restart "${options[@]}"
    else
        remove_widgets
        ! $KONTROL_PANEL || install_kontrol_panel_alone
    fi
    rm -f "$UPDATE_PENDING"
    notify_owner "Konveyor updated" "Konveyor $(git -C "$SOURCE_DIR" describe --always --tags 2>/dev/null) is installed. Restart Plasma or log out and back in to load the updated widgets."
}

system_update() {
    [[ $EUID -eq 0 && -n ${KONVEYOR_OWNER:-} ]] || die "--system-update runs from the system update hook"
    SYSTEM_UPDATE_ROOT=true
    local owner_state
    owner_state="$(getent passwd "$KONVEYOR_OWNER" | cut -d: -f6)/.local/state/konveyor"
    read_install_options "$owner_state/install-options"
    source_git submodule update --init --recursive --quiet
    build
    check_host_libraries
    install_files
    install_versioned_plugin
    record_fingerprint
    register_updates
    remove_previous_plugin_files
    if owner_session_running; then
        as_owner env KONVEYOR_SOURCE_DIR="$SOURCE_DIR" KONVEYOR_INSTALL_SUPPORT="$KONVEYOR_UPDATER_DIR" \
            "$KONVEYOR_UPDATER_DIR/install" --finish-update
    else
        as_owner mkdir -p "$owner_state"
        as_owner touch "$owner_state/update-pending"
        say "Konveyor was built; its session steps run at your next login"
    fi
}

remove_widgets() {
    [[ -d $WIDGETS_RUNTIME_DIR ]] || return 0
    if $KONTROL_PANEL; then
        widgets_installed || return 0
        say "Removing the Konveyor widgets because of --no-widgets"
        local widget_uninstaller="$WIDGETS_RUNTIME_DIR/uninstall.sh"
        [[ -x $widget_uninstaller ]] || widget_uninstaller="$SOURCE_DIR/widgets/uninstall.sh"
        "$widget_uninstaller" --keep-kontrol-panel
        return
    fi
    if ! widgets_installed; then
        say "Removing the Kontrol Panel because of --no-kontrol-panel"
        "$SOURCE_DIR/widgets/uninstall.sh" --kontrol-panel-only
        return
    fi
    say "Removing the Konveyor widgets and the Kontrol Panel because of --no-widgets and --no-kontrol-panel"
    local widget_uninstaller="$WIDGETS_RUNTIME_DIR/uninstall.sh"
    [[ -x $widget_uninstaller ]] || widget_uninstaller="$SOURCE_DIR/widgets/uninstall.sh"
    "$widget_uninstaller"
}

install_kontrol_panel_alone() {
    PATH="$KONVEYOR_PREFIX/bin:$PATH" "$SOURCE_DIR/widgets/install.sh" --kontrol-panel-only
}

main() {
    parse_arguments "$@"
    SYSTEM_UPDATE_ROOT=false
    case "$MODE" in
    system-update) system_update; return ;;
    finish-update) finish_update; return ;;
    login-update) login_update; return ;;
    login-rebuild) login_rebuild; return ;;
    esac
    [[ $EUID -ne 0 ]] || die "run install.sh as your normal user; it asks for sudo when needed"
    update_checkout
    install_dependencies
    reclaim_files
    build
    check_host_libraries
    install_files
    install_versioned_plugin
    record_fingerprint
    register_updates
    remove_previous_plugin_files
    configure_kwin
    configure_session_paths
    activate
    mkdir -p "$(dirname "$OPTIONS_FILE")"
    printf 'widgets=%s\nkontrol-panel=%s\nprefix=%s\n' "$WIDGETS" "$KONTROL_PANEL" "$KONVEYOR_PREFIX" >"$OPTIONS_FILE"
    if $WIDGETS; then
        local options
        mapfile -t options < <(widget_installer_options)
        PATH="$KONVEYOR_PREFIX/bin:$PATH" "$SOURCE_DIR/widgets/install.sh" "${options[@]}"
    else
        remove_widgets
        ! $KONTROL_PANEL || install_kontrol_panel_alone
    fi
    if $KONTROL_PANEL; then
        say "Settings: press Meta+K and open Settings in the Kontrol Panel, or open System Settings > Window Management > Konveyor"
    else
        say "Settings: open System Settings > Window Management > Konveyor"
    fi
    say "Config file: ~/.config/konveyor/config.kdl (created on first start)"
}

[[ ${BASH_SOURCE[0]} != "$0" ]] || main "$@"
