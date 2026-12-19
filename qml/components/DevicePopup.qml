import QtQuick
import QtQuick.Controls

Popup {
    id: root
    padding: 8
    width: 320
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    Overlay.modal: Rectangle { anchors.fill: parent; color: "transparent" }

    // Keyboard cursor over the device rows, the three ReplayGain modes and the crossfade toggle.
    property int currentIndex: 0
    readonly property int deviceCount: Player.devices.length
    readonly property int crossfadeRow: deviceCount + 3
    function moveCursor(delta) {
        const count = deviceCount + 4
        if (currentIndex < 0)
            currentIndex = delta > 0 ? 0 : count - 1
        else
            currentIndex = (currentIndex + delta + count) % count
    }
    function activateCurrent() {
        if (currentIndex < 0)
            return
        if (currentIndex < deviceCount) {
            Player.deviceIndex = currentIndex
            root.close()
        } else if (currentIndex < crossfadeRow) {
            Player.replayGainMode = currentIndex - deviceCount
        } else {
            Player.crossfadeEnabled = !Player.crossfadeEnabled
        }
    }
    // Set the cursor before the popup shows: onOpened fires only after the entry animation,
    // which would reset a cursor that moved during the animation.
    onAboutToShow: currentIndex = (Player.deviceIndex >= 0 && Player.deviceIndex < deviceCount)
                                    ? Player.deviceIndex : 0

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durBase }
        NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Theme.durBase; easing.type: Theme.easeOut }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.durFast } }

    background: Rectangle {
        radius: Theme.radiusL
        color: Theme.bg2
        border.color: Theme.strokeStrong
    }

    contentItem: FocusScope {
        implicitWidth: deviceColumn.implicitWidth
        implicitHeight: deviceColumn.implicitHeight
        focus: true
        Keys.onUpPressed: (e) => { root.moveCursor(-1); e.accepted = true }
        Keys.onDownPressed: (e) => { root.moveCursor(1); e.accepted = true }
        Keys.onReturnPressed: (e) => { root.activateCurrent(); e.accepted = true }
        Keys.onEnterPressed: (e) => { root.activateCurrent(); e.accepted = true }
        Keys.onSpacePressed: (e) => { root.activateCurrent(); e.accepted = true }
        Column {
        id: deviceColumn
        spacing: 6
        width: root.width - 16

        Text {
            text: qsTr("Ausgabegerät")
            color: Theme.textTertiary; font.pixelSize: Theme.fontXS; font.letterSpacing: 1.1
            font.family: Theme.fontFamily
            leftPadding: 6; topPadding: 4; bottomPadding: 2
        }
        Repeater {
            model: Player.devices
            delegate: Rectangle {
                id: row
                required property int index
                required property string modelData
                readonly property bool current: Player.deviceIndex === index
                width: parent.width
                height: 36
                radius: Theme.radiusM
                color: current ? Theme.accentSoft
                                : ((hh.hovered || root.currentIndex === index) ? Theme.bg3 : "transparent")
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Row {
                    anchors.fill: parent; anchors.leftMargin: 10; spacing: 10
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "speaker"; size: 16
                           color: row.current ? Theme.accent : Theme.textSecondary }
                    Text { anchors.verticalCenter: parent.verticalCenter; width: parent.width - 40
                           text: row.modelData; elide: Text.ElideRight
                           color: row.current ? Theme.textPrimary : Theme.textSecondary
                           font.pixelSize: Theme.fontM; font.family: Theme.fontFamily }
                }
                Accessible.role: Accessible.Button
                Accessible.name: row.modelData
                Accessible.selected: row.current
                Accessible.onPressAction: { Player.deviceIndex = row.index; root.close() }
                MouseArea {
                    id: hh
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: { Player.deviceIndex = row.index; root.close() }
                }
            }
        }

        Rectangle {
            width: parent.width
            height: 1
            color: Theme.stroke
            opacity: 0.7
        }

        Text {
            text: qsTr("ReplayGain")
            color: Theme.textTertiary; font.pixelSize: Theme.fontXS; font.letterSpacing: 1.1
            font.family: Theme.fontFamily
            leftPadding: 6; topPadding: 4; bottomPadding: 2
        }

        Row {
            spacing: 6
            leftPadding: 2
            Repeater {
                model: [
                    { label: qsTr("Aus"), mode: 0 },
                    { label: qsTr("Track"), mode: 1 },
                    { label: qsTr("Album"), mode: 2 }
                ]
                delegate: Rectangle {
                    id: modeBtn
                    required property var modelData
                    width: (parent.parent.width - 28) / 3
                    height: 32
                    radius: Theme.radiusM
                    readonly property bool current: Player.replayGainMode === modelData.mode
                    readonly property bool keyboardHere: root.currentIndex === root.deviceCount + modelData.mode
                    color: current ? Theme.accentSoft : Theme.bg3
                    border.color: (current || keyboardHere) ? Theme.accent : "transparent"
                    border.width: (current || keyboardHere) ? (keyboardHere ? 2 : 1) : 0
                    Text {
                        anchors.centerIn: parent
                        text: modeBtn.modelData.label
                        color: modeBtn.current ? Theme.accent : Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        font.bold: modeBtn.current
                    }
                    MouseArea {
                        id: modeHh
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Player.replayGainMode = modeBtn.modelData.mode
                    }
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: modeBtn.modelData.label
                    Accessible.checked: modeBtn.current
                    Accessible.onPressAction: Player.replayGainMode = modeBtn.modelData.mode
                }
            }
        }

        Column {
            width: parent.width
            spacing: 4
            leftPadding: 6
            rightPadding: 6
            Text {
                text: qsTr("Preamp  %1 dB").arg(Player.replayGainPreamp.toFixed(1))
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            AppSlider {
                width: parent.width - 12
                // Map −15…+15 dB ↔ 0…1
                value: (Player.replayGainPreamp + 15) / 30
                accessibleName: qsTr("ReplayGain Preamp")
                onMoved: (v) => Player.replayGainPreamp = v * 30 - 15
                onCommitted: (v) => Player.replayGainPreamp = v * 30 - 15
            }
            Text {
                visible: Player.replayGainMode !== 0
                text: qsTr("Angewendet: %1 dB").arg(
                          (Player.appliedReplayGainDb >= 0 ? "+" : "") + Player.appliedReplayGainDb.toFixed(1))
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
        }

        Rectangle {
            width: parent.width
            height: 1
            color: Theme.stroke
            opacity: 0.7
        }

        Text {
            text: qsTr("Crossfade")
            color: Theme.textTertiary; font.pixelSize: Theme.fontXS; font.letterSpacing: 1.1
            font.family: Theme.fontFamily
            leftPadding: 6; topPadding: 4; bottomPadding: 2
        }

        Row {
            spacing: 8
            leftPadding: 6
            Rectangle {
                width: onLab.implicitWidth + 20
                height: 32
                radius: Theme.radiusM
                readonly property bool keyboardHere: root.currentIndex === root.crossfadeRow
                color: Player.crossfadeEnabled ? Theme.accentSoft : Theme.bg3
                border.color: (Player.crossfadeEnabled || keyboardHere) ? Theme.accent : "transparent"
                border.width: (Player.crossfadeEnabled || keyboardHere) ? (keyboardHere ? 2 : 1) : 0
                Text {
                    id: onLab
                    anchors.centerIn: parent
                    text: Player.crossfadeEnabled ? qsTr("An") : qsTr("Aus")
                    color: Player.crossfadeEnabled ? Theme.accent : Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                    font.bold: Player.crossfadeEnabled
                }
                Accessible.role: Accessible.CheckBox
                Accessible.name: qsTr("Crossfade")
                Accessible.checked: Player.crossfadeEnabled
                Accessible.onPressAction: Player.crossfadeEnabled = !Player.crossfadeEnabled
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Player.crossfadeEnabled = !Player.crossfadeEnabled
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Equal-Power")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
        }

        Column {
            width: parent.width
            spacing: 4
            leftPadding: 6
            rightPadding: 6
            visible: Player.crossfadeEnabled
            Text {
                text: qsTr("Dauer  %1 s").arg(Player.crossfadeSeconds.toFixed(1))
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            AppSlider {
                width: parent.width - 12
                // Map 0.5…6.0 s ↔ 0…1
                value: (Player.crossfadeSeconds - 0.5) / 5.5
                accessibleName: qsTr("Crossfade-Dauer")
                onMoved: (v) => Player.crossfadeSeconds = v * 5.5 + 0.5
                onCommitted: (v) => Player.crossfadeSeconds = v * 5.5 + 0.5
            }
        }
        }
    }
}
