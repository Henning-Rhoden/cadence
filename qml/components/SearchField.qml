import QtQuick

Rectangle {
    id: root
    property alias text: input.text
    property string placeholder: qsTr("Suchen …")
    signal cancelled()
    signal accepted()
    function focusInput() {
        input.forceActiveFocus()
        input.cursorPosition = input.text.length
    }
    implicitHeight: 38
    radius: height / 2
    color: input.activeFocus ? Theme.bg3 : Theme.bg2
    border.width: input.activeFocus ? 2 : 1
    border.color: input.activeFocus ? Theme.accent : Theme.stroke
    Behavior on color { ColorAnimation { duration: Theme.durFast } }
    Behavior on border.color { ColorAnimation { duration: Theme.durFast } }

    Icon {
        id: lens
        name: "search"
        size: 16
        color: input.activeFocus ? Theme.accent : Theme.textTertiary
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.verticalCenter: parent.verticalCenter
    }
    TextInput {
        id: input
        anchors.left: lens.right
        anchors.right: clear.left
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.textPrimary
        Accessible.name: root.placeholder
        Accessible.role: Accessible.EditableText
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        font.pixelSize: Theme.fontM
        font.family: Theme.fontFamily
        clip: true
        onAccepted: root.accepted()
        Keys.onEscapePressed: (e) => {
            if (input.text.length > 0) {
                input.text = ""
            } else {
                root.cancelled()
            }
            e.accepted = true
        }
        Text {
            // Keep the hint while the field is focused: an empty, focused field otherwise looks
            // identical to a filled one.
            visible: !input.text
            text: root.placeholder
            color: Theme.textTertiary
            font: input.font
        }
    }
    Item {
        id: clear
        width: 28; height: 28
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        opacity: input.text.length > 0 ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
        Icon { anchors.centerIn: parent; name: "close"; size: 14; color: Theme.textSecondary }
        MouseArea { anchors.fill: parent; enabled: parent.opacity > 0; cursorShape: Qt.PointingHandCursor
                    onClicked: { input.text = ""; input.forceActiveFocus() } }
    }
}
