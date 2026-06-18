import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import Qt.labs.settings
import org.kde.kirigami as Kirigami

Kirigami.Page {
    id: root

    title: "WLED Controller"
    padding: 0

    Settings {
        id: appSettings
        property int scrollStep: 10
    }

    Component.onCompleted: wledController.scrollStep = appSettings.scrollStep

    // ── Tab bar ───────────────────────────────────────────────────────────────
    header: QQC2.TabBar {
        id: tabBar
        QQC2.TabButton { text: "Control" }
        QQC2.TabButton { text: "Settings" }
    }

    // ── Tab pages ─────────────────────────────────────────────────────────────
    StackLayout {
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            bottom: statusBar.top
        }
        currentIndex: tabBar.currentIndex

        // ── Tab 0: Control ────────────────────────────────────────────────────
        Item {
            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // Power icon — fills upper area
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    QQC2.ToolButton {
                        anchors.centerIn: parent
                        width:  Kirigami.Units.gridUnit * 5
                        height: width
                        enabled: !wledController.busy && wledController.targetIp !== ""
                        onClicked: wledController.togglePower()
                        flat: true

                        QQC2.ToolTip.text: wledController.isOn ? "Turn Off" : "Turn On"
                        QQC2.ToolTip.visible: hovered

                        contentItem: Item {
                            Kirigami.Icon {
                                anchors.centerIn: parent
                                source: "system-shutdown"
                                width:  Kirigami.Units.gridUnit * 4
                                height: width
                                color: wledController.isOn
                                       ? Kirigami.Theme.positiveTextColor
                                       : Kirigami.Theme.textColor
                                Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration } }
                            }

                            QQC2.BusyIndicator {
                                anchors.centerIn: parent
                                running: wledController.busy
                                visible: running
                                width:  Kirigami.Units.gridUnit * 3
                                height: width
                                padding: 0
                            }
                        }
                    }
                }

                // Brightness — label above full-width slider
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin:   Kirigami.Units.largeSpacing
                    Layout.rightMargin:  Kirigami.Units.largeSpacing
                    Layout.bottomMargin: Kirigami.Units.largeSpacing
                    spacing: Kirigami.Units.smallSpacing

                    QQC2.Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: "Brightness: " + Math.round(brightnessSlider.value * 100 / 255) + "%"
                        color: wledController.isOn
                               ? Kirigami.Theme.textColor
                               : Kirigami.Theme.disabledTextColor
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
                }
            }
        }

        // ── Tab 1: Settings ───────────────────────────────────────────────────
        Item {
            ColumnLayout {
                anchors {
                    fill: parent
                    margins: Kirigami.Units.largeSpacing
                }
                spacing: Kirigami.Units.largeSpacing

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

                    QQC2.Button {
                        Kirigami.FormData.label: " "
                        text: "Scan for Devices"
                        icon.name: "view-refresh"
                        enabled: !wledController.busy
                        onClicked: wledController.discoverDevices()
                    }

                    RowLayout {
                        Kirigami.FormData.label: "Scroll step:"
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        QQC2.Slider {
                            id: scrollStepSlider
                            Layout.fillWidth: true
                            from: 1
                            to: 50
                            stepSize: 1
                            value: wledController.scrollStep

                            onMoved: {
                                wledController.scrollStep = Math.round(value)
                                appSettings.scrollStep   = Math.round(value)
                            }

                            Connections {
                                target: wledController
                                function onScrollStepChanged() {
                                    if (!scrollStepSlider.pressed)
                                        scrollStepSlider.value = wledController.scrollStep
                                }
                            }
                        }

                        QQC2.Label {
                            text: Math.round(scrollStepSlider.value) + " / notch"
                            color: Kirigami.Theme.disabledTextColor
                            Layout.minimumWidth: Kirigami.Units.gridUnit * 4
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }
        }
    }

    // ── Shared footer status bar ──────────────────────────────────────────────
    Rectangle {
        id: statusBar
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        height: statusBarContent.implicitHeight + Kirigami.Units.smallSpacing * 2
        color: Kirigami.Theme.backgroundColor

        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 1
            color: Kirigami.Theme.separatorColor
        }

        RowLayout {
            id: statusBarContent
            anchors {
                fill: parent
                leftMargin:   Kirigami.Units.smallSpacing
                rightMargin:  Kirigami.Units.smallSpacing
                topMargin:    Kirigami.Units.smallSpacing
                bottomMargin: Kirigami.Units.smallSpacing
            }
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
