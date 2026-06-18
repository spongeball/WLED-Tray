import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// ─────────────────────────────────────────────────────────────────────────────
// MainPage — primary WLED control panel (Kirigami.Page, KF6-compatible).
//
// Usable both as the standalone tray popup page and as a Plasmoid
// fullRepresentation. Data binding via the `wledController` context property
// injected from C++ (WledController) or the QML fallback in the Plasmoid.
// ─────────────────────────────────────────────────────────────────────────────
Kirigami.Page {
    id: root

    title: "WLED Controller"
    padding: Kirigami.Units.largeSpacing

    // Scan button in the page title bar
    actions: [
        Kirigami.Action {
            icon.name: "view-refresh"
            text: "Scan for devices"
            tooltip: "Scan LAN for WLED devices via mDNS"
            enabled: !wledController.busy
            onTriggered: wledController.discoverDevices()
        }
    ]

    // ── Page content ──────────────────────────────────────────────────────────
    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.largeSpacing

        // ── Device selector ───────────────────────────────────────────────────
        Kirigami.FormLayout {
            Layout.fillWidth: true

            QQC2.ComboBox {
                id: deviceCombo
                Kirigami.FormData.label: "Device:"
                Layout.fillWidth: true

                model: wledController.devices
                textRole: "name"
                displayText: count === 0 ? "No devices found — enter IP below" : currentText

                onCurrentIndexChanged: {
                    if (currentIndex >= 0 && count > 0) {
                        const dev = model[currentIndex]
                        if (dev) wledController.targetIp = dev.address
                    }
                }

                Connections {
                    target: wledController
                    function onDevicesChanged() {
                        if (deviceCombo.count > 0)
                            deviceCombo.currentIndex = 0
                    }
                }
            }

            // Manual IP fallback — visible when mDNS finds nothing
            QQC2.TextField {
                id: manualIp
                Kirigami.FormData.label: "IP Address:"
                Layout.fillWidth: true
                placeholderText: "e.g. 192.168.1.42"
                text: wledController.targetIp
                visible: wledController.devices.length === 0
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                onEditingFinished: wledController.targetIp = text
            }
        }

        // ── Power button ──────────────────────────────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 7

            // Warm glow behind the button when strip is ON
            Rectangle {
                anchors.centerIn: powerBtn
                width:  powerBtn.width + Kirigami.Units.gridUnit * 1.5
                height: width
                radius: width / 2
                color: wledController.isOn ? Qt.rgba(1.0, 0.6, 0.0, 0.18) : "transparent"
                Behavior on color { ColorAnimation { duration: Kirigami.Units.longDuration } }
            }

            QQC2.RoundButton {
                id: powerBtn
                anchors.centerIn: parent
                width:  Kirigami.Units.gridUnit * 5
                height: width

                enabled: !wledController.busy && wledController.targetIp !== ""
                onClicked: wledController.togglePower()

                QQC2.ToolTip.text: wledController.isOn ? "Turn Off" : "Turn On"
                QQC2.ToolTip.visible: hovered

                contentItem: Item {
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        source: wledController.isOn ? "light-on" : "light-off"
                        width:  Kirigami.Units.iconSizes.large
                        height: width
                        color: wledController.isOn
                               ? Kirigami.Theme.positiveTextColor
                               : Kirigami.Theme.textColor
                    }

                    QQC2.BusyIndicator {
                        anchors.centerIn: parent
                        running: wledController.busy
                        visible: running
                        width:  parent.width * 0.75
                        height: width
                        padding: 0
                    }
                }

                background: Rectangle {
                    radius: powerBtn.width / 2
                    color: wledController.isOn
                           ? Qt.rgba(Kirigami.Theme.positiveTextColor.r,
                                     Kirigami.Theme.positiveTextColor.g,
                                     Kirigami.Theme.positiveTextColor.b, 0.15)
                           : Kirigami.Theme.backgroundColor
                    border.color: wledController.isOn
                                  ? Kirigami.Theme.positiveTextColor
                                  : Kirigami.Theme.separatorColor
                    border.width: 2
                    Behavior on color        { ColorAnimation { duration: Kirigami.Units.shortDuration } }
                    Behavior on border.color { ColorAnimation { duration: Kirigami.Units.shortDuration } }
                }
            }
        }

        // ── Brightness slider ─────────────────────────────────────────────────
        Kirigami.FormLayout {
            Layout.fillWidth: true

            RowLayout {
                Kirigami.FormData.label: "Brightness:"
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Icon {
                    source: "contrast"
                    width:  Kirigami.Units.iconSizes.small
                    height: width
                    opacity: 0.5
                }

                QQC2.Slider {
                    id: brightnessSlider
                    Layout.fillWidth: true
                    from: 0
                    to: 255
                    stepSize: 1
                    value: wledController.brightness
                    enabled: wledController.isOn
                             && !wledController.busy
                             && wledController.targetIp !== ""

                    // Send only on release to avoid flooding the device
                    onPressedChanged: {
                        if (!pressed)
                            wledController.setBrightness(Math.round(value))
                    }

                    Connections {
                        target: wledController
                        function onBrightnessChanged() {
                            if (!brightnessSlider.pressed)
                                brightnessSlider.value = wledController.brightness
                        }
                    }
                }

                Kirigami.Icon {
                    source: "brightness-high"
                    width:  Kirigami.Units.iconSizes.small
                    height: width
                }

                QQC2.Label {
                    text: Math.round(brightnessSlider.value)
                    horizontalAlignment: Text.AlignRight
                    Layout.minimumWidth: Kirigami.Units.gridUnit * 2
                    color: Kirigami.Theme.disabledTextColor
                }
            }
        }

        Item { Layout.fillHeight: true }
    }

    // ── Footer status bar ─────────────────────────────────────────────────────
    footer: QQC2.ToolBar {
        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing

            QQC2.BusyIndicator {
                running: wledController.busy
                visible: running
                Layout.preferredWidth:  Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                padding: 0
            }

            QQC2.Label {
                Layout.fillWidth: true
                text: wledController.statusMessage
                color: (wledController.statusMessage ?? "").startsWith("Error")
                       ? Kirigami.Theme.negativeTextColor
                       : Kirigami.Theme.disabledTextColor
                font: Kirigami.Theme.smallFont
                elide: Text.ElideRight
            }

            QQC2.Label {
                text: wledController.targetIp || "—"
                color: Kirigami.Theme.disabledTextColor
                font: Kirigami.Theme.smallFont
            }
        }
    }
}
