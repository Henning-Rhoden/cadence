import QtQuick

// Tiny animated equalizer used to mark the currently playing row.
Row {
    id: root
    property bool running: true
    property color color: Theme.accent
    property int barCount: 3
    spacing: 2

    Repeater {
        model: root.barCount
        Rectangle {
            required property int index
            width: 2.5
            radius: 1.5
            color: root.color
            anchors.verticalCenter: parent.verticalCenter
            // No height binding next to the value source, otherwise QML reports a
            // "value source and binding" conflict and the animation stops.
            SequentialAnimation on height {
                running: root.running && root.visible
                loops: Animation.Infinite
                NumberAnimation {
                    from: 6
                    to: 14 + index * 3
                    duration: 240 + index * 90
                    easing.type: Easing.InOutQuad
                }
                NumberAnimation {
                    from: 14 + index * 3
                    to: 6
                    duration: 260 + index * 70
                    easing.type: Easing.InOutQuad
                }
                PauseAnimation { duration: 80 + index * 40 }
            }
        }
    }
}
