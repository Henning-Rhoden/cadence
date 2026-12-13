import QtQuick
import QtQuick.Controls

// One chip per library root. Clicking filters the library; the small × removes the root.
Flow {
    id: root
    property var roots: []
    property string activeRoot: ""
    signal filterRequested(string path)
    signal removeRequested(string path)

    spacing: 6
    visible: roots.length > 0

    Repeater {
        model: root.roots
        delegate: Rectangle {
            id: chip
            required property string modelData
            readonly property bool active: root.activeRoot === modelData
            height: 28
            width: chipRow.implicitWidth + 20
            radius: 14
            color: active ? Theme.accentSoft : (chipHover.hovered ? Theme.bg3 : Theme.bgGlass)
            border.width: 1
            border.color: active ? Theme.accent : (chipHover.hovered ? Theme.strokeStrong : Theme.stroke)
            Behavior on color { ColorAnimation { duration: Theme.durFast } }

            Row {
                id: chipRow
                anchors.centerIn: parent
                spacing: 6
                Item {
                    width: chipLabel.width + 20
                    height: 26
                    anchors.verticalCenter: parent.verticalCenter
                    Row {
                        id: chipLabel
                        anchors.centerIn: parent
                        spacing: 7
                        Icon {
                            name: "folder"
                            size: 11
                            color: chip.active ? Theme.accent : Theme.textTertiary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: {
                                var parts = modelData.split("/")
                                return parts[parts.length - 1] || modelData
                            }
                            color: chip.active ? Theme.accent : Theme.textSecondary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                            elide: Text.ElideMiddle
                            width: Math.min(implicitWidth, 132)
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: chip.active
                                     ? qsTr("Filter für %1 aufheben").arg(modelData)
                                     : qsTr("Nur %1 anzeigen").arg(modelData)
                    Accessible.onPressAction: root.filterRequested(chip.active ? "" : modelData)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: root.filterRequested(chip.active ? "" : modelData)
                    }
                }
                Item {
                    width: 18
                    height: 26
                    anchors.verticalCenter: parent.verticalCenter
                    Icon {
                        anchors.centerIn: parent
                        name: "close"
                        size: 9
                        color: closeHover.hovered ? Theme.danger : Theme.textTertiary
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Ordner aus der Bibliothek entfernen")
                    Accessible.onPressAction: root.removeRequested(modelData)
                    HoverHandler { id: closeHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.removeRequested(modelData) }
                }
            }
            HoverHandler { id: chipHover }
        }
    }
}
