pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

MonitorFrame {
    id: demo

    required property var output
    property real zoom
    property real cardGap
    property real cardRadius
    property real dim
    property bool indicators
    property bool active
    property bool minimapShown
    property real minimapSize
    property bool minimapOutlines
    readonly property bool zoomed: active && !minimapShown
    readonly property real pixelScale: screen.width / demo.output.width
    readonly property real cardWidth: screen.width * zoom
    readonly property real cardHeight: screen.height * zoom
    readonly property real gap: cardGap * pixelScale
    readonly property var columns: [0.45, 0.7, 0.4]

    anchors.horizontalCenter: parent.horizontalCenter
    height: parent.height
    aspect: demo.output.width / demo.output.height

    Rectangle {
        anchors.fill: parent
        color: Kirigami.Theme.backgroundColor
    }

    Rectangle {
        anchors.fill: parent
        visible: demo.zoomed
        color: Qt.rgba(0, 0, 0, demo.dim)
    }

    Repeater {
        model: demo.zoomed ? [-1, 0, 1] : [0]

        Rectangle {
            id: card
            required property int modelData
            readonly property real cardScale: demo.zoomed ? demo.zoom : 1
            width: demo.screen.width * cardScale
            height: demo.screen.height * cardScale
            x: (demo.screen.width - width) / 2
            y: (demo.screen.height - height) / 2 + modelData * (height + (demo.zoomed ? demo.gap : 0))
            radius: demo.zoomed ? demo.cardRadius * demo.pixelScale : 0
            clip: true
            color: Qt.alpha(Kirigami.Theme.textColor, 0.06)
            border.width: demo.zoomed && modelData === 0 ? 2 : 1
            border.color: demo.zoomed && modelData === 0 ? Kirigami.Theme.highlightColor : Qt.alpha(Kirigami.Theme.textColor, 0.2)

            Row {
                x: card.width * 0.04 - card.width * (card.modelData === 0 ? 0 : 0.25)
                y: card.height * 0.06
                height: card.height * 0.88
                spacing: card.width * 0.02

                Repeater {
                    model: demo.columns

                    Rectangle {
                        required property real modelData
                        width: card.width * modelData
                        height: parent.height
                        radius: 3
                        color: Kirigami.Theme.backgroundColor
                        border.width: 1
                        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)
                    }
                }
            }

            Kirigami.Icon {
                visible: demo.zoomed && demo.indicators
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: Kirigami.Units.iconSizes.small
                height: width
                source: "go-next"
            }
        }
    }

    Rectangle {
        visible: demo.minimapShown
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Kirigami.Units.smallSpacing
        height: demo.screen.height * demo.minimapSize
        width: height * demo.aspect
        radius: 3
        color: Qt.alpha(Kirigami.Theme.backgroundColor, 0.9)
        border.width: 1
        border.color: Kirigami.Theme.highlightColor

        Row {
            anchors.fill: parent
            anchors.margins: 2
            spacing: 1

            Repeater {
                model: demo.columns

                Rectangle {
                    required property real modelData
                    width: (parent.width - 2) * modelData / 1.55
                    height: parent.height
                    color: demo.minimapOutlines ? "transparent" : Qt.alpha(Kirigami.Theme.textColor, 0.2)
                    border.width: 1
                    border.color: Qt.alpha(Kirigami.Theme.textColor, 0.4)
                }
            }
        }
    }
}
