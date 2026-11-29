pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

MonitorFrame {
    id: demo

    required property var output
    property real dim
    property bool indicators
    property bool active
    property bool minimapShown
    property real minimapSize
    property bool minimapOutlines
    readonly property bool zoomed: active && !minimapShown
    readonly property real zoomLevel: 0.4
    readonly property real gap: 8 * screen.width / demo.output.width
    readonly property var rows: [[0.45, 0.7, 0.4], [0.6, 0.5], [0.35, 0.35, 0.5, 0.3]]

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
        model: demo.zoomed ? demo.rows.length : 1

        Item {
            id: row
            required property int index
            readonly property real rowScale: demo.zoomed ? demo.zoomLevel : 1
            readonly property real rowHeight: demo.screen.height * rowScale
            readonly property var columns: demo.rows[index]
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
                        required property real modelData
                        width: row.width * modelData
                        height: parent.height
                        radius: 3
                        color: Kirigami.Theme.backgroundColor
                        border.width: 1
                        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)
                    }
                }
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

    Rectangle {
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
