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
    title: Player.hasTrack ? Player.title + " – " + Player.artist + " · Cadence" : "Cadence"

    property int page: 0 // 0 now playing … 7 settings
    readonly property bool typing: activeFocusItem !== null && activeFocusItem.hasOwnProperty("cursorPosition")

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
        if (appSettings.winX >= 0 && appSettings.winY >= 0) {
            x = appSettings.winX
            y = appSettings.winY
        }
        page = Player.startPage > 0 ? Player.startPage : appSettings.page
        if (Player.aboutOnStart)
            aboutDialog.openDialog()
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
    Shortcut { sequence: "Space"; enabled: !win.typing; onActivated: Player.togglePlay() }
    Shortcut { sequence: "Left"; enabled: !win.typing && !libraryView.gridFocused; onActivated: Player.seekMs(Player.positionMs - 5000) }
    Shortcut { sequence: "Right"; enabled: !win.typing && !libraryView.gridFocused; onActivated: Player.seekMs(Player.positionMs + 5000) }
    Shortcut { sequence: "Up"; enabled: !win.typing && !UiState.listFocused; onActivated: Player.volume = Player.volume + 0.05 }
    Shortcut { sequence: "Down"; enabled: !win.typing && !UiState.listFocused; onActivated: Player.volume = Player.volume - 0.05 }
    Shortcut { sequence: "M"; enabled: !win.typing; onActivated: Player.toggleMute() }
    Shortcut { sequence: "N"; enabled: !win.typing; onActivated: Player.next() }
    Shortcut { sequence: "P"; enabled: !win.typing; onActivated: Player.previous() }
    Shortcut { sequence: "S"; enabled: !win.typing; onActivated: Player.shuffle = !Player.shuffle }
    Shortcut { sequence: "R"; enabled: !win.typing; onActivated: Player.cycleRepeat() }
    Shortcut { sequence: "Ctrl+O"; enabled: !win.typing; onActivated: fileDialog.open() }
    Shortcut { sequence: "Ctrl+F"; enabled: !win.typing; onActivated: { win.page = 2; libraryView.focusSearch() } }
    Shortcut { sequence: "Ctrl+Shift+R"; enabled: !win.typing; onActivated: Player.rescanLibrary() }
    Shortcut { sequence: "F1"; onActivated: aboutDialog.openDialog() }
    Shortcut { sequence: "1"; enabled: !win.typing; onActivated: win.page = 0 }
    Shortcut { sequence: "2"; enabled: !win.typing; onActivated: win.page = 1 }
    Shortcut { sequence: "3"; enabled: !win.typing; onActivated: win.page = 2 }
    Shortcut { sequence: "4"; enabled: !win.typing; onActivated: win.page = 3 }
    Shortcut { sequence: "5"; enabled: !win.typing; onActivated: win.page = 4 }
    Shortcut { sequence: "6"; enabled: !win.typing; onActivated: win.page = 5 }
    Shortcut { sequence: "7"; enabled: !win.typing; onActivated: win.page = 6 }
    Shortcut { sequence: "8"; enabled: !win.typing; onActivated: win.page = 7 }
}
