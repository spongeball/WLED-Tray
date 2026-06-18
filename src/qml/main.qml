import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root

    title: "WLED Controller"
    width:  Kirigami.Units.gridUnit * 22
    height: Kirigami.Units.gridUnit * 26
    minimumWidth:  width
    minimumHeight: height
    maximumWidth:  width
    maximumHeight: height

    // Behave like a tray popup: no taskbar entry, no decoration
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    visible: false

    pageStack.initialPage: MainPage {}

    // Hide when the user clicks outside (focus lost)
    onActiveChanged: {
        if (!active) root.hide()
    }
}
