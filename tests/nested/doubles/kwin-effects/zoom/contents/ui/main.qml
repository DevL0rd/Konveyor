import QtQuick
import org.kde.kwin as KWinComponents

KWinComponents.SceneEffect {
    readonly property string caption: KWinComponents.Workspace.activeWindow ? KWinComponents.Workspace.activeWindow.caption : ""
    readonly property var factors: ({"one": 1.0, "nan": NaN, "text": "many"})
    property var zoomFactor: caption in factors ? factors[caption] : 2.0
    property real targetZoom: caption === "nan" || caption === "target" ? NaN : 1.0

    function zoomTo(factor: string) {
    }
}
