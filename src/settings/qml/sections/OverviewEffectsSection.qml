import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import "../components"
import org.kde.konveyor.settings

ColumnLayout {
    id: root

    readonly property string base: "overview-effects"
    readonly property var look: SettingsStore.values["overview-effects"]
    readonly property var presetLook: look.presets[look.preset]
    readonly property var blocks: ["backdrop", "vignette", "shadows", "depth", "hover", "selection", "edge-glow", "separators", "ambient", "cascade"]
    readonly property var presets: [
        { value: "none", title: "None", description: "The plain overview" },
        { value: "subtle", title: "Subtle", description: "A hint of softness" },
        { value: "default", title: "Default", description: "Calm and tasteful" },
        { value: "showy", title: "Showy", description: "Lively, with stars" }
    ]
    readonly property var effects: [
        { block: "backdrop", label: "Soften the wallpaper", icon: "preferences-desktop-wallpaper",
          description: "The wallpaper blurs and loses some color as you zoom out, a little more past the overview, so the windows stand out.",
          controls: [
              { kind: "slider", key: "blur", label: "Wallpaper blur", description: "How soft the wallpaper gets.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Sharp", high: "Soft" },
              { kind: "slider", key: "desaturate", label: "Wallpaper color", description: "How much color the wallpaper loses.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Full", high: "Grey" },
              { kind: "slider", key: "tint-strength", label: "Wallpaper tint", description: "How strongly the wallpaper is washed with the tint color.", from: 0, to: 100, step: 1, scale: 100, unit: "%", low: "None", high: "Strong" },
              { kind: "color", key: "tint", label: "Tint color", description: "A night blue, or your accent color." },
              { kind: "slider", key: "parallax", label: "Wallpaper drift", description: "When you pan, the wallpaper drifts a little the other way, so the windows float above it.", from: 0, to: 10, step: 0.5, decimals: 1, scale: 100, unit: "%", low: "Still", high: "Deep" }
          ] },
        { block: "vignette", label: "Darken the corners", icon: "draw-ellipse",
          description: "A soft vignette towards the edges of each screen draws the eye to the middle. Panels are never darkened.",
          controls: [
              { kind: "slider", key: "strength", label: "Vignette strength", description: "How dark the corners get.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Light", high: "Dark" },
              { kind: "slider", key: "radius", label: "Clear middle", description: "How far out from the middle the darkening starts.", from: 0, to: 1.5, step: 0.05, decimals: 2, scale: 1, low: "Small", high: "Large" },
              { kind: "slider", key: "softness", label: "Vignette softness", description: "How gradually it darkens.", from: 0.05, to: 1.5, step: 0.05, decimals: 2, scale: 1, low: "Sharp", high: "Soft" },
              { kind: "choice", key: "shape", label: "Vignette shape", description: "An oval that follows the screen, or an even band along every edge, which suits ultrawide screens.",
                options: [{ value: "ellipse", label: "Oval" }, { value: "edges", label: "Edges" }] },
              { kind: "color", key: "color", label: "Vignette color", description: "The color the corners fade to." },
              { kind: "switch", key: "over-windows", label: "Darken over the windows", description: "Cinematic: the vignette covers the windows too, still under the panels." }
          ] },
        { block: "shadows", label: "Window shadows", icon: "window",
          description: "Every window casts a soft shadow of the same size at any zoom, so small windows still read as lifted cards.",
          controls: [
              { kind: "slider", key: "strength", label: "Shadow strength", description: "How dark the shadows are.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Light", high: "Dark" },
              { kind: "slider", key: "radius", label: "Shadow size", description: "How far the shadow spreads.", from: 0, to: 128, step: 1, scale: 1, unit: "px", low: "Tight", high: "Wide" },
              { kind: "slider", key: "offset", label: "Shadow drop", description: "How far the shadow falls below the window. Negative values lift it above.", from: -64, to: 64, step: 1, scale: 1, unit: "px" }
          ] },
        { block: "depth", label: "Fade far rows", icon: "view-list-details",
          description: "Rows away from the middle of the view recede a little darker and greyer. The selected window always stays bright.",
          controls: [
              { kind: "slider", key: "fade", label: "Row darkening", description: "How much darker far rows get.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "None", high: "Dark" },
              { kind: "slider", key: "desaturate", label: "Row greying", description: "How much color far rows lose.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "None", high: "Grey" },
              { kind: "slider", key: "reach", label: "Rows kept bright", description: "How many rows around the middle of the view stay at full strength.", from: 0, to: 4, step: 0.1, decimals: 1, scale: 1, unit: "rows" }
          ] },
        { block: "hover", label: "Lift the window under the pointer", icon: "transform-scale",
          description: "The window under the pointer or the keyboard selection rises with a springy ease and glows. Its spring is on the Motion page.",
          controls: [
              { kind: "slider", key: "lift", label: "Lift", description: "How much larger the window grows.", from: 0, to: 10, step: 0.5, decimals: 1, scale: 100, unit: "%", low: "None", high: "High" },
              { kind: "slider", key: "glow", label: "Glow", description: "How bright the halo around it is.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "None", high: "Bright" },
              { kind: "slider", key: "glow-radius", label: "Glow size", description: "How far the halo reaches.", from: 0, to: 96, step: 1, scale: 1, unit: "px", low: "Tight", high: "Wide" },
              { kind: "color", key: "glow-color", label: "Glow color", description: "The color of the halo." },
              { kind: "switch", key: "pulse", label: "Breathe", description: "The halo slowly pulses. It keeps the screen repainting while a window is selected." }
          ] },
        { block: "selection", flag: "glide", label: "Glide the selection", icon: "go-next",
          description: "When the selection moves, its ring glides from the old window to the new one instead of jumping.", controls: [] },
        { block: "edge-glow", label: "Glow where windows continue", icon: "go-next-view",
          description: "A soft light along each edge of the screen past which more windows continue, stronger the more there is.",
          controls: [
              { kind: "slider", key: "strength", label: "Edge glow strength", description: "How bright the glow is.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Faint", high: "Bright" },
              { kind: "slider", key: "size", label: "Edge glow size", description: "How far the glow reaches into the screen.", from: 8, to: 256, step: 1, scale: 1, unit: "px", low: "Thin", high: "Wide" },
              { kind: "color", key: "color", label: "Edge glow color", description: "The color of the glow." }
          ] },
        { block: "separators", flag: "reveal", label: "Reveal the workspace lines", icon: "view-split-top-bottom",
          description: "While zooming out, the lines between workspaces draw outward from the middle and their names fade in.", controls: [] },
        { block: "ambient", label: "Floating stars", icon: "starred-symbolic",
          description: "A slow field of tiny stars or soft motes over the wallpaper. It keeps repainting the screen while the overview shows, and holds still on battery or with reduced motion.",
          controls: [
              { kind: "choice", key: "style", label: "Particles", description: "Twinkling stars, or soft motes drifting upward.",
                options: [{ value: "stars", label: "Stars" }, { value: "motes", label: "Motes" }] },
              { kind: "slider", key: "density", label: "How many", description: "How dense the field is.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Few", high: "Many" },
              { kind: "slider", key: "speed", label: "Drift speed", description: "How fast they move.", from: 0, to: 2, step: 0.1, decimals: 1, scale: 1, unit: "×", low: "Still", high: "Fast" },
              { kind: "slider", key: "size", label: "Particle size", description: "How large each one is.", from: 0.5, to: 6, step: 0.5, decimals: 1, scale: 1, unit: "px" },
              { kind: "slider", key: "twinkle", label: "Twinkle", description: "How much they flicker.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Steady", high: "Lively" },
              { kind: "slider", key: "opacity", label: "Particle brightness", description: "How visible they are.", from: 0, to: 100, step: 5, scale: 100, unit: "%", low: "Faint", high: "Bright" },
              { kind: "color", key: "color", label: "Particle color", description: "The color of the stars or motes." }
          ] }
    ]

    signal presetTried(string name, bool on)

    function blockPath(block) {
        return base + "/" + block;
    }

    function rest(block) {
        return (SettingsStore.node(blockPath(block)).children || []).filter(child => child.name !== "on" && child.name !== "off");
    }

    function tidy(block) {
        const path = blockPath(block);
        const children = SettingsStore.node(path).children || [];
        if (!SettingsStore.has(path) || rest(block).length > 0) {
            return;
        }
        const on = !children.some(child => child.name === "off");
        if (children.length === 0 || on === presetLook[block].enabled) {
            SettingsStore.remove(path);
        }
    }

    function setKey(block, key, args) {
        SettingsStore.setValue(blockPath(block) + "/" + key, args);
    }

    function resetKey(block, key) {
        SettingsStore.remove(blockPath(block) + "/" + key);
        tidy(block);
    }

    function setEnabled(effect, on) {
        if (effect.flag) {
            if (on === presetLook[effect.block][effect.flag]) {
                resetKey(effect.block, effect.flag);
            } else {
                setKey(effect.block, effect.flag, [on]);
            }
            return;
        }
        if (on === presetLook[effect.block].enabled && rest(effect.block).length === 0) {
            SettingsStore.remove(blockPath(effect.block));
        } else {
            SettingsStore.setToggle(blockPath(effect.block), on);
        }
    }

    function choosePreset(name) {
        for (const block of blocks) {
            while (SettingsStore.has(blockPath(block))) {
                if (!SettingsStore.remove(blockPath(block))) {
                    return;
                }
            }
        }
        SettingsStore.setValue(base + "/preset", [name]);
    }

    spacing: 0

    CardHeader {
        title: "Effects"
    }

    Card {
        QQC2.Label {
            text: "Looks that fade in as you zoom out, so the desktop itself never changes. Start from a preset, then fine-tune any effect; a dot marks what you changed from the preset."
            wrapMode: Text.Wrap
            opacity: 0.75
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.largeSpacing
            Layout.bottomMargin: 0
        }

        SettingRow {
            label: "Effects preset"
            description: "Picking one starts every effect over from that preset. Hover one to try it above."
            iconName: "preferences-desktop-effects"
            wideControl: true
            resetPaths: [root.base + "/preset"].concat(root.blocks.map(block => root.blockPath(block)))

            ChoiceCards {
                width: parent.width
                cardHeight: Kirigami.Units.gridUnit * 3.5
                currentValue: root.look.preset
                options: root.presets
                onChosen: value => root.choosePreset(value)
                onTried: (value, on) => root.presetTried(value, on)
            }
        }

        Repeater {
            model: root.effects

            OverviewEffectRows {
                required property var modelData
                Layout.fillWidth: true
                section: root
                effect: modelData
            }
        }
    }
}
