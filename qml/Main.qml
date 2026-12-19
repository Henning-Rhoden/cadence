import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: win
    width: 1400
    height: 880
    minimumWidth: 1020
    minimumHeight: 660
    visible: true
    color: Theme.bg0
    title: Player.hasTrack
           ? (Player.artist.length > 0 ? Player.title + " – " + Player.artist + " · Cadence"
                                       : Player.title + " · Cadence")
           : "Cadence"

    property int page: 0 // 0 now playing … 7 settings
    // A text input owns the keyboard: global single-letter shortcuts would steal the keystrokes.
    readonly property bool typing: activeFocusItem !== null
                                  && (activeFocusItem instanceof TextInput
                                      || activeFocusItem instanceof TextEdit)
    readonly property bool focusedControlTakesSpace: activeFocusItem !== null
                                                     && activeFocusItem.acceptsSpaceKey === true
    readonly property bool shortcutsEnabled: !typing && !UiState.capturingKeys && UiState.modalCount === 0

    Settings {
        id: appSettings
        category: "window"
        property int page: 0
        property int winWidth: 1400
        property int winHeight: 880
        property int winX: -1
        property int winY: -1
    }

    Component.onCompleted: {
        width = Math.max(minimumWidth, appSettings.winWidth)
        height = Math.max(minimumHeight, appSettings.winHeight)
        if (appSettings.winX !== -1 && appSettings.winY !== -1) {
            // Negative coordinates are valid on a monitor left of the primary screen; only
            // restore a position when enough of the window is visible on some screen.
            const screens = Qt.application.screens
            let visible = false
            for (let i = 0; i < screens.length; ++i) {
                const s = screens[i]
                if (appSettings.winX + width > s.virtualX + 40
                        && appSettings.winX < s.virtualX + s.width - 40
                        && appSettings.winY >= s.virtualY - 20
                        && appSettings.winY + 60 < s.virtualY + s.height) {
                    visible = true
                    break
                }
            }
            if (visible) {
                x = appSettings.winX
                y = appSettings.winY
            }
        }
        page = Player.hasStartPage ? Player.startPage : appSettings.page
        if (Player.aboutOnStart)
            aboutDialog.openDialog()
        if (Player.shortcutsOnStart)
            shortcutsDialog.open()
    }

    onClosing: (close) => {
        appSettings.page = page
        appSettings.winWidth = width
        appSettings.winHeight = height
        appSettings.winX = x
        appSettings.winY = y
        if (Player.closeToTray && Player.trayAvailable) {
            close.accepted = false
            win.hide()
        } else {
            // The tray icon's status-notifier registration holds a QEventLoopLocker, so Qt's
            // automatic quit-on-last-window-closed is ignored. Quit explicitly instead.
            Qt.quit()
        }
    }

    onPageChanged: {
        appSettings.page = page
        // Do not leave focus inside a now-hidden list or search field: global shortcuts
        // (volume, transport) would otherwise stay disabled or be applied twice.
        UiState.focusedList = null
        stage.forceActiveFocus()
    }

    // ------------------------------------------------------------ layout
    RowLayout {
        anchors.fill: parent
        spacing: 0

        Sidebar {
            z: 1 // keeps the compact rail's tooltips above the page content
            Layout.fillHeight: true
            page: win.page
            compact: win.width < 1080
            onPageSelected: (i) => win.page = i
            onAddFolder: folderDialog.open()
            onOpenFiles: fileDialog.open()
            onImportPlaylist: importDialog.open()
            onExportPlaylist: exportDialog.open()
            onRescan: Player.rescanLibrary()
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            AppHeader {
                Layout.fillWidth: true
                page: win.page
                onAboutRequested: aboutDialog.openDialog()
            }

            Item {
                id: stage
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0; color: Theme.bgDeep }
                        GradientStop { position: 1; color: Theme.bg0 }
                    }
                }

                component Page: Item {
                    required property int idx
                    anchors.fill: parent
                    opacity: win.page === idx ? 1 : 0
                    visible: opacity > 0.01
                    transform: Translate {
                        y: win.page === idx ? 0 : 14
                        Behavior on y {
                            NumberAnimation { duration: Theme.durSlow; easing.type: Theme.easeOut }
                        }
                    }
                    Behavior on opacity { NumberAnimation { duration: Theme.durBase } }
                }

                Page {
                    idx: 0
                    NowPlayingView {
                        anchors.fill: parent
                        onAddFolderRequested: folderDialog.open()
                        onOpenFilesRequested: fileDialog.open()
                        onQueueRequested: win.page = 1
                    }
                }
                Page {
                    idx: 1
                    QueueView {
                        anchors.fill: parent
                        onBrowseRequested: win.page = 2
                    }
                }
                Page {
                    idx: 2
                    LibraryView {
                        id: libraryView
                        anchors.fill: parent
                        onAddFolderRequested: folderDialog.open()
                    }
                }
                Page { idx: 3; PlaylistsView { anchors.fill: parent } }
                Page { idx: 4; SmartPlaylistsPanel { anchors.fill: parent } }
                Page { idx: 5; RadioView { anchors.fill: parent } }
                Page { idx: 6; PodcastView { anchors.fill: parent } }
                Page {
                    idx: 7
                    SettingsView {
                        anchors.fill: parent
                        onAboutRequested: aboutDialog.openDialog()
                        onShortcutsRequested: shortcutsDialog.open()
                    }
                }

                DropArea {
                    anchors.fill: parent
                    onDropped: (d) => { if (d.hasUrls) Player.openFiles(d.urls) }
                    Rectangle {
                        anchors.fill: parent
                        color: Theme.accentWash
                        visible: parent.containsDrag
                        border.color: Theme.accent
                        border.width: 2
                        radius: Theme.radiusL
                        Text {
                            anchors.centerIn: parent
                            text: qsTr("Zum Abspielen loslassen")
                            color: Theme.textPrimary
                            font.pixelSize: Theme.fontXL
                            font.family: Theme.fontFamily
                        }
                    }
                }
            }

            PlayerBar {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.playerBarHeight
                onCoverClicked: win.page = 0
                onQueueRequested: win.page = 1
                onLyricsRequested: lyricsDialog.open()
            }
        }
    }

    Toast { id: toast }
    Connections {
        target: Player
        function onNotify(m) { toast.show(m) }
    }

    AboutDialog { id: aboutDialog }
    LyricsDialog { id: lyricsDialog }
    ShortcutsDialog { id: shortcutsDialog }

    // ------------------------------------------------------------ dialogs
    FolderDialog {
        id: folderDialog
        title: qsTr("Musikordner wählen")
        onAccepted: {
            Player.addFolder(selectedFolder)
            win.page = 2
        }
    }
    FileDialog {
        id: fileDialog
        title: qsTr("Audiodateien öffnen")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Audio (*.mp3 *.flac *.wav *.aac *.ogg *.oga *.opus *.m4a *.wv *.aif *.aiff *.wma *.ape *.mpc *.dsf *.dff)")]
        onAccepted: Player.openFiles(selectedFiles)
    }
    FileDialog {
        id: importDialog
        title: qsTr("Playlist importieren")
        nameFilters: [qsTr("Playlists (*.m3u *.m3u8 *.cue)")]
        onAccepted: {
            Player.importPlaylist(selectedFile)
            win.page = 3
        }
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Warteschlange exportieren")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("M3U8 (*.m3u8)")]
        defaultSuffix: "m3u8"
        onAccepted: Player.exportQueue(selectedFile)
    }

    // ------------------------------------------------------------ shortcuts
    // Sequences come from the Keymap singleton, so the shortcuts dialog can reassign them.
    Shortcut {
        sequence: Keymap.sequence("play")
        enabled: win.shortcutsEnabled
                 && !(win.focusedControlTakesSpace && Keymap.sequence("play") === "Space")
        onActivated: Player.togglePlay()
    }
    Shortcut {
        sequence: Keymap.sequence("seekBack")
        enabled: win.shortcutsEnabled && !libraryView.gridFocused
        onActivated: Player.seekMs(Player.positionMs - 5000)
    }
    Shortcut {
        sequence: Keymap.sequence("seekFwd")
        enabled: win.shortcutsEnabled && !libraryView.gridFocused
        onActivated: Player.seekMs(Player.positionMs + 5000)
    }
    Shortcut {
        sequence: Keymap.sequence("volUp")
        enabled: win.shortcutsEnabled && !UiState.listFocused
        onActivated: Player.volume = Player.volume + 0.05
    }
    Shortcut {
        sequence: Keymap.sequence("volDown")
        enabled: win.shortcutsEnabled && !UiState.listFocused
        onActivated: Player.volume = Player.volume - 0.05
    }
    Shortcut { sequence: Keymap.sequence("mute"); enabled: win.shortcutsEnabled; onActivated: Player.toggleMute() }
    Shortcut { sequence: Keymap.sequence("next"); enabled: win.shortcutsEnabled; onActivated: Player.next() }
    Shortcut { sequence: Keymap.sequence("previous"); enabled: win.shortcutsEnabled; onActivated: Player.previous() }
    Shortcut {
        sequence: Keymap.sequence("shuffle")
        enabled: win.shortcutsEnabled
        onActivated: Player.shuffle = !Player.shuffle
    }
    Shortcut { sequence: Keymap.sequence("repeat"); enabled: win.shortcutsEnabled; onActivated: Player.cycleRepeat() }
    Shortcut { sequence: Keymap.sequence("openFiles"); enabled: win.shortcutsEnabled; onActivated: fileDialog.open() }
    Shortcut {
        sequence: Keymap.sequence("search")
        enabled: win.shortcutsEnabled
        onActivated: { win.page = 2; libraryView.focusSearch() }
    }
    Shortcut { sequence: Keymap.sequence("rescan"); enabled: win.shortcutsEnabled; onActivated: Player.rescanLibrary() }
    Shortcut { sequence: Keymap.sequence("about"); enabled: win.shortcutsEnabled; onActivated: aboutDialog.openDialog() }
    Shortcut {
        sequence: Keymap.sequence("shortcuts")
        enabled: win.shortcutsEnabled
        onActivated: shortcutsDialog.open()
    }
    Shortcut { sequence: Keymap.sequence("page0"); enabled: win.shortcutsEnabled; onActivated: win.page = 0 }
    Shortcut { sequence: Keymap.sequence("page1"); enabled: win.shortcutsEnabled; onActivated: win.page = 1 }
    Shortcut { sequence: Keymap.sequence("page2"); enabled: win.shortcutsEnabled; onActivated: win.page = 2 }
    Shortcut { sequence: Keymap.sequence("page3"); enabled: win.shortcutsEnabled; onActivated: win.page = 3 }
    Shortcut { sequence: Keymap.sequence("page4"); enabled: win.shortcutsEnabled; onActivated: win.page = 4 }
    Shortcut { sequence: Keymap.sequence("page5"); enabled: win.shortcutsEnabled; onActivated: win.page = 5 }
    Shortcut { sequence: Keymap.sequence("page6"); enabled: win.shortcutsEnabled; onActivated: win.page = 6 }
    Shortcut { sequence: Keymap.sequence("page7"); enabled: win.shortcutsEnabled; onActivated: win.page = 7 }
}
