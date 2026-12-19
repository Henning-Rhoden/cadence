import QtQuick

// Primary transport button: amber→copper gradient disc with a restrained glow.
Item {
    id: root
    property bool acceptsSpaceKey: true
    property bool playing: false
    property int buttonSize: 56
    property int iconSize: 22
    signal clicked()

    implicitWidth: buttonSize
    implicitHeight: buttonSize
    Accessible.role: Accessible.Button
    Accessible.name: root.playing ? qsTr("Pause") : qsTr("Wiedergabe")
    Accessible.onPressAction: root.clicked()
    activeFocusOnTab: true
    Keys.onSpacePressed: (e) => { root.clicked(); e.accepted = true }
    Keys.onReturnPressed: (e) => { root.clicked(); e.accepted = true }
    Keys.onEnterPressed: (e) => { root.clicked(); e.accepted = true }

    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: width / 2
        color: "transparent"
        border.width: 2
        border.color: Theme.accent
        visible: root.activeFocus
    }

    Rectangle {
        anchors.centerIn: parent
        width: parent.width + 18
        height: width
        radius: width / 2
        color: Theme.accentGlow
        opacity: hover.hovered || root.playing ? 0.5 : 0.2
        scale: hover.hovered ? 1.0 : 0.82
        Behavior on opacity { NumberAnimation { duration: Theme.durBase } }
        Behavior on scale { NumberAnimation { duration: Theme.durBase; easing.type: Theme.easeOut } }
    }

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Theme.accentHover }
            GradientStop { position: 1; color: Theme.accentAlt }
        }
        border.width: 1
        border.color: Theme.onAccentHairline
        scale: hover.hovered ? 1.05 : 1.0
        Behavior on scale { NumberAnimation { duration: Theme.durFast; easing.type: Theme.easeOut } }

        Icon {
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: root.playing ? 0 : 1.5
            name: root.playing ? "pause" : "play"
            size: root.iconSize
            color: Theme.textOnAccent
        }
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { onTapped: root.clicked() }
}
