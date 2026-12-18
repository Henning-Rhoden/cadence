import QtQuick

// Interactive 1–5 star rating. Click a star to set; click the active star again to clear.
Row {
    id: root
    property int rating: 0
    property int size: 14
    property bool interactive: true
    property color activeColor: Theme.accent
    property color inactiveColor: Theme.textTertiary
    signal rated(int value)

    spacing: 2
    activeFocusOnTab: interactive
    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Bewertung: %1 von 5").arg(rating)
    Accessible.onIncreaseAction: apply(Math.min(5, rating + 1))
    Accessible.onDecreaseAction: apply(Math.max(0, rating - 1))
    Keys.onLeftPressed: (e) => { apply(Math.max(0, rating - 1)); e.accepted = true }
    Keys.onDownPressed: (e) => { apply(Math.max(0, rating - 1)); e.accepted = true }
    Keys.onRightPressed: (e) => { apply(Math.min(5, rating + 1)); e.accepted = true }
    Keys.onUpPressed: (e) => { apply(Math.min(5, rating + 1)); e.accepted = true }
    Keys.onDigit1Pressed: (e) => { apply(1); e.accepted = true }
    Keys.onDigit2Pressed: (e) => { apply(2); e.accepted = true }
    Keys.onDigit3Pressed: (e) => { apply(3); e.accepted = true }
    Keys.onDigit4Pressed: (e) => { apply(4); e.accepted = true }
    Keys.onDigit5Pressed: (e) => { apply(5); e.accepted = true }
    Keys.onDeletePressed: (e) => { apply(0); e.accepted = true }

    Repeater {
        model: 5
        delegate: Text {
            required property int index
            readonly property int starValue: index + 1
            text: "★"
            font.pixelSize: root.size
            color: starValue <= root.rating ? root.activeColor : root.inactiveColor
            Rectangle {
                anchors.fill: parent
                anchors.margins: -2
                radius: 3
                color: "transparent"
                border.width: root.activeFocus ? 2 : 0
                border.color: Theme.accent
            }
            opacity: starValue <= root.rating ? 1.0 : 0.45
            Behavior on color { ColorAnimation { duration: Theme.durFast } }
            Behavior on opacity { NumberAnimation { duration: Theme.durFast } }

            Accessible.role: Accessible.Button
            Accessible.name: qsTr("%1 Sterne").arg(starValue)
            Accessible.onPressAction: root.apply(starValue)

            HoverHandler {
                id: hh
                enabled: root.interactive
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                enabled: root.interactive
                onTapped: root.apply(starValue)
            }
            scale: hh.hovered && root.interactive ? 1.15 : 1.0
            Behavior on scale { NumberAnimation { duration: Theme.durFast } }
        }
    }

    function apply(v) {
        // Only emit: assigning root.rating here would kill the caller's binding
        // (`rating: Player.trackRating`), so the stars would stop following track changes.
        root.rated(root.rating === v ? 0 : v)
    }
}
