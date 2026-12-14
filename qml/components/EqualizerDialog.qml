import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(820, Overlay.overlay ? Overlay.overlay.width - 48 : 820)
    height: 420
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property var bandLabels: ["31", "62", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"]
    // eqBand() is invokable rather than a property; this counter makes every band binding
    // re-evaluate when the engine EQ changes (preset, reset or another slider).
    property int eqRevision: 0

    Connections {
        target: Player
        function onEqChanged() { root.eqRevision++ }
    }

    function openDialog() { root.open() }

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durBase }
        NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Theme.durBase; easing.type: Theme.easeOut }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.durFast } }

    background: Rectangle {
        radius: Theme.radiusL
        color: Theme.bg1
        border.color: Theme.strokeStrong
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: Theme.radiusL - 1
            color: "transparent"
            border.color: Theme.bgGlass
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacingM

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Equalizer")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL
                font.family: Theme.fontFamily
                font.bold: true
                Layout.fillWidth: true
            }
            Switch {
                id: eqSwitch
                checked: Player.eqEnabled
                onToggled: Player.eqEnabled = checked
            }
            Text {
                text: eqSwitch.checked ? qsTr("An") : qsTr("Aus")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            IconButton {
                icon: "close"; iconSize: 16; buttonSize: 32
                tooltip: qsTr("Schließen")
                onClicked: root.close()
            }
        }

        // Presets
        Flickable {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            contentWidth: presetRow.width
            clip: true
            interactive: contentWidth > width
            Row {
                id: presetRow
                spacing: 6
                Repeater {
                    model: Player.eqPresets
                    delegate: Rectangle {
                        id: presetChip
                        required property string modelData
                        height: 32
                        width: presetLabel.implicitWidth + 14
                        radius: Theme.radiusM
                        // The applied preset is highlighted, so a tap always shows a visible result.
                        readonly property bool active: Player.eqPreset === presetChip.modelData
                        color: active ? Theme.accentSoft : (chipHh.hovered ? Theme.bg4 : Theme.bg3)
                        border.width: 1
                        border.color: active ? Theme.accent : "transparent"
                        Text {
                            id: presetLabel
                            anchors.centerIn: parent
                            text: presetChip.modelData
                            color: presetChip.active ? Theme.accent : Theme.textSecondary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                        }
                        HoverHandler { id: chipHh; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: {
                                Player.applyEqPreset(presetChip.modelData)
                            }
                        }
                    }
                }
            }
        }

        // Preamp
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingM
            Text {
                text: qsTr("Preamp")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
                Layout.preferredWidth: 56
            }
            AppSlider {
                id: preampSlider
                Layout.fillWidth: true
                value: (Player.eqPreamp + 12) / 24
                accessibleName: qsTr("EQ Preamp")
                onMoved: (v) => Player.eqPreamp = v * 24 - 12
                onCommitted: (v) => Player.eqPreamp = v * 24 - 12
            }
            Text {
                text: (Player.eqPreamp >= 0 ? "+" : "") + Player.eqPreamp.toFixed(1) + " dB"
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
                Layout.preferredWidth: 64
                horizontalAlignment: Text.AlignRight
            }
        }

        // 10 vertical bands
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 4
            Repeater {
                id: bandRepeater
                model: 10
                delegate: ColumnLayout {
                    id: bandCol
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 4

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: {
                            root.eqRevision
                            const v = Player.eqBand(bandCol.index)
                            return (v >= 0 ? "+" : "") + v.toFixed(0)
                        }
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontXS
                        font.family: Theme.fontFamily
                    }

                    // Vertical slider via rotated container
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        AppSlider {
                            id: bandSlider
                            anchors.centerIn: parent
                            width: parent.height
                            height: 18
                            rotation: -90
                            value: {
                                root.eqRevision
                                return (Player.eqBand(bandCol.index) + 12) / 24
                            }
                            accessibleName: qsTr("EQ %1 Hz").arg(root.bandLabels[bandCol.index])
                            onMoved: (v) => Player.setEqBand(bandCol.index, v * 24 - 12)
                            onCommitted: (v) => Player.setEqBand(bandCol.index, v * 24 - 12)
                        }
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: root.bandLabels[bandCol.index]
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontXS
                        font.family: Theme.fontFamily
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                id: resetButton
                text: qsTr("Zurücksetzen")
                onClicked: Player.resetEq()
                background: Rectangle {
                    radius: Theme.radiusM
                    color: resetButton.down ? Theme.bg4
                           : (resetButton.hovered ? Theme.bg3 : Theme.bg2)
                    border.color: Theme.stroke
                }
                contentItem: Text {
                    text: resetButton.text
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    padding: 8
                }
            }
        }
    }
}
