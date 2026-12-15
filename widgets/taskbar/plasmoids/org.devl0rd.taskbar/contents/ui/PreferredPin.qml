import QtQuick
import org.kde.taskmanager as TaskManager

QtObject {
    id: pin

    required property string modelData
    readonly property string target: rows.object ? rows.object.url : ""

    readonly property TaskManager.TasksModel launcher: TaskManager.TasksModel {
        id: launcherModel
        groupMode: TaskManager.TasksModel.GroupDisabled
        separateLaunchers: true
        launchInPlace: false
        launcherList: [pin.modelData]
        filterByScreen: true
        screenGeometry: Qt.rect(-99999, -99999, 1, 1)
    }

    readonly property Instantiator rows: Instantiator {
        id: rows
        model: launcherModel
        delegate: QtObject {
            required property var model
            readonly property string url: model.IsLauncher ? String(model.LauncherUrlWithoutIcon || "") : ""
        }
    }
}
