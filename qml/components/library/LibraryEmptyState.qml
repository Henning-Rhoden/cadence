import QtQuick
import QtQuick.Layouts

// Empty library / no search hits, including the "add folder" call to action.
ColumnLayout {
    id: root
    property bool filtered: false
    signal addFolderRequested()

    width: Math.min(parent.width - 80, 420)
    spacing: 8

    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: 64
        implicitHeight: 64
        radius: 22
        color: Theme.bgGlass
        border.width: 1
        border.color: Theme.stroke
        Icon {
            anchors.centerIn: parent
            name: root.filtered ? "search" : "library"
            size: 26
            color: Theme.textTertiary
        }
    }
    Text {
        Layout.alignment: Qt.AlignHCenter
        text: root.filtered ? qsTr("Keine Treffer") : qsTr("Deine Bibliothek ist noch leer")
        color: Theme.textPrimary
        font.pixelSize: Theme.fontL
        font.weight: Font.Medium
        font.family: Theme.fontFamily
    }
    Text {
        Layout.alignment: Qt.AlignHCenter
        visible: !root.filtered
        text: qsTr("Füge einen Musikordner hinzu – Cadence liest Titel, Cover und Metadaten automatisch ein.")
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: Theme.textSecondary
        font.pixelSize: Theme.fontS
        font.family: Theme.fontFamily
    }
    Rectangle {
        visible: !root.filtered
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 8
        Layout.preferredHeight: 40
        Layout.preferredWidth: cta.implicitWidth + 38
        radius: 20
        color: ctaHover.hovered ? Theme.accentHover : Theme.accent
        Behavior on color { ColorAnimation { duration: Theme.durFast } }
        Text {
            id: cta
            anchors.centerIn: parent
            text: qsTr("Musikordner hinzufügen")
            color: Theme.textOnAccent
            font.pixelSize: Theme.fontS
            font.weight: Font.DemiBold
            font.family: Theme.fontFamily
        }
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Musikordner hinzufügen")
        Accessible.onPressAction: root.addFolderRequested()
        HoverHandler { id: ctaHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: root.addFolderRequested() }
    }
}
