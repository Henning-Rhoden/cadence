import QtQuick

// Small rounded label for metadata, versions and licence badges.
Rectangle {
    id: root
    property string text: ""
    property string icon: ""
    property bool strong: false
    property color tone: Theme.textSecondary
    property int horizontalPadding: 10

    implicitHeight: 24
    implicitWidth: content.implicitWidth + horizontalPadding * 2
    radius: height / 2
    color: root.strong ? Theme.accentSoft : Theme.bgGlass
    border.width: 1
    border.color: root.strong ? Theme.accentBorder : Theme.stroke

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 6
        Icon {
            visible: root.icon.length > 0
            name: root.icon
            size: 11
            color: root.strong ? Theme.accent : root.tone
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            text: root.text
            color: root.strong ? Theme.accent : root.tone
            font.pixelSize: Theme.fontXS
            font.letterSpacing: 0.3
            font.family: Theme.fontFamily
            font.weight: Font.Medium
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
