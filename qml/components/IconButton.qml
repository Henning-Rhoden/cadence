import QtQuick
import QtQuick.Controls

// Round icon button with hover glow + press squash micro-interaction.
Item {
    id: root
    property bool acceptsSpaceKey: true
    property string icon: "play"
    property int iconSize: 20
    property int buttonSize: 40
    property bool active: false          // e.g. shuffle on
    property bool filled: false          // accent-filled primary button
    property color iconColor: active ? Theme.accent : Theme.textSecondary
    property string tooltip: ""
    signal clicked()

    implicitWidth: buttonSize
    implicitHeight: buttonSize
    Accessible.role: Accessible.Button
    Accessible.name: tooltip.length > 0 ? tooltip : icon
    Accessible.onPressAction: if (root.enabled) root.clicked()
    activeFocusOnTab: enabled && visible && opacity > 0
    Keys.onSpacePressed: (e) => { if (root.enabled) root.clicked(); e.accepted = true }
    Keys.onReturnPressed: (e) => { if (root.enabled) root.clicked(); e.accepted = true }
    Keys.onEnterPressed: (e) => { if (root.enabled) root.clicked(); e.accepted = true }
    scale: mouse.pressed ? 0.88 : (mouse.containsMouse ? 1.06 : 1.0)
    Behavior on scale { NumberAnimation { duration: Theme.durFast; easing.type: Theme.easeOut } }

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        border.width: root.activeFocus ? 2 : 0
        border.color: Theme.accent
        color: root.filled
               ? (mouse.pressed ? Theme.accentPressed : mouse.containsMouse ? Theme.accentHover : Theme.accent)
               : (mouse.pressed ? Theme.bg4 : mouse.containsMouse ? Theme.bg3 : "transparent")
        Behavior on color { ColorAnimation { duration: Theme.durFast } }
    }
    Icon {
        anchors.centerIn: parent
        name: root.icon
        size: root.iconSize
        color: root.filled ? Theme.textOnAccent
               : mouse.containsMouse && !root.active ? Theme.textPrimary : root.iconColor
        Behavior on color { ColorAnimation { duration: Theme.durFast } }
    }
    // active dot (shuffle/repeat)
    Rectangle {
        visible: root.active && !root.filled
        width: 4; height: 4; radius: 2
        color: Theme.accent
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 3
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: if (root.enabled) root.clicked()
    }
    // Popup instead of a child rectangle: tooltips stay readable inside clipped
    // list rows and never get cut off at the window or row edge.
    ToolTip {
        id: tip
        visible: root.tooltip.length > 0 && mouse.containsMouse
        text: root.tooltip
        delay: 350
        padding: 7
        y: -height - 6
        x: (root.width - width) / 2
        background: Rectangle {
            radius: Theme.radiusS
            color: Theme.bg4
            border.width: 1
            border.color: Theme.strokeStrong
        }
        contentItem: Text {
            text: tip.text
            color: Theme.textPrimary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }
    }
}
