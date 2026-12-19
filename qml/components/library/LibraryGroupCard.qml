import QtQuick

// Album or artist card of the library grid. `viewMode` is LibraryModel::View
// (0 songs, 1 albums, 2 artists) and only affects artwork shape and placeholder.
Item {
    id: card
    required property int index
    required property string title
    required property string subtitle
    required property string path
    required property int trackCount
    property int viewMode: 1

    signal groupRequested(string name, string subtitle)
    signal playRequested(string name, string subtitle)
    signal contextRequested(string name, string subtitle, string path, real x, real y)

    // GridView.view is assigned after construction; guard and let the binding re-evaluate.
    readonly property var ownerGrid: GridView.view
    readonly property bool keyboardCurrent: GridView.isCurrentItem && !!ownerGrid
                                             && ownerGrid.activeFocus
    readonly property bool activeGroup: {
        if (!Player.hasTrack)
            return false
        if (card.viewMode === 1)
            return Player.album === card.title && Player.artist === card.subtitle
        if (card.viewMode === 2)
            return Player.artist === card.title
        return false
    }

    width: ownerGrid ? ownerGrid.cellWidth : 0
    height: ownerGrid ? ownerGrid.cellHeight : 0

    MouseArea {
        id: cardMouse
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: (mouse) => {
            // The hover play button sits above the card area; keep its click from
            // also opening the group detail.
            const p = cardMouse.mapToItem(playBadge, mouse.x, mouse.y)
            if (p.x >= 0 && p.x <= playBadge.width && p.y >= 0 && p.y <= playBadge.height)
                return
            if (card.ownerGrid) {
                card.ownerGrid.forceActiveFocus()
                card.ownerGrid.currentIndex = card.index
            }
            card.groupRequested(card.title, card.subtitle)
        }
    }

    Rectangle {
        id: artwork
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        height: width
        radius: card.viewMode === 2 ? width / 2 : Theme.radiusL
        color: Theme.bg2
        border.width: 1
        border.color: cardHover.hovered ? Theme.strokeStrong : Theme.stroke
        scale: cardHover.hovered ? 1.025 : 1.0
        Behavior on scale { NumberAnimation { duration: Theme.durBase; easing.type: Theme.easeOut } }

        gradient: Gradient {
            GradientStop { position: 0; color: card.viewMode === 2 ? Theme.cardRaisedTop : Theme.cardTop }
            GradientStop { position: 1; color: card.viewMode === 2 ? Theme.cardRaisedBottom : Theme.cardBottom }
        }

        RoundedImage {
            id: artImage
            anchors.fill: parent
            radius: artwork.radius
            source: card.path.length > 0
                    ? "image://cover/" + encodeURIComponent(card.path) + "?t=" + Player.coverVersion
                    : ""
            sourceSize: Qt.size(480, 480)
        }

        Text {
            visible: card.viewMode === 2 && artImage.status !== Image.Ready
            anchors.centerIn: parent
            text: {
                var words = card.title.split(" ")
                var a = words[0] ? words[0].charAt(0) : ""
                var b = words.length > 1 ? words[1].charAt(0) : ""
                return (a + b).toUpperCase()
            }
            color: Theme.textPrimary
            opacity: 0.85
            font.pixelSize: Math.min(64, artwork.width * 0.28)
            font.weight: Font.Bold
            font.letterSpacing: -1
            font.family: Theme.fontFamily
        }
        Icon {
            visible: card.viewMode === 1 && artImage.status !== Image.Ready
            anchors.centerIn: parent
            name: "disc"
            size: Math.min(72, artwork.width * 0.26)
            color: Theme.textTertiary
            opacity: 0.4
        }
        Rectangle {
            anchors.fill: parent
            radius: artwork.radius
            color: Theme.overlaySoft
            opacity: cardHover.hovered ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
            Rectangle {
                id: playBadge
                anchors.centerIn: parent
                width: 44
                height: 44
                radius: 22
                color: Theme.accent
                Icon { anchors.centerIn: parent; name: "play"; size: 17; color: Theme.textOnAccent }
                MouseArea {
                    anchors.fill: parent
                    enabled: cardHover.hovered
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: card.playRequested(card.title, card.subtitle)
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Abspielen")
                Accessible.onPressAction: card.playRequested(card.title, card.subtitle)
            }
        }
        Rectangle {
            visible: card.activeGroup
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: 10
            anchors.rightMargin: 10
            width: 28
            height: 28
            radius: 14
            color: Theme.bg2
            border.width: 1
            border.color: Theme.accentBorder
            EqBars {
                anchors.centerIn: parent
                visible: Player.playing
                running: Player.playing
                color: Theme.accent
            }
            Icon {
                anchors.centerIn: parent
                visible: !Player.playing
                name: "pause"
                size: 12
                color: Theme.accent
            }
        }
    }

    Column {
        anchors.left: artwork.left
        anchors.right: artwork.right
        anchors.top: artwork.bottom
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        anchors.topMargin: 10
        spacing: 1
        Text {
            width: parent.width
            text: card.title
            color: Theme.textPrimary
            elide: Text.ElideRight
            font.pixelSize: Theme.fontM
            font.weight: Font.Medium
            font.family: Theme.fontFamily
        }
        Text {
            width: parent.width
            text: card.subtitle
            color: Theme.textSecondary
            elide: Text.ElideRight
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }
        Text {
            // Artist subtitles already carry the track count ("2 albums · 5 tracks").
            visible: card.viewMode !== 2
            width: parent.width
            text: qsTr("%n Titel", "", card.trackCount)
            color: Theme.textTertiary
            font.pixelSize: Theme.fontXS
            font.family: Theme.fontFamily
        }
    }

    Accessible.role: Accessible.ListItem
    Accessible.name: card.title
    Accessible.onPressAction: card.groupRequested(card.title, card.subtitle)
    HoverHandler { id: cardHover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onSingleTapped: (point) => {
            if (card.ownerGrid) {
                card.ownerGrid.forceActiveFocus()
                card.ownerGrid.currentIndex = card.index
            }
            card.contextRequested(card.title, card.subtitle, card.path,
                                  point.scenePosition.x, point.scenePosition.y)
        }
    }
    Rectangle {
        anchors.fill: artwork
        radius: artwork.radius
        color: "transparent"
        border.width: card.keyboardCurrent ? 2 : 0
        border.color: Theme.accent
    }
}
