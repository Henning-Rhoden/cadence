import QtQuick

/// Shared text button. One implementation for dialog footers and call-to-action buttons so
/// hover, disabled, keyboard and accessibility behaviour stay identical everywhere.
///
/// tone: 0 = primary (accent), 1 = ghost, 2 = danger, 3 = neutral (raised surface)
Rectangle {
    id: root
    property bool acceptsSpaceKey: true
    property string text: ""
    property string icon: ""
    property int tone: 0
    property bool enabled: true
    property int buttonHeight: 36
    property int horizontalPadding: 15
    property color labelColor: tone === 0 || tone === 2 ? Theme.textOnAccent
                               : tone === 3 ? Theme.textPrimary : Theme.textSecondary
    signal clicked()

    implicitWidth: content.implicitWidth + horizontalPadding * 2
    implicitHeight: buttonHeight
    opacity: enabled ? 1 : 0.45

    readonly property bool hovered: mouse.containsMouse
    readonly property bool pressed: mouse.pressed
    readonly property color surface: {
        switch (tone) {
        case 0: return pressed ? Theme.accentPressed : hovered ? Theme.accentHover : Theme.accent
        case 2: return pressed ? Qt.darker(Theme.danger, 1.15)
                               : hovered ? Qt.lighter(Theme.danger, 1.12) : Theme.danger
        case 3: return pressed ? Theme.bg4 : hovered ? Theme.bg3 : Theme.bg2
        default: return pressed ? Theme.bg4 : hovered ? Theme.bg3 : "transparent"
        }
    }
    color: surface
    radius: buttonHeight / 2
    border.width: tone === 1 || tone === 3 ? 1 : 0
    border.color: tone === 3 ? Theme.stroke : Theme.strokeStrong
    Behavior on color { ColorAnimation { duration: Theme.durFast } }
    scale: pressed ? 0.97 : 1.0
    Behavior on scale { NumberAnimation { duration: Theme.durFast; easing.type: Theme.easeOut } }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 7
        Icon {
            visible: root.icon.length > 0
            name: root.icon
            size: 13
            color: root.labelColor
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            text: root.text
            color: root.labelColor
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            font.weight: root.tone === 0 || root.tone === 2 ? Font.DemiBold : Font.Normal
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: root.text
    Accessible.onPressAction: if (root.enabled) root.clicked()
    activeFocusOnTab: root.enabled
    Keys.onSpacePressed: (e) => { if (root.enabled) root.clicked(); e.accepted = true }
    Keys.onReturnPressed: (e) => { if (root.enabled) root.clicked(); e.accepted = true }
    Keys.onEnterPressed: (e) => { if (root.enabled) root.clicked(); e.accepted = true }
    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
    }

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        border.width: root.activeFocus ? 2 : 0
        border.color: Theme.accent
        visible: root.activeFocus
    }
}
