import QtQuick

// Tiny live output meter (driven by the real peak level from the audio callback).
Row {
    id: root
    property real level: 0
    property int bars: 5
    spacing: 2
    Repeater {
        model: root.bars
        Rectangle {
            required property int index
            width: 3
            height: 14
            radius: 1.5
            anchors.verticalCenter: parent.verticalCenter
            readonly property real threshold: (index + 1) / root.bars
            color: root.level >= threshold * 0.9 ? (index >= root.bars - 1 ? Theme.accentAlt : Theme.accent) : Theme.bg4
            Behavior on color { ColorAnimation { duration: 70 } }
        }
    }
}
