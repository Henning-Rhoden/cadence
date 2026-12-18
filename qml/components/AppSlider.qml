import QtQuick

// Thin custom slider: grows on hover, handle pops in, accent gradient fill.
Item {
    id: root
    property real value: 0                // 0..1
    property bool interactive: true
    property string accessibleName: qsTr("Lautstärke")
    Accessible.role: Accessible.Slider
    Accessible.name: accessibleName
    Accessible.onIncreaseAction: if (root.enabled && root.interactive) root.nudge(0.05)
    Accessible.onDecreaseAction: if (root.enabled && root.interactive) root.nudge(-0.05)
    property int trackHeight: 4
    signal moved(real value)              // while dragging
    signal committed(real value)          // on release / click

    activeFocusOnTab: enabled && interactive
    implicitHeight: 20
    implicitWidth: 120

    function nudge(delta) {
        if (!enabled || !interactive)
            return
        root.committed(Math.max(0, Math.min(1, root.value + delta)))
    }
    Keys.onLeftPressed: (e) => { root.nudge(-0.05); e.accepted = true }
    Keys.onRightPressed: (e) => { root.nudge(0.05); e.accepted = true }

    Rectangle {
        anchors.fill: parent
        radius: 8
        color: "transparent"
        border.width: 2
        border.color: Theme.accent
        visible: root.activeFocus
    }

    readonly property bool hot: mouse.containsMouse || mouse.pressed
    property real shown: value
    Behavior on shown { enabled: !mouse.pressed; NumberAnimation { duration: 60 } }

    Rectangle {
        id: track
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: root.hot ? root.trackHeight + 2 : root.trackHeight
        radius: height / 2
        color: Theme.bg4
        border.width: root.activeFocus ? 2 : 0
        border.color: Theme.accent
        Behavior on height { NumberAnimation { duration: Theme.durFast; easing.type: Theme.easeOut } }

        Rectangle {
            width: Math.max(0, Math.min(1, root.shown)) * parent.width
            height: parent.height
            radius: height / 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Theme.accent }
                GradientStop { position: 1; color: root.hot ? Theme.accentAlt : Theme.accentHover }
            }
        }
        Rectangle {
            id: handle
            width: root.hot ? 14 : 0
            height: width
            radius: width / 2
            color: Theme.textPrimary
            x: Math.max(0, Math.min(1, root.shown)) * track.width - width / 2
            anchors.verticalCenter: parent.verticalCenter
            Behavior on width { NumberAnimation { duration: Theme.durBase; easing.type: Theme.easeSpring } }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: root.interactive && root.enabled
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        function frac(x) { return Math.max(0, Math.min(1, x / width)) }
        onPressed: (e) => { root.moved(frac(e.x)) }
        onPositionChanged: (e) => { if (pressed) root.moved(frac(e.x)) }
        onReleased: (e) => { root.committed(frac(e.x)) }
        onWheel: (w) => { root.committed(Math.max(0, Math.min(1, root.value + (w.angleDelta.y > 0 ? 0.03 : -0.03)))) }
    }
}
