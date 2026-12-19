import QtQuick
import QtQuick.Controls

// Small popup that lets a row be added to one of the stored playlists.
Popup {
    id: root
    property int trackRow: -1
    property var paths: []
    property int currentIndex: -1
    signal picked(int playlistId)

    function moveCursor(delta) {
        const count = Player.playlists.count
        if (count <= 0)
            return
        if (currentIndex < 0)
            currentIndex = delta > 0 ? 0 : count - 1
        else
            currentIndex = (currentIndex + delta + count) % count
    }
    function activateCurrent() {
        const id = Player.playlists.playlistIdAt(currentIndex)
        if (id > 0)
            root.choose(id)
    }
    // Set the cursor before the popup shows: onOpened fires only after the entry animation,
    // which would reset a cursor that moved during the animation.
    onAboutToShow: currentIndex = Player.playlists.count > 0 ? 0 : -1

    width: 320
    padding: 6
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    Overlay.modal: Rectangle { anchors.fill: parent; color: "transparent" }
    x: parent ? parent.width - width : 0
    y: parent ? -height - 8 : 0

    // Open near a click / button instead of fixed to the top-right corner.
    function openNear(sceneX, sceneY) {
        open()
        if (!root.parent)
            return
        const p = root.parent.mapFromItem(null, sceneX, sceneY)
        const margin = 8
        const w = root.width
        const h = root.height > 0 ? root.height : root.implicitHeight
        const maxX = Math.max(margin, root.parent.width - w - margin)
        const maxY = Math.max(margin, root.parent.height - h - margin)
        root.x = Math.max(margin, Math.min(maxX, p.x - w / 2))
        root.y = Math.max(margin, Math.min(maxY, p.y + 12))
    }

    background: Rectangle {
        radius: Theme.radiusL
        color: Theme.bg2
        border.color: Theme.strokeStrong
    }
    contentItem: FocusScope {
        implicitWidth: pickerColumn.implicitWidth
        implicitHeight: pickerColumn.implicitHeight
        focus: true
        Keys.onUpPressed: (e) => { root.moveCursor(-1); e.accepted = true }
        Keys.onDownPressed: (e) => { root.moveCursor(1); e.accepted = true }
        Keys.onReturnPressed: (e) => { root.activateCurrent(); e.accepted = true }
        Keys.onEnterPressed: (e) => { root.activateCurrent(); e.accepted = true }
        Keys.onSpacePressed: (e) => { root.activateCurrent(); e.accepted = true }
        Column {
        id: pickerColumn
        width: parent.width
        spacing: 2
        Text {
            text: qsTr("Zu Playlist hinzufügen")
            color: Theme.textTertiary
            font.pixelSize: Theme.fontXS
            font.letterSpacing: 1.1
            font.family: Theme.fontFamily
            leftPadding: 10
            topPadding: 6
            bottomPadding: 4
        }
        Text {
            visible: Player.playlists.count === 0
            text: qsTr("Noch keine Playlist – links unter „Playlists“ anlegen.")
            wrapMode: Text.WordWrap
            width: root.width - 24
            leftPadding: 10
            topPadding: 8
            bottomPadding: 10
            color: Theme.textSecondary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }
        ListView {
            width: root.width - 12
            height: Math.min(contentHeight, 220)
            clip: true
            model: Player.playlists
            delegate: Rectangle {
                id: row
                required property int index
                required property var playlistId
                required property string name
                required property int trackCount
                width: ListView.view.width
                height: 38
                radius: Theme.radiusM
                color: (hh.hovered || root.currentIndex === index) ? Theme.bg3 : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Row {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    spacing: 10
                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "playlist"
                        size: 16
                        color: Theme.textSecondary
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 80
                        text: row.name
                        elide: Text.ElideRight
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontM
                        font.family: Theme.fontFamily
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: row.trackCount
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Zu Playlist hinzufügen: %1").arg(row.name)
                Accessible.onPressAction: root.choose(row.playlistId)
                MouseArea {
                    id: hh
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.choose(row.playlistId)
                }
            }
        }
        Rectangle {
            width: root.width - 24
            height: 1
            color: Theme.stroke
            anchors.horizontalCenter: parent.horizontalCenter
        }
        Row {
            width: root.width - 20
            spacing: 6
            anchors.horizontalCenter: parent.horizontalCenter
            TextField {
                id: newName
                width: parent.width - createButton.width - 6
                height: 32
                placeholderText: qsTr("Neue Playlist …")
                color: Theme.textPrimary
                placeholderTextColor: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
                selectByMouse: true
                background: Rectangle {
                    radius: Theme.radiusM
                    color: Theme.bg3
                    border.width: newName.activeFocus ? 2 : 1
                    border.color: newName.activeFocus ? Theme.accent : Theme.stroke
                }
                onAccepted: root.createPlaylist()
            }
            AppButton {
                id: createButton
                text: qsTr("Anlegen")
                icon: "plus"
                buttonHeight: 32
                horizontalPadding: 10
                enabled: newName.text.trim().length > 0
                onClicked: root.createPlaylist()
            }
        }
        }
    }

    function choose(playlistId) {
        // Close before emitting: adding to a playlist refreshes Player.playlists, which can
        // destroy this delegate while the handler is still running.
        close()
        picked(playlistId)
    }

    function createPlaylist() {
        const name = newName.text.trim()
        if (name.length === 0)
            return
        if (paths.length > 0) {
            Player.createPlaylistAndAdd(name, paths)
        } else {
            const id = Player.createPlaylist(name)
            if (id > 0)
                picked(id)
        }
        newName.text = ""
        close()
    }
}
