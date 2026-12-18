import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: root
    readonly property var playlists: Player.playlists
    readonly property var tracks: Player.playlistTracks
    readonly property bool hasOpen: Player.currentPlaylistId > 0
    readonly property bool canSaveQueue: Player.queue.count > 0
    readonly property string currentName: {
        const revision = playlists.revision // re-evaluate after rename/reload
        return hasOpen ? Player.playlistName(Player.currentPlaylistId) : ""
    }
    readonly property string currentCoverPath: {
        const revision = playlists.revision // re-evaluate after reorder/reload
        return hasOpen ? playlists.coverPath(Player.currentPlaylistId) : ""
    }

    function askCreate(withQueue) {
        editPopup.renaming = false
        editPopup.targetId = 0
        editPopup.queueMode = withQueue === true
        nameInput.text = withQueue === true ? qsTr("Warteschlange") : ""
        editPopup.open()
        nameInput.forceActiveFocus()
    }
    function movePlaylistSelection(delta) {
        if (playlistList.count === 0)
            return
        var base = playlistList.currentIndex < 0
                   ? (delta > 0 ? -1 : playlistList.count) : playlistList.currentIndex
        var next = Math.max(0, Math.min(playlistList.count - 1, base + delta))
        playlistList.currentIndex = next
        playlistList.positionViewAtIndex(next, ListView.Contain)
    }
    function openSelectedPlaylist() {
        if (playlistList.currentItem)
            Player.openPlaylist(playlistList.currentItem.playlistId)
    }
    function moveTrackSelection(delta) {
        if (trackList.count === 0)
            return
        var base = trackList.currentIndex < 0
                   ? (delta > 0 ? -1 : trackList.count) : trackList.currentIndex
        var next = Math.max(0, Math.min(trackList.count - 1, base + delta))
        trackList.currentIndex = next
        trackList.positionViewAtIndex(next, ListView.Contain)
    }
    function playTrackAt(row) {
        const src = root.tracks.sourceRow(row)
        if (root.hasOpen && src >= 0)
            Player.playPlaylistRow(Player.currentPlaylistId, src)
    }
    function playSelectedTrack() {
        // currentIndex is a row of the filtered view; resolve the source row so a filtered
        // list and duplicate paths both play the exact selected entry.
        if (root.hasOpen && trackList.currentIndex >= 0)
            root.playTrackAt(trackList.currentIndex)
    }
    function askRename(id) {
        const target = id > 0 ? id : Player.currentPlaylistId
        if (target <= 0)
            return
        editPopup.renaming = true
        editPopup.targetId = target
        nameInput.text = Player.playlistName(target)
        editPopup.open()
        nameInput.forceActiveFocus()
        nameInput.selectAll()
    }
    function askDelete(id) {
        if (id <= 0)
            return
        deletePopup.targetId = id
        deletePopup.open()
    }
    function showMenu(items, x, y) {
        contextMenu.items = items
        contextMenu.openAt(x, y)
    }
    function exportUrlFor(name) {
        // A playlist name is not a file name: encode every path segment (encodeURI leaves # and ?
        // untouched) and replace path separators so the default name stays in the home folder.
        const home = StandardPaths.writableLocation(StandardPaths.HomeLocation)
        const encodedHome = home.split("/").map(encodeURIComponent).join("/")
        const safeName = String(name).replace(/[\\/]/g, "_")
        return "file://" + encodedHome + "/" + encodeURIComponent(safeName) + ".m3u8"
    }
    function showPlaylistMenu(id, x, y) {
        showMenu([
            { type: "item", label: qsTr("Öffnen"), icon: "playlist",
              action: () => Player.openPlaylist(id) },
            { type: "item", label: qsTr("Abspielen"), icon: "play",
              action: () => Player.playPlaylist(id) },
            { type: "item", label: qsTr("Zur Warteschlange"), icon: "plus",
              action: () => Player.enqueuePlaylist(id) },
            { type: "sep" },
            { type: "item", label: qsTr("Duplizieren"), icon: "duplicates",
              action: () => Player.duplicatePlaylist(id) },
            { type: "item", label: qsTr("Als M3U exportieren…"), icon: "folder",
              action: () => {
                  exportDialog.targetId = id
                  exportDialog.selectedFile = root.exportUrlFor(Player.playlistName(id))
                  exportDialog.open()
              } },
            { type: "sep" },
            { type: "item", label: qsTr("Umbenennen"), icon: "edit",
              action: () => root.askRename(id) },
            { type: "item", label: qsTr("Löschen"), icon: "close", danger: true,
              action: () => root.askDelete(id) }
        ], x, y)
    }
    function showTrackMenu(index, path, x, y) {
        const items = [
            { type: "item", label: qsTr("Abspielen"), icon: "play",
              action: () => root.playTrackAt(index) },
            { type: "sep" },
            { type: "item", label: qsTr("Im Ordner zeigen"), icon: "folder",
              action: () => UiState.revealInFolder(path) }
        ]
        if (root.tracks.filter.length === 0) {
            items.push({ type: "sep" },
                       { type: "item", label: qsTr("Nach oben"), icon: "prev", enabled: index > 0,
                         action: () => Player.movePlaylistItem(Player.currentPlaylistId, index, index - 1) },
                       { type: "item", label: qsTr("Nach unten"), icon: "next",
                         enabled: index < root.tracks.count - 1,
                         action: () => Player.movePlaylistItem(Player.currentPlaylistId, index, index + 1) },
                       { type: "sep" },
                       { type: "item", label: qsTr("Entfernen"), icon: "close", danger: true,
                         action: () => Player.removePlaylistItem(Player.currentPlaylistId, index) })
        }
        showMenu(items, x, y)
    }

    Connections {
        target: Player
        function onCurrentPlaylistChanged() {
            root.tracks.filter = ""
            search.text = ""
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacingL

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingS
            PageTitle {
                eyebrow: qsTr("Sammlungen")
                title: qsTr("Playlists")
                subtitle: root.playlists.count === 1
                          ? qsTr("1 Playlist") : qsTr("%1 Playlists").arg(root.playlists.count)
            }
            SearchField {
                id: search
                Layout.preferredWidth: 220
                placeholder: qsTr("In Playlist suchen …")
                enabled: root.hasOpen
                onTextChanged: filterDebounce.restart()
                onCancelled: {
                    search.text = ""
                    root.tracks.filter = ""
                }
                Timer {
                    id: filterDebounce
                    interval: 120
                    onTriggered: root.tracks.filter = search.text
                }
            }
            Item { Layout.fillWidth: true }
            Rectangle {
                implicitHeight: 38
                implicitWidth: saveText.implicitWidth + 34
                radius: 19
                opacity: root.canSaveQueue ? 1 : 0.45
                color: root.canSaveQueue && saveHover.hovered ? Theme.bg3 : Theme.bgGlass
                border.width: 1
                border.color: Theme.stroke
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
                Row {
                    anchors.centerIn: parent
                    spacing: 7
                    Icon { name: "queue"; size: 13; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        id: saveText
                        text: qsTr("Warteschlange speichern")
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Warteschlange als Playlist speichern")
                Accessible.onPressAction: if (root.canSaveQueue) root.askCreate(true)
                HoverHandler { id: saveHover; cursorShape: root.canSaveQueue ? Qt.PointingHandCursor : Qt.ArrowCursor }
                TapHandler {
                    enabled: root.canSaveQueue
                    onTapped: root.askCreate(true)
                }
            }
            Rectangle {
                implicitHeight: 38
                implicitWidth: newText.implicitWidth + 36
                radius: 19
                color: newHover.hovered ? Theme.accentHover : Theme.accent
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Row {
                    anchors.centerIn: parent
                    spacing: 7
                    Icon { name: "plus"; size: 13; color: Theme.textOnAccent; anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        id: newText
                        text: qsTr("Neue Playlist")
                        color: Theme.textOnAccent
                        font.pixelSize: Theme.fontS
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Neue Playlist")
                Accessible.onPressAction: root.askCreate(false)
                HoverHandler { id: newHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.askCreate(false) }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacingL

            // ---------------------------------------------------- playlist list
            Rectangle {
                Layout.preferredWidth: 284
                Layout.fillHeight: true
                radius: Theme.radiusL
                color: Theme.bg2
                border.width: 1
                border.color: Theme.stroke

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6

                    Text {
                        text: qsTr("DEINE PLAYLISTS")
                        color: Theme.textTertiary
                        font.pixelSize: 10
                        font.letterSpacing: 1.6
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                        Layout.leftMargin: 10
                        Layout.topMargin: 6
                        Layout.bottomMargin: 2
                    }

                    ListView {
                        id: playlistList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        activeFocusOnTab: true
                        onActiveFocusChanged: {
                            if (activeFocus) {
                                UiState.focusedList = playlistList
                                if (currentIndex < 0 && count > 0) currentIndex = 0
                            } else if (UiState.focusedList === playlistList) {
                                UiState.focusedList = null
                            }
                        }
                        Keys.onUpPressed: (e) => { root.movePlaylistSelection(-1); e.accepted = true }
                        Keys.onDownPressed: (e) => { root.movePlaylistSelection(1); e.accepted = true }
                        Keys.onReturnPressed: (e) => { root.openSelectedPlaylist(); e.accepted = true }
                        Keys.onEnterPressed: (e) => { root.openSelectedPlaylist(); e.accepted = true }
                        model: root.playlists
                        spacing: 3
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {
                            policy: playlistList.count > 0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                            visible: size < 0.999
                            contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
                        }

                        delegate: PlaylistListRow {
                            onContextRequested: (id, x, y) => root.showPlaylistMenu(id, x, y)
                        }

                        ColumnLayout {
                            anchors.centerIn: parent
                            visible: root.playlists.count === 0
                            spacing: 8
                            Icon { Layout.alignment: Qt.AlignHCenter; name: "playlist"; size: 34; color: Theme.bg4 }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("Noch keine Playlists")
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontS
                                font.family: Theme.fontFamily
                            }
                        }
                    }
                }
            }

            // ---------------------------------------------------- detail
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radiusL
                color: Theme.bg2
                border.width: 1
                border.color: Theme.stroke

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: Theme.spacingS

                    // header
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        Rectangle {
                            implicitWidth: 64; implicitHeight: 64; radius: 16
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0; color: root.hasOpen ? Theme.accent : Theme.bg4 }
                                GradientStop { position: 1; color: root.hasOpen ? Theme.accentAlt : Theme.bg3 }
                            }
                            RoundedImage {
                                anchors.fill: parent
                                radius: 18
                                source: root.currentCoverPath.length > 0
                                        ? "image://cover/" + encodeURIComponent(root.currentCoverPath)
                                          + "?t=" + Player.coverVersion : ""
                                sourceSize: Qt.size(128, 128)
                                visible: root.currentCoverPath.length > 0
                            }
                            Icon {
                                anchors.centerIn: parent
                                visible: root.currentCoverPath.length === 0
                                name: "playlist"
                                size: 24
                                color: root.hasOpen ? Theme.textOnAccent : Theme.textTertiary
                            }
                        }
                        ColumnLayout {
                            spacing: 2
                            Text {
                                Layout.fillWidth: true
                                text: root.hasOpen ? root.currentName : qsTr("Playlist auswählen")
                                elide: Text.ElideRight
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontXL - 2
                                font.weight: Font.DemiBold
                                font.family: Theme.fontFamily
                            }
                            Text {
                                text: root.hasOpen
                                      ? qsTr("%n Titel", "", root.tracks.count) + "  ·  "
                                        + Player.formatTime(root.tracks.totalDurationMs)
                                      : qsTr("Wähle links eine Sammlung oder lege eine neue an.")
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontS
                                font.family: Theme.fontFamily
                            }
                        }
                        Item { Layout.fillWidth: true }
                        PlayButton {
                            visible: root.hasOpen
                            buttonSize: 46
                            iconSize: 18
                            playing: Player.playing
                            onClicked: Player.playing ? Player.togglePlay()
                                                      : Player.playPlaylist(Player.currentPlaylistId)
                        }
                        IconButton {
                            visible: root.hasOpen
                            icon: "plus"; iconSize: 15; buttonSize: 34
                            tooltip: qsTr("Playlist zur Warteschlange")
                            onClicked: Player.enqueuePlaylist(Player.currentPlaylistId)
                        }
                        IconButton {
                            visible: root.hasOpen
                            icon: "duplicates"; iconSize: 15; buttonSize: 34
                            tooltip: qsTr("Playlist duplizieren")
                            onClicked: Player.duplicatePlaylist(Player.currentPlaylistId)
                        }
                        IconButton {
                            visible: root.hasOpen
                            icon: "folder"; iconSize: 15; buttonSize: 34
                            tooltip: qsTr("Playlist als M3U exportieren")
                            onClicked: {
                                exportDialog.targetId = Player.currentPlaylistId
                                exportDialog.selectedFile = root.exportUrlFor(root.currentName)
                                exportDialog.open()
                            }
                        }
                        IconButton {
                            visible: root.hasOpen
                            icon: "edit"; iconSize: 15; buttonSize: 34
                            tooltip: qsTr("Umbenennen")
                            onClicked: root.askRename()
                        }
                        IconButton {
                            visible: root.hasOpen
                            icon: "close"; iconSize: 14; buttonSize: 34
                            iconColor: Theme.danger
                            tooltip: qsTr("Playlist löschen")
                            onClicked: root.askDelete(Player.currentPlaylistId)
                        }
                    }

                    Rectangle { Layout.fillWidth: true; Layout.topMargin: 4; Layout.preferredHeight: 1; color: Theme.stroke }

                    ListView {
                        id: trackList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        property int dragActiveIndex: -1
                        property int dropIndex: -1
                        activeFocusOnTab: true
                        onActiveFocusChanged: {
                            if (activeFocus) {
                                UiState.focusedList = trackList
                                if (currentIndex < 0 && count > 0) currentIndex = 0
                            } else if (UiState.focusedList === trackList) {
                                UiState.focusedList = null
                            }
                        }
                        Keys.onUpPressed: (e) => { root.moveTrackSelection(-1); e.accepted = true }
                        Keys.onDownPressed: (e) => { root.moveTrackSelection(1); e.accepted = true }
                        Keys.onReturnPressed: (e) => { root.playSelectedTrack(); e.accepted = true }
                        Keys.onEnterPressed: (e) => { root.playSelectedTrack(); e.accepted = true }
                        clip: true
                        model: root.tracks
                        spacing: 2
                        boundsBehavior: Flickable.StopAtBounds
                        visible: root.hasOpen
                        ScrollBar.vertical: ScrollBar {
                            policy: trackList.count > 0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                            visible: size < 0.999
                            contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
                        }

                        delegate: PlaylistTrackRow {
                            filterActive: root.tracks.filter.length > 0
                            onContextRequested: (index, path, x, y) =>
                                root.showTrackMenu(index, path, x, y)
                        }

                        ColumnLayout {
                            anchors.centerIn: parent
                            visible: root.hasOpen && root.tracks.count === 0
                            spacing: 8
                            Icon { Layout.alignment: Qt.AlignHCenter; name: "plus"; size: 30; color: Theme.bg4 }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("Noch keine Titel in dieser Playlist")
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontS
                                font.family: Theme.fontFamily
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("In der Bibliothek auf das Playlist-Symbol klicken.")
                                color: Theme.textTertiary
                                font.pixelSize: Theme.fontXS
                                font.family: Theme.fontFamily
                            }
                        }
                    }

                    // placeholder when no playlist is selected
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: !root.hasOpen
                        spacing: 8
                        Item { Layout.fillHeight: true }
                        Icon { Layout.alignment: Qt.AlignHCenter; name: "playlist"; size: 40; color: Theme.bg4 }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Keine Playlist geöffnet")
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontM
                            font.family: Theme.fontFamily
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Wähle links eine Playlist aus.")
                            color: Theme.textTertiary
                            font.pixelSize: Theme.fontS
                            font.family: Theme.fontFamily
                        }
                        Item { Layout.fillHeight: true }
                    }

                    Rectangle {
                        visible: root.hasOpen
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: Theme.stroke
                    }
                    RowLayout {
                        visible: root.hasOpen
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Tipp: Titel aus der Bibliothek über das Playlist-Symbol hinzufügen.")
                            color: Theme.textTertiary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                        }
                        Item { Layout.fillWidth: true }
                    }
                }
            }
        }
    }

    // ------------------------------------------------------------ dialogs
    Popup {
        id: editPopup
        property bool renaming: false
        property bool queueMode: false
        property int targetId: 0
        width: 420
        padding: 24
        modal: true
        onOpened: UiState.modalCount += 1
        onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
        focus: true
        anchors.centerIn: Overlay.overlay
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.strokeStrong
        }
        contentItem: ColumnLayout {
            spacing: Theme.spacingM
            Text {
                Layout.fillWidth: true
                text: editPopup.renaming ? qsTr("Playlist umbenennen") : qsTr("Neue Playlist")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL - 4
                font.weight: Font.DemiBold
                font.family: Theme.fontFamily
            }
            TextField {
                id: nameInput
                Layout.fillWidth: true
                Layout.preferredHeight: 42
                placeholderText: qsTr("Name der Playlist")
                Accessible.name: qsTr("Name der Playlist")
                color: Theme.textPrimary
                leftPadding: 12
                background: Rectangle {
                    radius: Theme.radiusS
                    color: Theme.bg3
                    border.width: 1
                    border.color: nameInput.activeFocus ? Theme.accent : Theme.stroke
                }
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontM
                onAccepted: editPopup.save()
            }
            Row {
                visible: !editPopup.renaming
                spacing: 10
                Rectangle {
                    width: 18; height: 18; radius: 5
                    anchors.verticalCenter: parent.verticalCenter
                    color: editPopup.queueMode ? Theme.accent : "transparent"
                    border.width: 1
                    border.color: editPopup.queueMode ? Theme.accent : Theme.strokeStrong
                    Icon {
                        anchors.centerIn: parent
                        visible: editPopup.queueMode
                        name: "check"; size: 11; color: Theme.textOnAccent
                    }
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("Inhalt der Warteschlange übernehmen")
                    Accessible.checked: editPopup.queueMode
                    Accessible.onPressAction: editPopup.queueMode = !editPopup.queueMode
                    TapHandler { onTapped: editPopup.queueMode = !editPopup.queueMode }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Inhalt der Warteschlange übernehmen")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Item { Layout.fillWidth: true }
                AppButton { text: qsTr("Abbrechen"); tone: 1; onClicked: editPopup.close() }
                AppButton { text: qsTr("Speichern"); tone: 0; onClicked: editPopup.save() }
            }
        }
        function save() {
            var name = nameInput.text.trim()
            if (name.length === 0) return
            if (renaming) {
                Player.renamePlaylist(targetId, name)
            } else if (queueMode) {
                Player.saveQueueAsPlaylist(name)
            } else {
                Player.createPlaylist(name)
            }
            close()
        }
    }

    ContextMenu { id: contextMenu }

    FileDialog {
        id: exportDialog
        property int targetId: 0
        title: qsTr("Playlist exportieren")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "m3u8"
        nameFilters: [qsTr("M3U8 (*.m3u8)")]
        onAccepted: Player.exportPlaylist(targetId, selectedFile)
    }

    Popup {
        id: deletePopup
        property int targetId: 0
        width: 400
        padding: 24
        modal: true
        focus: true
        anchors.centerIn: Overlay.overlay
        closePolicy: Popup.CloseOnEscape
        onOpened: UiState.modalCount += 1
        onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
        background: Rectangle {
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.strokeStrong
        }
        contentItem: ColumnLayout {
            spacing: Theme.spacingM
            Text {
                Layout.fillWidth: true
                text: qsTr("Playlist „%1“ wirklich löschen?").arg(Player.playlistName(deletePopup.targetId))
                wrapMode: Text.WordWrap
                color: Theme.textPrimary
                font.pixelSize: Theme.fontM
                font.family: Theme.fontFamily
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Die Dateien selbst bleiben unberührt.")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                AppButton { text: qsTr("Abbrechen"); tone: 1; onClicked: deletePopup.close() }
                AppButton {
                    text: qsTr("Löschen"); tone: 2
                    onClicked: {
                        Player.deletePlaylist(deletePopup.targetId)
                        deletePopup.close()
                    }
                }
            }
        }
    }
}
