import QtQuick
import QtQuick.Window
import org.kde.layershell as LayerShell

Window {
    id: wallpaper

    visible: true
    title: "Wallpaper"
    color: "#1e3250"

    LayerShell.Window.screenConfiguration: LayerShell.Window.ScreenFromCompositor
    LayerShell.Window.scope: "desktop"
    LayerShell.Window.layer: LayerShell.Window.LayerBackground
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "#3c5f8c" }
            GradientStop { position: 1.0; color: "#8c648c" }
        }
    }

    Canvas {
        anchors.fill: parent
        onPaint: {
            var context = getContext("2d")
            var seed = 12345
            function next() {
                seed = (seed * 1103515245 + 12345) % 2147483648
                return seed / 2147483648
            }
            for (var index = 0; index < 30000; ++index) {
                var shade = next() < 0.5 ? 0 : 255
                context.fillStyle = "rgba(" + shade + "," + shade + "," + shade + "," + (0.25 + next() * 0.35) + ")"
                context.fillRect(Math.floor(next() * width), Math.floor(next() * height), 2 + Math.floor(next() * 4), 2 + Math.floor(next() * 4))
            }
        }
    }
}
