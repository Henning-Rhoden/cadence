import QtQuick
import QtQuick.Layouts

// One song (or, in album/artist drill-down, one group) row of the library list.
Rectangle {
    id: row
    required property int index
    required property string title
    required property string subtitle
    required property string path
    required property var duration
    required property int rating
    required property bool isGroup
    required property int trackCount
    property bool selected: false

    signal groupRequested(string name, string subtitle)
    signal contextRequested(int row, string path, int rating, real x, real y)
    signal selectionToggled(int row, string path)

    // ListView.view is not assigned yet when the delegate is first constructed, so every use
    // needs a guard (and the binding re-evaluates once the view is attached). Can also be set
    // explicitly when the row is wrapped inside another delegate.
    property var ownerList: ListView.view
    readonly property bool currentSong: !isGroup && Player.path === path
    readonly property bool keyboardCurrent: ownerList !== null && ownerList.currentIndex === index
                                               && ownerList.activeFocus

    width: ownerList ? ownerList.width : 0
    height: 54
    radius: Theme.radiusS
    color: row.selected ? Theme.accentSoft
           : currentSong ? Theme.accentSoft
           : (row.keyboardCurrent ? Theme.bgGlass : (hh.hovered ? Theme.bgGlass : "transparent"))
    border.width: row.keyboardCurrent ? 1 : 0
    border.color: Theme.accent
    Behavior on color { ColorAnimation { duration: Theme.durFast } }

    Rectangle {
        width: 3
        height: row.currentSong ? 20 : 0
        radius: 1.5
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.accent
        Behavior on height { NumberAnimation { duration: Theme.durBase; easing.type: Theme.easeSpring } }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        height: 1
        color: Theme.stroke
        visible: !row.currentSong && ownerList !== null && index < ownerList.count - 1
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 13

        Rectangle {
            visible: !row.isGroup && row.ownerList !== null && row.ownerList.selectMode
            Layout.preferredWidth: visible ? 18 : 0
            Layout.preferredHeight: 18
            radius: 4
            color: row.selected ? Theme.accent : "transparent"
            border.width: 1
            border.color: row.selected ? Theme.accent : Theme.strokeStrong
            Behavior on color { ColorAnimation { duration: Theme.durFast } }
            Icon {
                anchors.centerIn: parent
                visible: row.selected
                name: "check"
                size: 11
                color: Theme.textOnAccent
            }
        }

        Rectangle {
            Layout.preferredWidth: 38
            Layout.preferredHeight: 38
            radius: Theme.radiusS
            color: Theme.bg3
            RoundedImage {
                anchors.fill: parent
                radius: Theme.radiusS
                source: row.isGroup ? ""
                                    : "image://cover/" + encodeURIComponent(row.path)
                                      + "?t=" + Player.coverVersion
                sourceSize: Qt.size(96, 96)
            }
            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusS
                color: Theme.shadowSoft
                opacity: hh.hovered || row.currentSong ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
                EqBars {
                    anchors.centerIn: parent
                    visible: row.currentSong && Player.playing
                    running: row.currentSong && Player.playing
                    color: Theme.textPrimary
                }
                Icon {
                    anchors.centerIn: parent
                    visible: !(row.currentSong && Player.playing)
                    name: "play"
                    size: 15
                    color: Theme.textPrimary
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: row.title
                elide: Text.ElideRight
                color: row.currentSong ? Theme.accent : Theme.textPrimary
                font.pixelSize: Theme.fontM - 1
                font.weight: Font.Medium
                font.family: Theme.fontFamily
            }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: row.subtitle
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
        }

        Text {
            visible: row.isGroup
            text: qsTr("%n Titel", "", row.trackCount)
            color: Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }
        RatingStars {
            id: ratingStars
            visible: !row.isGroup
            rating: row.rating || 0
            size: 12
            Layout.alignment: Qt.AlignVCenter
            onRated: (v) => {
                if (row.path)
                    Player.setPathRating(row.path, v)
            }
        }
        Text {
            visible: !row.isGroup
            Layout.preferredWidth: 44
            horizontalAlignment: Text.AlignRight
            text: Player.formatTime(row.duration)
            color: Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            font.features: { "tnum": 1 }
        }
        IconButton {
            visible: !row.isGroup
            icon: "plus"
            iconSize: 14
            buttonSize: 28
            opacity: hh.hovered || row.keyboardCurrent ? 1 : 0
            tooltip: qsTr("Zur Warteschlange")
            onClicked: Player.enqueueLibraryRow(row.index)
        }
        IconButton {
            visible: !row.isGroup
            icon: "playlist"
            iconSize: 13
            buttonSize: 28
            opacity: hh.hovered || row.keyboardCurrent ? 1 : 0
            tooltip: qsTr("Zu Playlist hinzufügen")
            onClicked: picker.open()
        }
    }
    Accessible.role: Accessible.ListItem
    Accessible.name: row.title
    Accessible.onPressAction: row.isGroup ? row.groupRequested(row.title, row.subtitle)
                                          : Player.playLibraryRow(row.index)
    HoverHandler { id: hh; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
        onSingleTapped: (point) => {
            if (row.ownerList === null)
                return
            if (row.isGroup === false && ratingStars.visible) {
                const p = ratingStars.mapFromItem(row, point.position)
                if (p.x >= 0 && p.y >= 0 && p.x <= ratingStars.width && p.y <= ratingStars.height)
                    return
            }
            row.ownerList.forceActiveFocus()
            row.ownerList.currentIndex = row.index
            if (row.isGroup)
                return
            if (row.ownerList.selectMode)
                row.selectionToggled(row.index, row.path)
            else
                Player.playLibraryRow(row.index)
        }
        onDoubleTapped: {
            if (!row.isGroup && row.ownerList !== null && row.ownerList.selectMode)
                return
            row.isGroup ? row.groupRequested(row.title, row.subtitle)
                        : Player.playLibraryRow(row.index)
        }
    }
    TapHandler {
        // Right click selects the row first, then asks the view for its context menu.
        acceptedButtons: Qt.RightButton
        onSingleTapped: (point) => {
            if (row.ownerList !== null) {
                row.ownerList.forceActiveFocus()
                row.ownerList.currentIndex = row.index
            }
            row.contextRequested(row.index, row.path, row.rating || 0,
                                 point.scenePosition.x, point.scenePosition.y)
        }
    }

    PlaylistPicker {
        id: picker
        trackRow: row.index
        paths: row.path.length > 0 ? [row.path] : []
        onPicked: (id) => Player.addPathsToPlaylist(paths, id)
    }

    /// Opens the "add to playlist" popup that belongs to this row (used by the context menu).
    function openPicker() { picker.open() }
}
