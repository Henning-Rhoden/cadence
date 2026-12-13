import QtQuick
import QtQuick.Effects

// Image with a real rounded/circular alpha mask (clip alone cannot round corners).
Item {
    id: root
    property alias source: img.source
    property alias status: img.status
    property alias fillMode: img.fillMode
    property alias sourceSize: img.sourceSize
    property alias asynchronous: img.asynchronous
    property alias smooth: img.smooth
    property alias progress: img.progress
    property int radius: 0
    property color fallback: Theme.bg3

    layer.enabled: true
    layer.effect: MultiEffect {
        maskEnabled: true
        maskSource: mask
    }

    Rectangle {
        anchors.fill: parent
        color: root.fallback
    }

    Image {
        id: img
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        sourceSize: Qt.size(width * 2, height * 2)
        smooth: true
        mipmap: true
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.durSlow; easing.type: Theme.easeOut } }
    }

    Rectangle {
        id: mask
        anchors.fill: parent
        radius: root.radius
        color: "white"
        visible: false
        layer.enabled: true
    }
}
