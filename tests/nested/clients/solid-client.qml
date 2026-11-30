import QtQuick
import QtQuick.Window

Window {
    id: root

    readonly property var args: Qt.application.arguments
    readonly property string label: args[args.length - 3]
    readonly property var colors: ({
        "A": "#c80000", "B": "#00c800", "C": "#c800c8", "D": "#c8c800", "E": "#00c8c8",
        "F": "#c86400", "G": "#6400c8", "H": "#5a8c28", "P": "#c8648c"
    })

    width: Number(args[args.length - 2])
    height: Number(args[args.length - 1])
    visible: true
    title: root.label
    color: root.colors[root.label]
}
