import QtQuick
import QtQuick.Layouts

// Slim global strip above the pages. Holds the page context and the About entry.
Rectangle {
    id: root
    property int page: 0
    signal aboutRequested()
    implicitHeight: Theme.topBarHeight
    color: Theme.bg0

    readonly property var labels: [qsTr("Wiedergabe"), qsTr("Warteschlange"),
                                   qsTr("Bibliothek"), qsTr("Playlists"), qsTr("Smart Playlists"),
                                   qsTr("Radio"), qsTr("Podcasts"), qsTr("Einstellungen")]

    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.stroke }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.pagePadding
        anchors.rightMargin: Theme.pagePadding - 8
        spacing: Theme.spacingS

        Text {
            text: "CADENCE"
            color: Theme.textTertiary
            font.pixelSize: 10
            font.letterSpacing: 1.8
            font.weight: Font.DemiBold
            font.family: Theme.fontFamily
            Layout.alignment: Qt.AlignVCenter
        }
        Text {
            text: "/"
            color: Theme.strokeStrong
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            Layout.alignment: Qt.AlignVCenter
            Layout.leftMargin: 2
            Layout.rightMargin: 2
        }
        Text {
            text: root.labels[Math.max(0, Math.min(root.labels.length - 1, root.page))].toUpperCase()
            color: Theme.textSecondary
            font.pixelSize: 10
            font.letterSpacing: 1.8
            font.weight: Font.DemiBold
            font.family: Theme.fontFamily
            Layout.alignment: Qt.AlignVCenter
        }
        Item { Layout.fillWidth: true }

        Text {
            visible: root.width > 900
            text: "v" + Player.version
            color: Theme.textTertiary
            font.pixelSize: Theme.fontXS
            font.family: Theme.fontFamily
            Layout.alignment: Qt.AlignVCenter
            Layout.rightMargin: 8
        }
        Pill {
            visible: root.width > 900
            Layout.alignment: Qt.AlignVCenter
            Layout.rightMargin: 8
            text: "GPL-3.0"
            tone: Theme.textTertiary
        }

        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: 32; implicitHeight: 32; radius: 16
            color: infoHover.hovered ? Theme.bg3 : "transparent"
            border.width: 1
            border.color: infoHover.hovered ? Theme.strokeStrong : Theme.stroke
            Behavior on color { ColorAnimation { duration: Theme.durFast } }
            Icon {
                anchors.centerIn: parent
                name: "info"
                size: 16
                color: infoHover.hovered ? Theme.accent : Theme.textTertiary
            }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Über Cadence")
            Accessible.onPressAction: root.aboutRequested()
            HoverHandler { id: infoHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.aboutRequested() }
        }
    }
}
