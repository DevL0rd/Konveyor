import QtQuick
import QtQuick.Window

Window {
    id: root

    readonly property var args: Qt.application.arguments
    readonly property string label: args[args.length - 3]
    readonly property var colors: ["#ff0000", "#00ff00", "#0000ff"]
    property int phase: 0

    width: Number(args[args.length - 2])
    height: Number(args[args.length - 1])
    visible: true
    title: root.label
    color: root.colors[root.phase]

    Timer {
        interval: 90
        running: true
        repeat: true
        onTriggered: root.phase = (root.phase + 1) % root.colors.length
    }
}
