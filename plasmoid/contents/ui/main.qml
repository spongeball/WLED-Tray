import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import org.kde.kirigami as Kirigami

// ─────────────────────────────────────────────────────────────────────────────
// Plasmoid root — loads WledController from the shared C++ plugin and
// delegates UI to the shared MainPage.qml.
// ─────────────────────────────────────────────────────────────────────────────
PlasmoidItem {
    id: root

    // Compact representation shown in the panel
    compactRepresentation: PlasmaComponents.ToolButton {
        icon.name: wledController.isOn ? "light-on" : "light-off"
        onClicked: root.expanded = !root.expanded
        QQC2.ToolTip.text: wledController.isOn
                           ? "WLED: ON  (" + wledController.brightness + ")"
                           : "WLED: OFF"
        QQC2.ToolTip.visible: hovered
    }

    // Full popup — reuses the standalone UI unchanged
    fullRepresentation: MainPage {
        Layout.preferredWidth: Kirigami.Units.gridUnit * 22
        Layout.preferredHeight: Kirigami.Units.gridUnit * 20
    }

    // Auto-discover on applet startup
    Component.onCompleted: wledController.discoverDevices()

    // Provide wledController — when built as a Plasmoid the C++ plugin
    // registers it as a singleton; here we use a lightweight QML fallback
    // that still covers the HTTP API without the mDNS stack.
    //
    // In production, replace this with the DataSource pointing at the
    // compiled wledcore QML plugin (see plasmoid/CMakeLists.txt).
    QtObject {
        id: wledController

        property bool   isOn: false
        property int    brightness: 128
        property string targetIp: plasmoid.configuration.targetIp
        property bool   busy: false
        property string statusMessage: "Not connected"
        property var    devices: []

        function togglePower() { setPower(!isOn) }

        function setPower(on) {
            if (targetIp === "") { statusMessage = "No device selected"; return }
            busy = true
            const path = on ? "/win&T=1" : "/win&T=0"
            _sendGet(path, function(ok) {
                if (ok) isOn = on
                busy = false
            })
        }

        function setBrightness(value) {
            if (targetIp === "") { statusMessage = "No device selected"; return }
            busy = true
            _sendGet("/win&A=" + value, function(ok) {
                if (ok) brightness = value
                busy = false
            })
        }

        function discoverDevices() {
            statusMessage = "mDNS discovery not available in QML-only mode"
        }

        function _sendGet(path, callback) {
            const xhr = new XMLHttpRequest()
            xhr.open("GET", "http://" + targetIp + path)
            xhr.timeout = 4000
            xhr.onreadystatechange = function() {
                if (xhr.readyState === XMLHttpRequest.DONE) {
                    if (xhr.status === 200) {
                        statusMessage = "OK"
                        callback(true)
                    } else {
                        statusMessage = "Error " + xhr.status
                        callback(false)
                    }
                }
            }
            xhr.ontimeout = function() {
                statusMessage = "Timeout"
                callback(false)
            }
            xhr.send()
        }
    }
}
