import QtQuick
import QtQuick.Layouts

// One track inside the opened playlist. The drag handle reorders via the owning ListView.
Rectangle {
    id: tRow
    required property int index
    required property string title
    required property string subtitle
    required property var duration
    required property string path
    property bool filterActive: false

    signal contextRequested(int index, string path, real x, real y)

    // ListView.view is null during delegate construction; every access is guarded.
    readonly property var ownerList: ListView.view
    readonly property bool currentSong: Player.path === tRow.path
    property bool dropActive: ownerList !== null && ownerList.dropIndex === index
                              && ownerList.dragActiveIndex !== index
    readonly property bool dragging: ownerList !== null && ownerList.dragActiveIndex === index
    readonly property bool keyboardCurrent: ListView.isCurrentItem && ownerList !== null
                                             && ownerList.activeFocus

    width: ownerList ? ownerList.width : 0
    height: 50
    radius: Theme.radiusS
    color: tRow.dragging ? Theme.bg3
           : (tRow.dropActive || tRow.currentSong ? Theme.accentSoft
              : (tRow.keyboardCurrent || tHover.hovered ? Theme.bgGlass : "transparent"))
    border.width: tRow.keyboardCurrent ? 1 : 0
    border.color: Theme.accent
    opacity: tRow.dragging ? 0.65 : 1.0
    Behavior on color { ColorAnimation { duration: Theme.durFast } }

    Rectangle {
        width: 3
        height: tRow.currentSong ? 18 : 0
        radius: 1.5
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.accent
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        height: 1
        color: Theme.stroke
        visible: !tRow.currentSong && tRow.ownerList !== null && index < tRow.ownerList.count - 1
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 8
        spacing: 10
        Item {
            id: trackGrip
            Layout.preferredWidth: 16
            Layout.preferredHeight: 26
            visible: !tRow.filterActive
            opacity: tHover.hovered || tRow.keyboardCurrent || dragTrack.pressed ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
            Icon { anchors.centerIn: parent; name: "grip"; size: 12; color: Theme.textTertiary }
            MouseArea {
                id: dragTrack
                anchors.fill: parent
                enabled: !tRow.filterActive
                hoverEnabled: true
                cursorShape: Qt.OpenHandCursor
                onPressed: {
                    tRow.ownerList.dragActiveIndex = tRow.index
                    tRow.ownerList.dropIndex = tRow.index
                }
                onPositionChanged: {
                    if (!pressed) return
                    var lv = tRow.ownerList
                    // Scroll when dragging near an edge so long playlists stay sortable.
                    var edge = mapToItem(lv, mouse.x, mouse.y).y
                    if (edge < 36)
                        lv.contentY = Math.max(0, lv.contentY - 10)
                    else if (edge > lv.height - 36)
                        lv.contentY = Math.min(Math.max(0, lv.contentHeight - lv.height), lv.contentY + 10)
                    // indexAt() expects content-item coordinates; mapping to the view itself
                    // would be off by contentY as soon as the list is scrolled.
                    var p = mapToItem(lv.contentItem, mouse.x, mouse.y)
                    var target = lv.indexAt(10, p.y)
                    if (target >= 0) lv.dropIndex = target
                }
                onReleased: {
                    var lv = tRow.ownerList
                    if (lv.dropIndex >= 0 && lv.dropIndex !== tRow.index)
                        Player.movePlaylistItem(Player.currentPlaylistId, tRow.index, lv.dropIndex)
                    lv.dragActiveIndex = -1
                    lv.dropIndex = -1
                }
                onCanceled: {
                    tRow.ownerList.dragActiveIndex = -1
                    tRow.ownerList.dropIndex = -1
                }
            }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Titel verschieben")
        }
        Text {
            Layout.preferredWidth: 24
            horizontalAlignment: Text.AlignRight
            text: tRow.index + 1
            color: tRow.currentSong ? Theme.accent : Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            font.features: { "tnum": 1 }
        }
        Rectangle {
            Layout.preferredWidth: 36
            Layout.preferredHeight: 36
            radius: Theme.radiusS
            color: Theme.bg3
            RoundedImage {
                anchors.fill: parent
                radius: Theme.radiusS
                source: tRow.path.length > 0
                        ? "image://cover/" + encodeURIComponent(tRow.path)
                          + "?t=" + Player.coverVersion : ""
                sourceSize: Qt.size(72, 72)
            }
            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusS
                color: Theme.overlayMedium
                visible: tRow.currentSong && Player.playing
                EqBars {
                    anchors.centerIn: parent
                    visible: parent.visible
                    running: parent.visible
                    color: Theme.textPrimary
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: tRow.title
                elide: Text.ElideRight
                color: tRow.currentSong ? Theme.accent : Theme.textPrimary
                font.pixelSize: Theme.fontM
                font.family: Theme.fontFamily
            }
            Text {
                Layout.fillWidth: true
                text: tRow.subtitle
                elide: Text.ElideRight
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
        }
        Text {
            text: Player.formatTime(tRow.duration)
            color: Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            font.features: { "tnum": 1 }
        }
        IconButton {
            visible: !tRow.filterActive
            icon: "prev"
            iconSize: 12
            buttonSize: 26
            opacity: tHover.hovered || tRow.keyboardCurrent ? 1 : 0
            enabled: tRow.index > 0
            tooltip: qsTr("Nach oben")
            onClicked: Player.movePlaylistItem(Player.currentPlaylistId, tRow.index, tRow.index - 1)
        }
        IconButton {
            visible: !tRow.filterActive
            icon: "next"
            iconSize: 12
            buttonSize: 26
            opacity: tHover.hovered || tRow.keyboardCurrent ? 1 : 0
            enabled: tRow.ownerList !== null && tRow.index < tRow.ownerList.count - 1
            tooltip: qsTr("Nach unten")
            onClicked: Player.movePlaylistItem(Player.currentPlaylistId, tRow.index, tRow.index + 1)
        }
        IconButton {
            visible: !tRow.filterActive
            icon: "close"
            iconSize: 12
            buttonSize: 26
            opacity: tHover.hovered || tRow.keyboardCurrent ? 1 : 0
            tooltip: qsTr("Entfernen")
            onClicked: Player.removePlaylistItem(Player.currentPlaylistId, tRow.index)
        }
    }
    Accessible.role: Accessible.ListItem
    Accessible.name: tRow.title
    Accessible.description: tRow.subtitle
    Accessible.onPressAction: {
        const src = Player.playlistTracks.sourceRow(tRow.index)
        if (src >= 0)
            Player.playPlaylistRow(Player.currentPlaylistId, src)
    }
    HoverHandler { id: tHover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onSingleTapped: (point) => {
            if (tRow.ownerList !== null) {
                tRow.ownerList.forceActiveFocus()
                tRow.ownerList.currentIndex = tRow.index
            }
            tRow.contextRequested(tRow.index, tRow.path,
                                  point.scenePosition.x, point.scenePosition.y)
        }
    }
    TapHandler {
        exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
        onSingleTapped: {
            if (tRow.ownerList === null)
                return
            tRow.ownerList.forceActiveFocus()
            tRow.ownerList.currentIndex = tRow.index
        }
        onDoubleTapped: {
            const src = Player.playlistTracks.sourceRow(tRow.index)
            if (src >= 0)
                Player.playPlaylistRow(Player.currentPlaylistId, src)
        }
    }
}
