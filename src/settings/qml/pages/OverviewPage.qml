pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import "../components"
import "../previews"
import "../sections"
import "../catalog/BindKeys.js" as BindKeys
import org.kde.konveyor.settings

SettingsPage {
    id: page

    readonly property var overview: SettingsStore.values["overview"]
    readonly property var minimap: SettingsStore.values["minimap"]
    readonly property var zoomValues: SettingsStore.values["zoom"]
    readonly property var liveStatus: SettingsStore.live.overview
    readonly property var peek: SettingsStore.values["experiments/peek-desktop"]
    readonly property var output: SettingsStore.live.outputs.length > 0 ? SettingsStore.live.outputs[0].logical : null
    readonly property string modKey: SettingsStore.values["input/mod-key"]
    readonly property var binds: SettingsStore.revision >= 0 ? (SettingsStore.node("binds").children || []) : []
    readonly property var overviewBinds: binds.filter(bind => bind.children && bind.children.length > 0 && bind.children[0].name === "toggle-overview")
    readonly property var conflicts: BindKeys.conflicts(binds.map(bind => bind.name), modKey)
    property string emphasis: ""
    property string triedPreset: ""

    function fraction(value) {
        return Math.round(value * 100) / 100;
    }

    title: "Overview"
    preview: page.output !== null ? overviewDemo : null
    Component.onCompleted: SettingsStore.live.refresh()

    Component {
        id: overviewDemo
        OverviewDemo {
            output: page.output
            dim: page.overview["backdrop-dim"]
            indicators: page.overview["offscreen-indicators"] === true
            active: page.overview.enabled === true
            minimapShown: page.emphasis === "minimap"
            minimapSize: page.minimap.size
            minimapOutlines: page.minimap.windows === "outlines"
            effects: page.triedPreset.length > 0 ? SettingsStore.values["overview-effects"].presets[page.triedPreset] : SettingsStore.values["overview-effects"]
        }
    }

    CardHeader {
        title: "Overview"
    }

    Card {
        Kirigami.InlineMessage {
            objectName: "noOpenGLStatus"
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing
            visible: SettingsStore.live.running && page.liveStatus.opengl === false
            type: Kirigami.MessageType.Warning
            text: "KWin is drawing without OpenGL right now, so the overview and the minimap can't show. They come back once KWin draws with OpenGL again."
        }

        Kirigami.InlineMessage {
            objectName: "kdeOverviewStatus"
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing
            visible: SettingsStore.live.running && page.liveStatus.kde_overview === false
            type: Kirigami.MessageType.Information
            text: "KDE's Overview effect is turned off, so only Konveyor's own ways open the overview: its shortcut, pinches, taps, Meta+Ctrl scrolling and the minimap. Turn Overview back on in KDE's Desktop Effects settings to bring back the screen edge, hot corners and Plasma's Overview button."
        }

        SwitchRow {
            label: "Zoom out to every workspace"
            description: "Konveyor's overview zooms the whole desktop out so every window of every workspace shows at once over one wallpaper. Keep zooming out, pan around or use the arrow keys, and click, drag and drop live windows. It takes every way KDE opens its Overview: the shortcut, the screen edge, hot corners, taps and pinches. Meta+G still opens KDE's grid with search."
            iconName: "view-app-grid"
            resetPaths: ["overview/on", "overview/off"]
            isOn: page.overview.enabled === true
            onSwitched: on => SettingsStore.setToggle("overview", on)
        }

        SliderRow {
            label: "Dim the background"
            description: "How dark the wallpaper gets behind the windows."
            resetPaths: ["overview/backdrop-dim"]
            enabled: page.overview.enabled === true
            from: 0
            to: 100
            stepSize: 5
            unit: "%"
            lowLabel: "Clear"
            highLabel: "Dark"
            value: page.overview["backdrop-dim"] * 100
            onEdited: value => SettingsStore.setValue("overview/backdrop-dim", [page.fraction(value / 100)])
        }

        SwitchRow {
            label: "Point to windows off the screen"
            description: "Small arrows at the edges of the screen show where windows continue past it."
            iconName: "go-next-view"
            resetPaths: ["overview/offscreen-indicators"]
            enabled: page.overview.enabled === true
            isOn: page.overview["offscreen-indicators"] === true
            onSwitched: on => SettingsStore.setValue("overview/offscreen-indicators", [on])
        }
    }

    LaterSection {
        enabled: page.overview.enabled === true
        sourceComponent: OverviewEffectsSection {
            onPresetTried: (name, on) => page.triedPreset = on ? name : ""
        }
    }

    CardHeader {
        title: "Zoom"
    }

    Card {
        Kirigami.InlineMessage {
            objectName: "kdeZoomStatus"
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing
            visible: SettingsStore.live.running && page.liveStatus.kde_zoom === false
            type: Kirigami.MessageType.Warning
            text: "KDE's Zoom effect isn't available, so zooming in stops at the workspace. Turn on Zoom in KDE's Desktop Effects settings to magnify past it."
        }

        SwitchRow {
            label: "Magnify past the workspace"
            description: "Keep zooming in with Meta+Ctrl and the wheel, a two-finger scroll or a pinch, and KDE's Zoom magnifies the screen in its own steps, following the pointer. Zooming back out carries on into the overview without a stop. Off, the zoom stops at the workspace."
            iconName: "zoom-in"
            resetPaths: ["zoom/magnifier"]
            enabled: page.overview.enabled === true
            isOn: page.zoomValues.magnifier === true
            onSwitched: on => SettingsStore.setValue("zoom/magnifier", [on])
        }

        SliderRow {
            label: "Touchpad zoom speed"
            description: "How far Meta+Ctrl with a two-finger scroll zooms for each pixel your fingers move."
            resetPaths: ["zoom/touchpad-speed"]
            enabled: page.overview.enabled === true
            from: 0.0005
            to: 0.05
            stepSize: 0.0005
            decimals: 4
            lowLabel: "Slow"
            highLabel: "Fast"
            value: page.zoomValues["touchpad-speed"]
            onEdited: value => SettingsStore.setValue("zoom/touchpad-speed", [Math.round(value * 10000) / 10000])
        }
    }

    CardHeader {
        title: "Minimap"
    }

    Card {
        SwitchRow {
            label: "Show a minimap while holding Meta"
            description: "Hold Meta and a small map of your windows appears in the corner. It stays while you press other Meta shortcuts, so switching windows or workspaces updates it live, and each workspace names its shortcut. Click it to open the overview. A quick tap still opens the launcher."
            iconName: "view-preview"
            resetPaths: ["minimap/on", "minimap/off"]
            isOn: page.minimap.enabled === true
            onSwitched: on => SettingsStore.setToggle("minimap", on)
            onHoveredChanged: page.emphasis = hovered ? "minimap" : ""
        }

        SliderRow {
            label: "Hold before the minimap shows"
            description: "How long Meta has to be held. While the desktop peek in Experiments is on, it can't be longer than the peek delay, so the minimap always shows first."
            resetPaths: ["minimap/delay-ms"]
            enabled: page.minimap.enabled === true
            from: 0
            to: page.peek.enabled === true ? page.peek["delay-ms"] : 1500
            stepSize: 10
            unit: "ms"
            lowLabel: "Quick"
            highLabel: "Patient"
            value: page.minimap["delay-ms"]
            onEdited: value => SettingsStore.setValue("minimap/delay-ms", [Math.round(value)])
            onHoveredChanged: page.emphasis = hovered ? "minimap" : ""
        }

        SliderRow {
            label: "Minimap size"
            description: "How large the windows are in the minimap, as a share of their real size."
            resetPaths: ["minimap/size"]
            enabled: page.minimap.enabled === true
            from: 5
            to: 50
            stepSize: 1
            unit: "%"
            lowLabel: "Small"
            highLabel: "Large"
            value: page.minimap.size * 100
            onEdited: value => SettingsStore.setValue("minimap/size", [page.fraction(value / 100)])
            onHoveredChanged: page.emphasis = hovered ? "minimap" : ""
        }

        SliderRow {
            label: "Minimap width"
            description: "How wide the minimap may grow, as a share of the screen's width. Past this it shrinks the windows so every one still fits."
            resetPaths: ["minimap/max-width"]
            enabled: page.minimap.enabled === true
            from: 10
            to: 100
            stepSize: 1
            unit: "%"
            lowLabel: "Narrow"
            highLabel: "Wide"
            value: page.minimap["max-width"] * 100
            onEdited: value => SettingsStore.setValue("minimap/max-width", [page.fraction(value / 100)])
            onHoveredChanged: page.emphasis = hovered ? "minimap" : ""
        }

        SettingRow {
            label: "Workspaces in the minimap"
            description: "Only the current workspace of each screen, the current one with the ones above and below, or every workspace."
            iconName: "view-list-details"
            resetPaths: ["minimap/workspaces"]
            enabled: page.minimap.enabled === true
            onHoveredChanged: page.emphasis = hovered ? "minimap" : ""

            Segmented {
                currentValue: page.minimap.workspaces
                options: [
                    { value: "current", label: "Current" },
                    { value: "adjacent", label: "Nearby" },
                    { value: "all", label: "All" }
                ]
                onChosen: value => SettingsStore.setValue("minimap/workspaces", [value])
            }
        }

        SettingRow {
            label: "Windows in the minimap"
            description: "Live pictures of each window, or plain outlines that cost less on slower machines."
            iconName: "window"
            resetPaths: ["minimap/windows"]
            enabled: page.minimap.enabled === true
            onHoveredChanged: page.emphasis = hovered ? "minimap" : ""

            Segmented {
                currentValue: page.minimap.windows
                options: [
                    { value: "live", label: "Live" },
                    { value: "outlines", label: "Outlines" }
                ]
                onChosen: value => SettingsStore.setValue("minimap/windows", [value])
            }
        }

        SwitchRow {
            label: "Show the overview shortcut"
            description: "A line under the minimap names the shortcut that opens the overview, so it's easy to learn."
            iconName: "help-hint"
            resetPaths: ["minimap/shortcut-hint"]
            enabled: page.minimap.enabled === true
            isOn: page.minimap["shortcut-hint"] === true
            onSwitched: on => SettingsStore.setValue("minimap/shortcut-hint", [on])
            onHoveredChanged: page.emphasis = hovered ? "minimap" : ""
        }
    }

    CardHeader {
        title: "Shortcut"
    }

    Card {
        Repeater {
            model: page.overviewBinds

            ShortcutRow {
                required property var modelData
                bind: modelData
                modKey: page.modKey
                conflicting: page.conflicts[modelData.name] === true
                onEditRequested: editor.item.openFor(modelData)
                onRemoveRequested: SettingsStore.remove("binds/" + modelData.name)
            }
        }

        SettingRow {
            label: page.overviewBinds.length > 0 ? "Add another shortcut" : "Open or close the overview with a shortcut"
            description: page.overviewBinds.length > 0 ? "" : "No shortcut of its own opens the overview yet. The screen edge, hot corners and KDE's Overview action still open it."
            iconName: "list-add"

            QQC2.Button {
                text: "Add shortcut"
                icon.name: "list-add"
                enabled: editor.status === Loader.Ready
                onClicked: editor.item.openFor({ name: "", children: [{ name: "toggle-overview" }] })
            }
        }
    }

    LaterSection {
        id: editor
        sourceComponent: BindEditorDialog {
            modKey: page.modKey
            binds: page.binds
        }
    }
}
