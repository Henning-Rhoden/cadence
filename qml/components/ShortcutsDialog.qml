import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Keyboard reference that doubles as an editor: click a key chip, press the new combination.
// Sequences live in the Keymap singleton, so every window shortcut follows a change at once.
Popup {
    id: root
    width: 560
    height: Math.min(640, Overlay.overlay ? Overlay.overlay.height - 48 : 640)
    padding: 24
    modal: true
    // Without focus the popup never sees Escape and only the × button would close it.
    focus: true
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    function beginCapture(action) {
        captureLayer.action = action
        captureLayer.visible = true
        UiState.capturingKeys = true
        captureLayer.forceActiveFocus()
    }

    function endCapture() {
        captureLayer.visible = false
        captureLayer.action = ""
        UiState.capturingKeys = false
    }

    onOpened: UiState.modalCount += 1
    onClosed: {
        UiState.modalCount = Math.max(0, UiState.modalCount - 1)
        endCapture()
    }

    background: Rectangle {
        radius: Theme.radiusXL
        color: Theme.bg2
        border.width: 1
        border.color: Theme.strokeStrong
    }

    contentItem: Item {
        // Layout and capture layer are siblings, so the layer may cover the whole dialog.
        ColumnLayout {
            anchors.fill: parent
            spacing: Theme.spacingM

        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 2
                Text {
                    text: qsTr("Tastenkürzel")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontXL - 4
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }
                Text {
                    text: qsTr("Klicke auf eine Taste und drücke die neue Kombination.")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }
            }
            Item { Layout.fillWidth: true }
            IconButton {
                icon: "close"
                iconSize: 14
                buttonSize: 30
                tooltip: qsTr("Schließen")
                onClicked: root.close()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Keymap.actions
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                id: shortcutsScroll
                policy: ScrollBar.AsNeeded
                minimumSize: 0.08
                contentItem: Rectangle {
                    implicitWidth: 6
                    radius: 3
                    color: shortcutsScroll.pressed ? Theme.accent : Theme.strokeStrong
                }
            }
            footer: Item { height: 4 }

            delegate: RowLayout {
                id: row
                required property var modelData
                width: list.width
                spacing: 10

                Rectangle {
                    id: chip
                    implicitWidth: 132
                    height: 28
                    radius: 7
                    color: chipHover.hovered ? Theme.bg4 : Theme.bg3
                    border.width: 1
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }

                    Text {
                        anchors.centerIn: parent
                        text: Keymap.displaySequence(row.modelData.id)
                        color: Theme.accent
                        font.pixelSize: Theme.fontXS
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                        elide: Text.ElideRight
                        width: parent.width - 16
                        horizontalAlignment: Text.AlignHCenter
                    }

                    property bool acceptsSpaceKey: true
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("%1 ändern").arg(row.modelData.label)
                    Accessible.onPressAction: root.beginCapture(row.modelData.id)
                    activeFocusOnTab: true
                    Keys.onSpacePressed: (e) => { root.beginCapture(row.modelData.id); e.accepted = true }
                    Keys.onReturnPressed: (e) => { root.beginCapture(row.modelData.id); e.accepted = true }
                    Keys.onEnterPressed: (e) => { root.beginCapture(row.modelData.id); e.accepted = true }
                    border.color: chip.activeFocus ? Theme.accent : (Keymap.isCustom(row.modelData.id) ? Theme.accentBorder : Theme.stroke)
                    HoverHandler { id: chipHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.beginCapture(row.modelData.id) }
                }

                Text {
                    Layout.fillWidth: true
                    text: row.modelData.label
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                    elide: Text.ElideRight
                }

                IconButton {
                    icon: "back"
                    iconSize: 12
                    buttonSize: 24
                    visible: Keymap.isCustom(row.modelData.id)
                    tooltip: qsTr("Auf Standard zurücksetzen")
                    onClicked: Keymap.clearBinding(row.modelData.id)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Esc schließt den Dialog.")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
            Item { Layout.fillWidth: true }
                AppButton {
                    text: qsTr("Alle zurücksetzen")
                    tone: 1
                    onClicked: Keymap.resetAll()
                }
            }
        }
    }

    // Full-size capture layer. It takes the keyboard while visible; all global shortcuts are
    // disabled through UiState.capturingKeys, otherwise the window would swallow the key press.
    Rectangle {
        id: captureLayer
        anchors.fill: parent
        anchors.margins: -1
        radius: Theme.radiusXL
        color: Theme.scrim
        visible: false
        z: 20
        property string action: ""

        focus: visible
        Keys.onPressed: (event) => {
            event.accepted = true
            if (event.key === Qt.Key_Escape) {
                root.endCapture()
                return
            }
            const seq = Keymap.sequenceForEvent(event)
            if (seq === "")
                return // modifier only
            Keymap.setBinding(captureLayer.action, seq)
            root.endCapture()
        }

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 10
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Neue Taste drücken …")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontL
                font.family: Theme.fontFamily
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Esc bricht ab. Eine belegte Kombination wandert zu diesem Befehl.")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: root.endCapture()
        }
    }
}
