import QtQuick

Rectangle {
    id: root
    property string message: ""
    function show(text) {
        message = text
        hide.restart()
        state = "shown"
    }

    anchors.horizontalCenter: parent.horizontalCenter
    width: Math.min(480, parent.width - 40)
    height: Math.max(40, label.implicitHeight + 20)
    radius: 18
    color: Theme.bg4
    border.color: Theme.strokeStrong
    opacity: 0
    y: parent.height
    Accessible.role: Accessible.AlertMessage
    Accessible.name: message

    Text {
        id: label
        anchors.centerIn: parent
        width: root.width - 32
        text: root.message
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        maximumLineCount: 3
        elide: Text.ElideRight
        color: Theme.textPrimary
        font.pixelSize: Theme.fontM
        font.family: Theme.fontFamily
    }
    Timer {
        id: hide
        interval: 3200
        onTriggered: root.state = ""
    }

    states: State {
        name: "shown"
        PropertyChanges {
            root.opacity: 1
            root.y: root.parent.height - root.height - Theme.playerBarHeight - 18
        }
    }
    transitions: Transition {
        NumberAnimation { properties: "y,opacity"; duration: Theme.durSlow; easing.type: Theme.easeOut }
    }
}
