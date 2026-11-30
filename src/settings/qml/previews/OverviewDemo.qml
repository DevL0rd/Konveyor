pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

MonitorFrame {
    id: demo

    required property var output
    required property var effects
    property real dim
    property bool indicators
    property bool active
    property bool minimapShown
    property real minimapSize
    property bool minimapOutlines
    readonly property bool zoomed: active && !minimapShown
    readonly property real zoomLevel: 0.4
    readonly property real pixel: screen.width / demo.output.width
    readonly property real gap: 8 * pixel
    readonly property var rows: [[0.45, 0.7, 0.4], [0.6, 0.5], [0.35, 0.35, 0.5, 0.3]]
    readonly property var backdrop: effects.backdrop
    readonly property var vignette: effects.vignette
    readonly property var shadows: effects.shadows
    readonly property var depth: effects.depth
    readonly property var hover: effects.hover
    readonly property var ambient: effects.ambient
    readonly property var edgeGlow: effects["edge-glow"]
    readonly property bool blurred: zoomed && backdrop.enabled
    readonly property real farRecede: zoomed && depth.enabled ? smoothstep(depth.reach, depth.reach + 1.5, 1) : 0

    function smoothstep(from, to, value) {
        const t = Math.max(0, Math.min(1, (value - from) / (to - from)));
        return t * t * (3 - 2 * t);
    }

    function paintColor(paint) {
        const theme = {
            accent: Kirigami.Theme.highlightColor,
            focus: Kirigami.Theme.focusColor,
            hover: Kirigami.Theme.hoverColor,
            window: Kirigami.Theme.backgroundColor,
            "window-text": Kirigami.Theme.textColor,
            "inactive-text": Kirigami.Theme.disabledTextColor
        };
        return paint.source === "color" ? paint.color : theme[paint.source];
    }

    function vignetteAlpha(step) {
        return demo.vignette.strength * demo.smoothstep(0, 1, step);
    }

    anchors.horizontalCenter: parent.horizontalCenter
    height: parent.height
    aspect: demo.output.width / demo.output.height

    Item {
        id: wallpaper
        anchors.fill: parent
        visible: false

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: "#1d2b53" }
                GradientStop { position: 1; color: "#5b2a5e" }
            }
        }

        Repeater {
            model: 5

            Rectangle {
                required property int index
                width: wallpaper.height * (0.3 + 0.12 * index)
                height: width
                radius: width / 2
                x: wallpaper.width * ((index * 0.618) % 1) - width / 3
                y: wallpaper.height * ((index * 0.382 + 0.2) % 1) - height / 3
                color: Qt.alpha(["#ff9e3d", "#29adff", "#00c896"][index % 3], 0.55)
            }
        }
    }

    MultiEffect {
        anchors.fill: parent
        source: wallpaper
        blurEnabled: demo.blurred
        blur: demo.backdrop.blur
        blurMax: 24
        saturation: demo.blurred ? -demo.backdrop.desaturate : 0
        colorization: demo.blurred ? demo.backdrop["tint-strength"] : 0
        colorizationColor: demo.paintColor(demo.backdrop.tint)
    }

    Rectangle {
        anchors.fill: parent
        visible: demo.zoomed
        color: Qt.rgba(0, 0, 0, demo.dim)
    }

    Repeater {
        model: demo.zoomed && demo.ambient.enabled ? Math.round(80 * demo.ambient.density) : 0

        Rectangle {
            required property int index
            width: Math.max(1, demo.ambient.size)
            height: width
            radius: width / 2
            x: demo.screen.width * ((index * 0.754877) % 1)
            y: demo.screen.height * ((index * 0.569840) % 1)
            color: demo.paintColor(demo.ambient.color)
            opacity: demo.ambient.opacity * (1 - demo.ambient.twinkle * ((index * 0.37) % 1))
        }
    }

    Item {
        id: vignetteLayer
        anchors.fill: parent
        z: demo.vignette["over-windows"] ? 2 : 0
        visible: demo.zoomed && demo.vignette.enabled
        readonly property color tone: demo.paintColor(demo.vignette.color)
        readonly property real band: Math.max(0, 1 - demo.vignette.radius) * 0.5 * Math.min(width, height)
        readonly property real edgeAlpha: demo.vignette.strength * demo.smoothstep(demo.vignette.radius, demo.vignette.radius + demo.vignette.softness, 1)

        Shape {
            visible: demo.vignette.shape === "ellipse"
            width: parent.height
            height: parent.height
            x: (parent.width - width) / 2
            transform: Scale {
                origin.x: vignetteLayer.height / 2
                xScale: vignetteLayer.width / Math.max(1, vignetteLayer.height)
            }

            ShapePath {
                strokeWidth: -1
                fillGradient: RadialGradient {
                    centerX: vignetteLayer.height / 2
                    centerY: vignetteLayer.height / 2
                    centerRadius: vignetteLayer.height * 0.75
                    focalX: centerX
                    focalY: centerY
                    GradientStop { position: Math.min(1, demo.vignette.radius / 1.5); color: Qt.alpha(vignetteLayer.tone, 0) }
                    GradientStop { position: Math.min(1, (demo.vignette.radius + demo.vignette.softness * 0.25) / 1.5); color: Qt.alpha(vignetteLayer.tone, demo.vignetteAlpha(0.25)) }
                    GradientStop { position: Math.min(1, (demo.vignette.radius + demo.vignette.softness * 0.5) / 1.5); color: Qt.alpha(vignetteLayer.tone, demo.vignetteAlpha(0.5)) }
                    GradientStop { position: Math.min(1, (demo.vignette.radius + demo.vignette.softness * 0.75) / 1.5); color: Qt.alpha(vignetteLayer.tone, demo.vignetteAlpha(0.75)) }
                    GradientStop { position: Math.min(1, (demo.vignette.radius + demo.vignette.softness) / 1.5); color: Qt.alpha(vignetteLayer.tone, demo.vignetteAlpha(1)) }
                }
                startX: 0
                startY: 0
                PathLine { x: vignetteLayer.height; y: 0 }
                PathLine { x: vignetteLayer.height; y: vignetteLayer.height }
                PathLine { x: 0; y: vignetteLayer.height }
                PathLine { x: 0; y: 0 }
            }
        }

        Repeater {
            model: demo.vignette.shape === "edges" ? 4 : 0

            Rectangle {
                id: band
                required property int index
                readonly property bool across: index < 2
                readonly property bool borderFirst: index === 0 || index === 2
                x: index === 3 ? vignetteLayer.width - width : 0
                y: index === 1 ? vignetteLayer.height - height : 0
                width: across ? vignetteLayer.width : vignetteLayer.band
                height: across ? vignetteLayer.band : vignetteLayer.height
                gradient: Gradient {
                    orientation: band.across ? Gradient.Vertical : Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(vignetteLayer.tone, band.borderFirst ? vignetteLayer.edgeAlpha : 0) }
                    GradientStop { position: 1; color: Qt.alpha(vignetteLayer.tone, band.borderFirst ? 0 : vignetteLayer.edgeAlpha) }
                }
            }
        }
    }

    Repeater {
        model: demo.zoomed ? demo.rows.length : 1

        Item {
            id: row
            required property int index
            readonly property real rowScale: demo.zoomed ? demo.zoomLevel : 1
            readonly property real rowHeight: demo.screen.height * rowScale
            readonly property var columns: demo.rows[index]
            readonly property bool far: demo.zoomed && index !== 1
            z: 1
            x: (demo.screen.width - demo.screen.width * rowScale) / 2
            y: (demo.screen.height - rowHeight) / 2 + (index - (demo.zoomed ? 1 : 0)) * (rowHeight + demo.gap)
            width: demo.screen.width * rowScale
            height: rowHeight

            Row {
                height: row.height
                spacing: demo.gap

                Repeater {
                    model: row.columns

                    Rectangle {
                        id: window
                        required property real modelData
                        required property int index
                        readonly property bool lifted: demo.zoomed && demo.hover.enabled && row.index === 1 && index === 0
                        width: row.width * modelData
                        height: parent.height
                        radius: 3
                        scale: lifted ? 1 + demo.hover.lift : 1
                        z: lifted ? 1 : 0
                        color: Kirigami.Theme.backgroundColor
                        border.width: 1
                        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)

                        RectangularShadow {
                            anchors.fill: parent
                            z: -1
                            visible: demo.zoomed && demo.shadows.enabled
                            radius: window.radius
                            offset.y: demo.shadows.offset * demo.pixel * (window.lifted ? 2 : 1)
                            blur: demo.shadows.radius * demo.pixel * (window.lifted ? 1.6 : 1)
                            color: Qt.rgba(0, 0, 0, demo.shadows.strength)
                        }

                        RectangularShadow {
                            anchors.fill: parent
                            z: -1
                            visible: window.lifted && demo.hover.glow > 0
                            radius: window.radius
                            blur: demo.hover["glow-radius"] * demo.pixel
                            spread: demo.hover["glow-radius"] * demo.pixel * 0.25
                            color: Qt.alpha(demo.paintColor(demo.hover["glow-color"]), demo.hover.glow)
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: window.radius
                            visible: row.far
                            color: Qt.rgba(0, 0, 0, demo.depth.fade * demo.farRecede)
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        z: 3
        visible: demo.zoomed && demo.edgeGlow.enabled
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: demo.edgeGlow.size * demo.pixel
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 1; color: Qt.alpha(demo.paintColor(demo.edgeGlow.color), demo.edgeGlow.strength) }
        }
    }

    Kirigami.Icon {
        z: 3
        visible: demo.zoomed && demo.indicators
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: Kirigami.Units.iconSizes.small
        height: width
        source: "go-next"
    }

    Rectangle {
        z: 4
        visible: demo.minimapShown
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Kirigami.Units.smallSpacing
        height: demo.screen.height * demo.minimapSize
        width: height * demo.aspect
        color: "transparent"
        border.width: 1
        border.color: Kirigami.Theme.highlightColor

        Column {
            anchors.fill: parent
            anchors.margins: 2
            spacing: 1

            Repeater {
                model: demo.rows

                Row {
                    id: miniRow
                    required property var modelData
                    spacing: 1
                    height: (parent.height - 2) / 3

                    Repeater {
                        model: miniRow.modelData

                        Rectangle {
                            required property real modelData
                            width: (parent.parent.width) * modelData / 1.9
                            height: miniRow.height
                            color: demo.minimapOutlines ? "transparent" : Qt.alpha(Kirigami.Theme.textColor, 0.2)
                            border.width: 1
                            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.4)
                        }
                    }
                }
            }
        }
    }
}
