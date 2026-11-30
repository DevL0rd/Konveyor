import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import "../components"
import "../catalog/Kdl.js" as Kdl
import org.kde.konveyor.settings

ColumnLayout {
    id: rows

    required property var section
    required property var effect
    readonly property string path: section.blockPath(effect.block)
    readonly property var current: section.look[effect.block]
    readonly property bool on: effect.flag ? current[effect.flag] === true : current.enabled === true

    function numberOf(spec, shown) {
        return Math.round(shown / spec.scale * 10000) / 10000;
    }

    spacing: 0

    Kirigami.Separator {
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
        opacity: 0.5
    }

    SwitchRow {
        Layout.fillWidth: true
        label: rows.effect.label
        description: rows.effect.description
        iconName: rows.effect.icon
        resetPaths: [rows.path]
        isOn: rows.on
        onSwitched: on => rows.section.setEnabled(rows.effect, on)
    }

    Repeater {
        model: rows.effect.controls

        Loader {
            required property var modelData
            readonly property var spec: modelData
            Layout.fillWidth: true
            Layout.leftMargin: Kirigami.Units.iconSizes.smallMedium + Kirigami.Units.largeSpacing
            visible: rows.on
            sourceComponent: ({ slider: sliderControl, choice: choiceControl, color: colorControl, "switch": switchControl })[modelData.kind]
        }
    }

    Component {
        id: sliderControl

        SliderRow {
            readonly property var spec: parent.spec
            label: spec.label
            description: spec.description
            resetPaths: [rows.path + "/" + spec.key]
            from: spec.from
            to: spec.to
            stepSize: spec.step
            decimals: spec.decimals || 0
            unit: spec.unit || ""
            lowLabel: spec.low || ""
            highLabel: spec.high || ""
            value: rows.current[spec.key] * spec.scale
            onEdited: value => rows.section.setKey(rows.effect.block, spec.key, [rows.numberOf(spec, value)])

            function reset() {
                rows.section.resetKey(rows.effect.block, spec.key);
            }
        }
    }

    Component {
        id: choiceControl

        SettingRow {
            id: choiceRow
            readonly property var spec: parent.spec
            label: spec.label
            description: spec.description
            resetPaths: [rows.path + "/" + spec.key]

            function reset() {
                rows.section.resetKey(rows.effect.block, spec.key);
            }

            Segmented {
                options: choiceRow.spec.options
                currentValue: rows.current[choiceRow.spec.key]
                onChosen: value => rows.section.setKey(rows.effect.block, choiceRow.spec.key, [value])
            }
        }
    }

    Component {
        id: switchControl

        SwitchRow {
            readonly property var spec: parent.spec
            label: spec.label
            description: spec.description
            resetPaths: [rows.path + "/" + spec.key]
            isOn: rows.current[spec.key] === true
            onSwitched: on => rows.section.setKey(rows.effect.block, spec.key, [on])

            function reset() {
                rows.section.resetKey(rows.effect.block, spec.key);
            }
        }
    }

    Component {
        id: colorControl

        SettingRow {
            id: colorRow
            readonly property var spec: parent.spec
            readonly property var paint: rows.current[spec.key]
            readonly property string mode: Kdl.paintMode(paint)
            label: spec.label
            description: spec.description
            resetPaths: [rows.path + "/" + spec.key]

            function reset() {
                rows.section.resetKey(rows.effect.block, spec.key);
            }

            function write(text) {
                rows.section.setKey(rows.effect.block, spec.key, [text]);
            }

            RowLayout {
                spacing: Kirigami.Units.smallSpacing

                Segmented {
                    compact: true
                    currentValue: colorRow.mode
                    options: [
                        { value: "theme", label: "Theme", tooltip: "Follow a color from your Plasma color scheme" },
                        { value: "color", label: "Color" }
                    ]
                    onChosen: value => {
                        if (value !== colorRow.mode) {
                            colorRow.write(value === "theme" ? "accent" : Kdl.cssColor(Kirigami.Theme.highlightColor));
                        }
                    }
                }

                QQC2.ComboBox {
                    visible: colorRow.mode === "theme"
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 9
                    model: Kdl.themeColors
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: Kdl.themeColors.findIndex(entry => colorRow.paint && entry.value === colorRow.paint.source)
                    onActivated: colorRow.write(currentValue)
                }

                ColorField {
                    visible: colorRow.mode === "color"
                    value: colorRow.paint && colorRow.paint.color ? colorRow.paint.color : ""
                    onEdited: css => colorRow.write(css)
                }
            }
        }
    }
}
