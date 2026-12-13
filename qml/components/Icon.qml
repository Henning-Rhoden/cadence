import QtQuick
import QtQuick.Effects

// Monochrome SVG icon that can be tinted with any colour.
Item {
    id: root
    property string name: "play"
    property color color: Theme.textPrimary
    property int size: 20
    implicitWidth: size
    implicitHeight: size

    Image {
        id: img
        anchors.fill: parent
        source: root.name.length > 0 ? "qrc:/qt/qml/Cadence/icons/" + root.name + ".svg" : ""
        sourceSize: Qt.size(root.size * 2, root.size * 2)
        visible: false
        smooth: true
        mipmap: true
    }
    MultiEffect {
        anchors.fill: img
        source: img
        colorization: 1.0
        colorizationColor: root.color
    }
}
