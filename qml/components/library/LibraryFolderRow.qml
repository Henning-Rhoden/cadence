import QtQuick
import QtQuick.Layouts

// One folder row of the library's folder view. Clicking opens the folder; the play button
// queues every track below it (recursive).
Rectangle {
    id: row
    required property int index
    required property string title
    required property string subtitle
    required property string path
    required property int trackCount
    required property string cover
    signal openRequested(string path)
    signal playRequested(string path)
    signal contextRequested(string path, real x, real y)

    property var ownerList: ListView.view
    readonly property bool keyboardCurrent: ownerList !== null && ownerList.currentIndex === index
                                               && ownerList.activeFocus

    width: ownerList ? ownerList.width : 0
    height: 54
    radius: Theme.radiusS
    color: row.keyboardCurrent ? Theme.bgGlass : (hh.hovered ? Theme.bgGlass : "transparent")
    border.width: row.keyboardCurrent ? 1 : 0
    border.color: Theme.accent
    Behavior on color { ColorAnimation { duration: Theme.durFast } }

    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        height: 1
        color: Theme.stroke
        visible: ownerList !== null && index < ownerList.count - 1
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 13

        Rectangle {
            Layout.preferredWidth: 38
            Layout.preferredHeight: 38
            radius: Theme.radiusS
            color: Theme.bg3
            RoundedImage {
                anchors.fill: parent
                radius: Theme.radiusS
                visible: row.cover.length > 0
                source: row.cover.length > 0
                        ? "image://cover/" + encodeURIComponent(row.cover) + "?t=" + Player.coverVersion
                        : ""
                sourceSize: Qt.size(96, 96)
            }
            Icon {
                anchors.centerIn: parent
                visible: row.cover.length === 0
                name: "folder"
                size: 17
                color: Theme.textSecondary
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: row.title
                elide: Text.ElideRight
                color: Theme.textPrimary
                font.pixelSize: Theme.fontM - 1
                font.weight: Font.Medium
                font.family: Theme.fontFamily
            }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideMiddle
                text: row.subtitle
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
        }

        Text {
            text: qsTr("%n Titel", "", row.trackCount)
            color: Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }
        IconButton {
            icon: "play"
            iconSize: 14
            buttonSize: 30
            tooltip: qsTr("Ordner abspielen")
            onClicked: row.playRequested(row.path)
        }
    }
    Accessible.role: Accessible.ListItem
    Accessible.name: row.title
    Accessible.onPressAction: row.openRequested(row.path)
    HoverHandler { id: hh; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
        onSingleTapped: {
            if (row.ownerList !== null) {
                row.ownerList.forceActiveFocus()
                row.ownerList.currentIndex = row.index
            }
            row.openRequested(row.path)
        }
        onDoubleTapped: row.openRequested(row.path)
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onSingleTapped: (point) => {
            if (row.ownerList !== null) {
                row.ownerList.forceActiveFocus()
                row.ownerList.currentIndex = row.index
            }
            row.contextRequested(row.path, point.scenePosition.x, point.scenePosition.y)
        }
    }
}
