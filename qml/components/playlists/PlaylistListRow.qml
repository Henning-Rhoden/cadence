import QtQuick
import QtQuick.Layouts

// Playlist entry in the left column: single click opens, double click starts playing.
Rectangle {
    id: pRow
    required property int index
    required property var playlistId
    required property string name
    required property string path
    required property int trackCount
    required property var duration

    signal contextRequested(int playlistId, real x, real y)

    readonly property var ownerList: ListView.view
    readonly property bool selected: Player.currentPlaylistId === pRow.playlistId
    readonly property bool keyboardCurrent: ListView.isCurrentItem && ownerList !== null
                                             && ownerList.activeFocus

    width: ownerList ? ownerList.width : 0
    height: 56
    radius: Theme.radiusM
    color: pRow.selected ? Theme.bg3
           : (pRow.keyboardCurrent ? Theme.bgGlass
              : (pHover.hovered ? Theme.bgGlass : "transparent"))
    border.width: pRow.keyboardCurrent ? 1 : 0
    border.color: Theme.accent
    Behavior on color { ColorAnimation { duration: Theme.durFast } }

    Rectangle {
        width: 3
        height: pRow.selected ? 20 : 0
        radius: 1.5
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.accent
        Behavior on height { NumberAnimation { duration: Theme.durBase; easing.type: Theme.easeSpring } }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 9
        anchors.rightMargin: 10
        spacing: 11
        Rectangle {
            implicitWidth: 38
            implicitHeight: 38
            radius: 9
            color: Theme.bg3
            border.width: 1
            border.color: pRow.selected ? Theme.accent : Theme.stroke
            RoundedImage {
                anchors.fill: parent
                anchors.margins: 1
                radius: 10
                source: pRow.path.length > 0
                        ? "image://cover/" + encodeURIComponent(pRow.path)
                          + "?t=" + Player.coverVersion : ""
                sourceSize: Qt.size(88, 88)
            }
            Icon {
                anchors.centerIn: parent
                visible: pRow.path.length === 0
                name: "playlist"
                size: 16
                color: pRow.selected ? Theme.accent : Theme.textSecondary
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: pRow.name
                elide: Text.ElideRight
                color: pRow.selected ? Theme.accent : Theme.textPrimary
                font.pixelSize: Theme.fontM - 1
                font.weight: Font.Medium
                font.family: Theme.fontFamily
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("%n Titel", "", pRow.trackCount) + "  ·  "
                      + Player.formatTime(pRow.duration)
                color: Theme.textSecondary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
        }
    }
    Accessible.role: Accessible.ListItem
    Accessible.name: pRow.name
    Accessible.selected: pRow.selected
    Accessible.onPressAction: Player.openPlaylist(pRow.playlistId)
    HoverHandler { id: pHover }
    TapHandler {
        exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
        onSingleTapped: Player.openPlaylist(pRow.playlistId)
        onDoubleTapped: Player.playPlaylist(pRow.playlistId)
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onSingleTapped: (point) => pRow.contextRequested(pRow.playlistId,
                                                          point.scenePosition.x,
                                                          point.scenePosition.y)
    }
}
