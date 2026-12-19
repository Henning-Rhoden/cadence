import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var lib: Player.library
    readonly property bool isNarrow: width < 1000
    readonly property bool gridFocused: groupGrid.activeFocus
    readonly property int gridColumns: Math.max(2, Math.floor((width - Theme.pagePadding * 2) / 176))
    property int drilldownFrom: -1
    property bool selectMode: false
    property var selectedPaths: []
    signal addFolderRequested()

    function focusSearch() { search.focusInput() }
    function selectView(index) {
        root.drilldownFrom = -1
        root.lib.view = index
        if (index !== 0)
            root.lib.query = search.text
    }
    function folderSubtitle() {
        const folders = Math.max(0, root.lib.count - root.lib.totalCount)
        const tracks = root.lib.totalCount
        if (folders > 0 && tracks > 0)
            return qsTr("%1 Ordner · %2 Titel").arg(folders).arg(tracks)
        if (folders > 0)
            return qsTr("%n Ordner", "", folders)
        return qsTr("%n Titel", "", tracks)
    }

    function openGroup(name, subtitle) {
        if (root.lib.view === 1) {
            root.drilldownFrom = 1
            search.text = ""
            root.lib.openAlbum(name, subtitle || "")
        } else if (root.lib.view === 2) {
            root.drilldownFrom = 2
            search.text = ""
            root.lib.openArtist(name)
        } else {
            search.text = name
            root.lib.query = name
        }
    }
    function playGroup(name, subtitle) {
        root.openGroup(name, subtitle)
        Player.playLibraryRow(0)
    }
    function drilldownDetail() {
        var parts = []
        if (root.lib.drilldownSubtitle.length > 0)
            parts.push(root.lib.drilldownSubtitle)
        parts.push(root.lib.totalCount === 1 ? qsTr("1 Titel")
                                             : qsTr("%1 Titel").arg(root.lib.totalCount))
        if (root.lib.drilldownDurationMs > 0)
            parts.push(Player.formatTime(root.lib.drilldownDurationMs))
        return parts.join("  ·  ")
    }
    function toggleSelectMode() {
        selectMode = !selectMode
        if (!selectMode)
            selectedPaths = []
    }
    function toggleSelection(row, path) {
        var next = selectedPaths.slice()
        const at = next.indexOf(path)
        if (at >= 0)
            next.splice(at, 1)
        else
            next.push(path)
        selectedPaths = next
    }
    function clearSelection() {
        selectedPaths = []
    }
    function selectAllLoaded() {
        selectedPaths = root.lib.loadedPaths()
    }
    function requestRemoveRoot(path) {
        removeRootPopup.path = path
        removeRootPopup.open()
    }
    function leaveGroup() {
        const back = root.drilldownFrom > 0 ? root.drilldownFrom : 1
        root.drilldownFrom = -1
        search.text = ""
        root.lib.closeDrilldown()
        root.lib.view = back
    }
    function moveGridSelection(dx, dy) {
        if (groupGrid.count === 0)
            return
        const cols = Math.max(1, root.gridColumns)
        var current = groupGrid.currentIndex < 0 ? 0 : groupGrid.currentIndex
        if (dx !== 0) {
            const col = current % cols
            if ((dx < 0 && col === 0) || (dx > 0 && col === cols - 1))
                return
        }
        const next = Math.max(0, Math.min(groupGrid.count - 1, current + dx + dy * cols))
        groupGrid.currentIndex = next
        groupGrid.positionViewAtIndex(next, GridView.Contain)
    }
    function moveSongSelection(delta) {
        if (songList.count === 0)
            return
        var base = songList.currentIndex < 0
                   ? (delta > 0 ? -1 : songList.count) : songList.currentIndex
        var next = Math.max(0, Math.min(songList.count - 1, base + delta))
        songList.currentIndex = next
        songList.positionViewAtIndex(next, ListView.Contain)
    }
    function showMenu(items, x, y) {
        contextMenu.items = items
        contextMenu.openAt(x, y)
    }
    function showSongMenu(row, path, rating, x, y) {
        const inSelection = root.selectedPaths.indexOf(path) >= 0
        const batch = inSelection && root.selectedPaths.length > 1 ? root.selectedPaths : [path]
        const items = [
            { type: "item", label: qsTr("Abspielen"), icon: "play",
              action: () => Player.playLibraryRow(row) },
            { type: "item", label: qsTr("Als Nächstes"), icon: "next",
              action: () => Player.playNextPath(path) },
            { type: "item", label: qsTr("Zur Warteschlange"), icon: "plus",
              action: () => batch.length > 1 ? Player.enqueuePaths(batch) : Player.enqueueLibraryRow(row) },
            { type: "item", label: qsTr("Zu Playlist hinzufügen"), icon: "playlist",
              action: () => {
                  batchPicker.paths = batch
                  batchPicker.openNear(x, y)
              } },
            { type: "item", label: inSelection ? qsTr("Auswahl aufheben") : qsTr("Auswählen"),
              icon: "check",
              action: () => {
                  if (!root.selectMode)
                      root.selectMode = true
                  root.toggleSelection(row, path)
              } },
            { type: "sep" },
            { type: "item", label: batch.length > 1 ? qsTr("Tags für %1 Titel bearbeiten…").arg(batch.length)
                                                        : qsTr("Tags bearbeiten…"), icon: "edit",
              action: () => tagEditDialog.openFor(batch) },
            { type: "rating", value: rating,
              onRated: (v) => Player.setPathsRating(batch, v) },
            { type: "sep" },
            { type: "item", label: qsTr("Eigenschaften…"), icon: "info",
              action: () => infoDialog.openFor(path) },
            { type: "item", label: qsTr("Im Ordner zeigen"), icon: "folder",
              action: () => UiState.revealInFolder(path) }
        ]
        showMenu(items, x, y)
    }
    function showGroupMenu(name, subtitle, path, x, y) {
        const items = [
            { type: "item", label: qsTr("Öffnen"), icon: "library",
              action: () => root.openGroup(name, subtitle) },
            { type: "sep" },
            { type: "item", label: qsTr("Abspielen"), icon: "play",
              action: () => root.playGroup(name, subtitle) },
            { type: "item", label: qsTr("Zufällig abspielen"), icon: "shuffle",
              action: () => {
                  root.openGroup(name, subtitle)
                  Player.shuffle = true
                  Player.playLibraryRow(0)
              } },
            { type: "item", label: qsTr("Zur Warteschlange"), icon: "plus",
              action: () => { root.openGroup(name, subtitle); Player.enqueueAllLibrary() } }
        ]
        if (path.length > 0)
            items.push({ type: "sep" },
                       { type: "item", label: qsTr("Im Ordner zeigen"), icon: "folder",
                         action: () => UiState.revealInFolder(path) })
        showMenu(items, x, y)
    }
    function playSelectedSong() {
        if (root.lib.view === 0 && songList.currentIndex >= 0)
            Player.playLibraryRow(songList.currentIndex)
        else if (groupGrid.currentItem)
            root.openGroup(groupGrid.currentItem.title, groupGrid.currentItem.subtitle)
    }
    function moveFolderSelection(delta) {
        if (folderList.count === 0)
            return
        var base = folderList.currentIndex < 0
                   ? (delta > 0 ? -1 : folderList.count) : folderList.currentIndex
        var next = Math.max(0, Math.min(folderList.count - 1, base + delta))
        folderList.currentIndex = next
        folderList.positionViewAtIndex(next, ListView.Contain)
    }
    function playSelectedFolderItem() {
        if (folderList.currentIndex < 0)
            return
        if (root.lib.openFolderRow(folderList.currentIndex))
            return
        Player.playLibraryRow(folderList.currentIndex)
    }
    function openFolder(path) {
        if (path.length > 0)
            root.lib.enterFolder(path)
    }
    function playFolder(path) {
        if (path.length === 0)
            return
        Player.playLibraryFolder(path)
    }
    function showFolderMenu(path, x, y) {
        const items = [
            { type: "item", label: qsTr("Öffnen"), icon: "folder",
              action: () => root.openFolder(path) },
            { type: "sep" },
            { type: "item", label: qsTr("Abspielen"), icon: "play",
              action: () => root.playFolder(path) },
            { type: "item", label: qsTr("Zur Warteschlange"), icon: "plus",
              action: () => { root.openFolder(path); Player.enqueueAllLibrary() } },
            { type: "sep" },
            { type: "item", label: qsTr("Im Ordner zeigen"), icon: "folder",
              action: () => UiState.revealInFolder(path) }
        ]
        showMenu(items, x, y)
    }

    Connections {
        target: root.lib
        function onViewChanged() {
            songList.currentIndex = -1
            groupGrid.currentIndex = -1
            folderList.currentIndex = -1
            if (root.lib.view !== 0)
                root.drilldownFrom = -1
        }
        function onFolderChanged() {
            folderList.currentIndex = -1
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacingM

        // ------------------------------------------------ header
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingS

            PageTitle {
                eyebrow: root.lib.drilldown
                         ? (root.drilldownFrom === 2 ? qsTr("Künstler") : qsTr("Album"))
                         : (root.lib.view === 3 ? qsTr("Ordner") : qsTr("Sammlung"))
                title: root.lib.drilldown
                       ? root.lib.drilldownTitle
                       : (root.lib.view === 3 ? root.lib.folderTitle : qsTr("Bibliothek"))
                subtitle: root.lib.scanning
                          ? qsTr("Durchsuche … %1 Dateien").arg(root.lib.scanned)
                          : root.lib.drilldown
                            ? root.drilldownDetail()
                            : root.lib.view === 1
                              ? (root.lib.totalCount === 1 ? qsTr("1 Album")
                                                           : qsTr("%1 Alben").arg(root.lib.totalCount))
                              : root.lib.view === 2
                                ? qsTr("%n Künstler", "", root.lib.totalCount)
                                : root.lib.view === 3
                                  ? (root.lib.folderPath.length === 0
                                     ? qsTr("%n Ordner", "", root.lib.totalCount)
                                     : root.folderSubtitle())
                                  : qsTr("%n Titel", "", root.lib.totalCount)
            }
            Item { Layout.fillWidth: true }

            SearchField {
                id: search
                Layout.preferredWidth: Math.min(280, root.width * 0.28)
                placeholder: root.lib.drilldown
                             ? qsTr("Im Album suchen …")
                             : (root.lib.view === 3 ? qsTr("Im Ordner suchen …")
                                                    : qsTr("Titel, Künstler, Album …"))
                onTextChanged: searchDebounce.restart()
                onCancelled: {
                    searchDebounce.stop()
                    search.text = ""
                    root.lib.query = ""
                    if (root.lib.view === 0)
                        songList.forceActiveFocus()
                    else if (root.lib.view === 3)
                        folderList.forceActiveFocus()
                    else
                        groupGrid.forceActiveFocus()
                }
                Timer { id: searchDebounce; interval: 120; onTriggered: root.lib.query = search.text }
            }

            LibrarySortMenu {
                visible: (root.lib.view === 0 || root.lib.view === 3) && !root.lib.drilldown
                sortKey: root.lib.sortKey
                descending: root.lib.sortDescending
                narrow: root.isNarrow
                onSortKeyPicked: (key) => root.lib.sortKey = key
                onDescendingToggled: root.lib.sortDescending = !root.lib.sortDescending
            }

            IconButton {
                icon: "duplicates"
                iconSize: 16
                buttonSize: 36
                tooltip: qsTr("Dubletten suchen")
                onClicked: duplicatesDialog.openDialog()
            }
            IconButton {
                icon: "folder"
                iconSize: 16
                buttonSize: 36
                tooltip: qsTr("Musikordner hinzufügen")
                onClicked: root.addFolderRequested()
            }
            IconButton {
                icon: "check"
                iconSize: 16
                buttonSize: 36
                tooltip: root.selectMode ? qsTr("Auswahl beenden") : qsTr("Mehrfachauswahl")
                onClicked: root.toggleSelectMode()
            }
            IconButton {
                icon: "library"
                iconSize: 16
                buttonSize: 36
                tooltip: qsTr("Bibliothek neu einlesen")
                onClicked: Player.rescanLibrary()
            }
            IconButton {
                visible: root.lib.scanning
                icon: "close"
                iconSize: 15
                buttonSize: 36
                tooltip: qsTr("Scan abbrechen")
                onClicked: root.lib.cancelScan()
            }
        }

        // ------------------------------------------------ view switch + roots
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingM

            Rectangle {
                visible: root.lib.drilldown
                implicitHeight: 38
                implicitWidth: backRow.implicitWidth + 24
                radius: Theme.radiusM
                color: backHover.hovered ? Theme.bg3 : Theme.bgGlass
                border.width: 1
                border.color: backHover.hovered ? Theme.strokeStrong : Theme.stroke
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Row {
                    id: backRow
                    anchors.centerIn: parent
                    spacing: 6
                    Icon { name: "back"; size: 13; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        text: root.drilldownFrom === 2 ? qsTr("Künstler") : qsTr("Alben")
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Zurück zu %1").arg(root.drilldownFrom === 2 ? qsTr("Künstlern") : qsTr("Alben"))
                Accessible.onPressAction: root.leaveGroup()
                HoverHandler { id: backHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.leaveGroup() }
            }

            Rectangle {
                visible: root.lib.view === 3 && root.lib.folderPath.length > 0
                implicitHeight: 38
                implicitWidth: folderBackRow.implicitWidth + 24
                radius: Theme.radiusM
                color: folderBackHover.hovered ? Theme.bg3 : Theme.bgGlass
                border.width: 1
                border.color: folderBackHover.hovered ? Theme.strokeStrong : Theme.stroke
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Row {
                    id: folderBackRow
                    anchors.centerIn: parent
                    spacing: 6
                    Icon { name: "back"; size: 13; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        text: qsTr("Übergeordnet")
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Übergeordneten Ordner öffnen")
                Accessible.onPressAction: root.lib.leaveFolder()
                HoverHandler { id: folderBackHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.lib.leaveFolder() }
            }

            Rectangle {
                visible: !root.lib.drilldown
                implicitHeight: 38
                implicitWidth: viewRow.implicitWidth + 8
                radius: Theme.radiusM
                color: Theme.bgGlass
                border.width: 1
                border.color: Theme.stroke

                Row {
                    id: viewRow
                    anchors.centerIn: parent
                    spacing: 2
                    Repeater {
                        model: [qsTr("Titel"), qsTr("Alben"), qsTr("Künstler"), qsTr("Ordner")]
                        Rectangle {
                            required property int index
                            required property string modelData
                            width: viewLabel.implicitWidth + 26
                            height: 30
                            radius: Theme.radiusS
                            color: root.lib.view === index ? Theme.accentSoft : "transparent"
                            Behavior on color { ColorAnimation { duration: Theme.durFast } }
                            Text {
                                id: viewLabel
                                anchors.centerIn: parent
                                text: modelData
                                color: root.lib.view === index ? Theme.accent : Theme.textSecondary
                                font.pixelSize: Theme.fontS
                                font.weight: root.lib.view === index ? Font.Medium : Font.Normal
                                font.family: Theme.fontFamily
                            }
                            Accessible.role: Accessible.PageTab
                            Accessible.name: modelData
                            Accessible.selected: root.lib.view === index
                            Accessible.onPressAction: root.selectView(index)
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: root.selectView(index) }
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            LibraryRootChips {
                roots: root.lib.roots
                activeRoot: root.lib.rootFilter
                Layout.maximumWidth: root.isNarrow ? root.width * 0.42 : root.width * 0.5
                onFilterRequested: (path) => root.lib.rootFilter = path
                onRemoveRequested: (path) => root.requestRemoveRoot(path)
            }
        }

        // ------------------------------------------------ selection actions
        Rectangle {
            visible: root.selectMode
            Layout.fillWidth: true
            implicitHeight: 44
            radius: Theme.radiusM
            color: Theme.bgGlass
            border.width: 1
            border.color: Theme.stroke
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                spacing: Theme.spacingS
                Text {
                    text: root.selectedPaths.length === 0
                          ? qsTr("Titel auswählen")
                          : qsTr("%1 ausgewählt").arg(root.selectedPaths.length)
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                AppButton {
                    text: qsTr("Alle")
                    tone: 1
                    buttonHeight: 30
                    onClicked: root.selectAllLoaded()
                }
                Item { Layout.fillWidth: true }
                AppButton {
                    text: qsTr("Tags")
                    icon: "edit"
                    tone: 1
                    buttonHeight: 30
                    enabled: root.selectedPaths.length > 0
                    onClicked: tagEditDialog.openFor(root.selectedPaths)
                }
                AppButton {
                    text: qsTr("Warteschlange")
                    icon: "plus"
                    tone: 1
                    buttonHeight: 30
                    enabled: root.selectedPaths.length > 0
                    onClicked: Player.enqueuePaths(root.selectedPaths)
                }
                AppButton {
                    id: batchPlaylistButton
                    text: qsTr("Playlist")
                    icon: "playlist"
                    tone: 1
                    buttonHeight: 30
                    enabled: root.selectedPaths.length > 0
                    onClicked: {
                        batchPicker.paths = root.selectedPaths
                        const pos = batchPlaylistButton.mapToItem(null, batchPlaylistButton.width / 2,
                                                                 batchPlaylistButton.height)
                        batchPicker.openNear(pos.x, pos.y)
                    }
                }
                IconButton {
                    icon: "close"
                    iconSize: 14
                    buttonSize: 30
                    tooltip: qsTr("Auswahl beenden")
                    onClicked: root.toggleSelectMode()
                }
            }
        }

        // ------------------------------------------------ album/artist actions
        RowLayout {
            visible: root.lib.drilldown
            Layout.fillWidth: true
            spacing: Theme.spacingS
            AppButton {
                text: qsTr("Abspielen")
                icon: "play"
                onClicked: Player.playLibraryRow(0)
            }
            AppButton {
                text: qsTr("Zufällig")
                icon: "shuffle"
                tone: 1
                onClicked: {
                    Player.shuffle = true
                    Player.playLibraryRow(0)
                }
            }
            AppButton {
                text: qsTr("Einreihen")
                icon: "plus"
                tone: 1
                onClicked: Player.enqueueAllLibrary()
            }
            Item { Layout.fillWidth: true }
        }

        // ------------------------------------------------ scan progress
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.lib.scanning ? 2 : 0
            Behavior on Layout.preferredHeight { NumberAnimation { duration: Theme.durBase } }
            color: Theme.bg3
            clip: true
            Rectangle {
                width: 140
                height: parent.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 0.5; color: Theme.accent }
                    GradientStop { position: 1; color: "transparent" }
                }
                SequentialAnimation on x {
                    running: root.lib.scanning
                    loops: Animation.Infinite
                    NumberAnimation { from: -140; to: root.width; duration: 1300; easing.type: Easing.InOutQuad }
                }
            }
        }

        // ------------------------------------------------ songs / albums / artists
        Item {
            id: listHost
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: songList
                anchors.fill: parent
                visible: root.lib.view === 0
                property bool selectMode: root.selectMode
                activeFocusOnTab: true
                onActiveFocusChanged: {
                    if (activeFocus) {
                        UiState.focusedList = songList
                        if (currentIndex < 0 && count > 0) currentIndex = 0
                    } else if (UiState.focusedList === songList) {
                        UiState.focusedList = null
                    }
                }
                Keys.onUpPressed: (e) => { root.moveSongSelection(-1); e.accepted = true }
                Keys.onDownPressed: (e) => { root.moveSongSelection(1); e.accepted = true }
                Keys.onReturnPressed: (e) => { root.playSelectedSong(); e.accepted = true }
                Keys.onEnterPressed: (e) => { root.playSelectedSong(); e.accepted = true }
                clip: true
                model: root.lib
                spacing: 2
                cacheBuffer: 700
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    policy: songList.count > 0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                    visible: size < 0.999
                    contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
                }

                delegate: LibrarySongRow {
                    selected: root.selectedPaths.indexOf(path) >= 0
                    onGroupRequested: (name, subtitle) => root.openGroup(name, subtitle)
                    onSelectionToggled: (row, path) => root.toggleSelection(row, path)
                    onContextRequested: (row, path, rating, x, y) =>
                        root.showSongMenu(row, path, rating, x, y)
                }
            }

            ListView {
                id: folderList
                anchors.fill: parent
                visible: root.lib.view === 3
                property bool selectMode: root.selectMode
                activeFocusOnTab: true
                onActiveFocusChanged: {
                    if (activeFocus) {
                        UiState.focusedList = folderList
                        if (currentIndex < 0 && count > 0) currentIndex = 0
                    } else if (UiState.focusedList === folderList) {
                        UiState.focusedList = null
                    }
                }
                Keys.onUpPressed: (e) => { root.moveFolderSelection(-1); e.accepted = true }
                Keys.onDownPressed: (e) => { root.moveFolderSelection(1); e.accepted = true }
                Keys.onReturnPressed: (e) => { root.playSelectedFolderItem(); e.accepted = true }
                Keys.onEnterPressed: (e) => { root.playSelectedFolderItem(); e.accepted = true }
                clip: true
                model: root.lib
                spacing: 2
                cacheBuffer: 700
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    policy: folderList.count > 0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                    visible: size < 0.999
                    contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
                }
                delegate: Item {
                    id: folderDelegate
                    required property int index
                    required property string title
                    required property string subtitle
                    required property string path
                    required property var duration
                    required property int rating
                    required property bool isGroup
                    required property int trackCount
                    required property string cover
                    width: folderList.width
                    height: 54
                    LibraryFolderRow {
                        anchors.fill: parent
                        visible: folderDelegate.isGroup
                        ownerList: folderList
                        index: folderDelegate.index
                        title: folderDelegate.title
                        subtitle: folderDelegate.subtitle
                        path: folderDelegate.path
                        trackCount: folderDelegate.trackCount
                        cover: folderDelegate.cover
                        onOpenRequested: (p) => root.openFolder(p)
                        onPlayRequested: (p) => root.playFolder(p)
                        onContextRequested: (p, x, y) => root.showFolderMenu(p, x, y)
                    }
                    LibrarySongRow {
                        anchors.fill: parent
                        visible: !folderDelegate.isGroup
                        ownerList: folderList
                        index: folderDelegate.index
                        title: folderDelegate.title
                        subtitle: folderDelegate.subtitle
                        path: folderDelegate.path
                        duration: folderDelegate.duration
                        rating: folderDelegate.rating
                        isGroup: false
                        trackCount: folderDelegate.trackCount
                        selected: root.selectedPaths.indexOf(folderDelegate.path) >= 0
                        onGroupRequested: (name, subtitle) => root.openGroup(name, subtitle)
                        onSelectionToggled: (row, path) => root.toggleSelection(row, path)
                        onContextRequested: (row, path, rating, x, y) =>
                            root.showSongMenu(row, path, rating, x, y)
                    }
                }
            }

            GridView {
                id: groupGrid
                anchors.fill: parent
                visible: root.lib.view === 1 || root.lib.view === 2
                activeFocusOnTab: true
                onActiveFocusChanged: {
                    if (activeFocus) {
                        UiState.focusedList = groupGrid
                        if (currentIndex < 0 && count > 0) currentIndex = 0
                    } else if (UiState.focusedList === groupGrid) {
                        UiState.focusedList = null
                    }
                }
                Keys.onLeftPressed: (e) => { root.moveGridSelection(-1, 0); e.accepted = true }
                Keys.onRightPressed: (e) => { root.moveGridSelection(1, 0); e.accepted = true }
                Keys.onUpPressed: (e) => { root.moveGridSelection(0, -1); e.accepted = true }
                Keys.onDownPressed: (e) => { root.moveGridSelection(0, 1); e.accepted = true }
                Keys.onReturnPressed: (e) => { root.playSelectedSong(); e.accepted = true }
                Keys.onEnterPressed: (e) => { root.playSelectedSong(); e.accepted = true }
                clip: true
                model: root.lib
                cellWidth: width / root.gridColumns
                cellHeight: cellWidth + 68
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    policy: groupGrid.count > 0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                    visible: size < 0.999
                    contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
                }

                delegate: LibraryGroupCard {
                    viewMode: root.lib.view
                    onGroupRequested: (name, subtitle) => root.openGroup(name, subtitle)
                    onPlayRequested: (name, subtitle) => root.playGroup(name, subtitle)
                    onContextRequested: (name, subtitle, path, x, y) =>
                        root.showGroupMenu(name, subtitle, path, x, y)
                }
            }

            LibraryEmptyState {
                anchors.centerIn: parent
                filtered: root.lib.query.length > 0
                visible: root.lib.count === 0 && !root.lib.scanning
                         && !(root.lib.view === 3 && root.lib.folderPath.length > 0)
                onAddFolderRequested: root.addFolderRequested()
            }
            Text {
                anchors.centerIn: parent
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                visible: root.lib.count === 0 && !root.lib.scanning
                         && root.lib.view === 3 && root.lib.folderPath.length > 0
                text: root.lib.query.length > 0 ? qsTr("Keine Treffer in diesem Ordner.")
                                                : qsTr("Dieser Ordner enthält keine Titel.")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }

            ContextMenu { id: contextMenu }
            DuplicateDialog { id: duplicatesDialog }
            TagEditDialog { id: tagEditDialog }
            TrackInfoDialog { id: infoDialog }
            PlaylistPicker {
                id: batchPicker
                paths: []
                onPicked: (id) => {
                    Player.addPathsToPlaylist(paths, id)
                    root.clearSelection()
                }
            }

            Popup {
                id: removeRootPopup
                property string path: ""
                width: 400
                padding: 24
                modal: true
                focus: true
                onOpened: UiState.modalCount += 1
                onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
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
                        text: qsTr("Ordner aus der Bibliothek entfernen?")
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontM
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                    }
                    Text {
                        Layout.fillWidth: true
                        text: removeRootPopup.path
                        elide: Text.ElideMiddle
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Die Dateien selbst bleiben unberührt. Bewertungen und Wiedergabezähler dieses Ordners gehen verloren.")
                        wrapMode: Text.WordWrap
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        AppButton { text: qsTr("Abbrechen"); tone: 1; onClicked: removeRootPopup.close() }
                        AppButton {
                            text: qsTr("Entfernen"); tone: 2
                            onClicked: {
                                Player.removeLibraryRoot(removeRootPopup.path)
                                removeRootPopup.close()
                            }
                        }
                    }
                }
            }
        }
    }
}
