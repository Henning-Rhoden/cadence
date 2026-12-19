import QtQuick
import QtQuick.Layouts

// Shared empty state: icon tile, short title, description and up to two actions.
ColumnLayout {
    id: root
    property string icon: "library"
    property string title: ""
    property string text: ""
    property string primaryText: ""
    property string primaryIcon: ""
    property string secondaryText: ""
    property string secondaryIcon: ""
    property bool primaryEnabled: true
    signal primaryClicked()
    signal secondaryClicked()

    width: parent ? Math.min(Math.max(180, parent.width - 64), 440) : 420
    spacing: 8

    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: 64
        implicitHeight: 64
        radius: 22
        color: Theme.bgGlass
        border.width: 1
        border.color: Theme.stroke
        Icon {
            anchors.centerIn: parent
            name: root.icon
            size: 26
            color: Theme.textTertiary
        }
    }
    Text {
        Layout.fillWidth: true
        visible: root.title.length > 0
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: root.title
        color: Theme.textPrimary
        font.pixelSize: Theme.fontL
        font.weight: Font.Medium
        font.family: Theme.fontFamily
    }
    Text {
        Layout.fillWidth: true
        visible: root.text.length > 0
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: root.text
        color: Theme.textSecondary
        font.pixelSize: Theme.fontS
        font.family: Theme.fontFamily
    }
    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 6
        visible: root.primaryText.length > 0 || root.secondaryText.length > 0
        spacing: 10
        AppButton {
            visible: root.primaryText.length > 0
            text: root.primaryText
            icon: root.primaryIcon
            enabled: root.primaryEnabled
            onClicked: root.primaryClicked()
        }
        AppButton {
            visible: root.secondaryText.length > 0
            text: root.secondaryText
            icon: root.secondaryIcon
            tone: 1
            onClicked: root.secondaryClicked()
        }
    }
}
