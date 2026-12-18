import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    property var tagEditor: null
    property string searchArtist: ""
    property string searchAlbum: ""
    property string pendingId: ""
    width: 560
    height: Math.min(580, Overlay.overlay ? Overlay.overlay.height - 48 : 580)
    padding: 24
    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    readonly property var online: Player.online

    property string coverError: ""
    property string pendingStatus: ""

    onOpened: {
        UiState.modalCount += 1
        coverError = ""
        pendingStatus = ""
        online.clear()
        online.search(searchArtist, searchAlbum)
    }
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)

    Connections {
        target: online
        function onCoverReady(localFile) {
            root.pendingStatus = ""
            if (root.tagEditor) {
                const release = root.selectedRelease()
                if (release)
                    root.tagEditor.applyOnline(release, localFile)
            }
            root.close()
        }
        function onFailed(message) {
            root.pendingStatus = ""
            root.coverError = message
        }
    }

    function selectedRelease() {
        for (var i = 0; i < online.results.length; ++i)
            if (online.results[i].id === root.pendingId)
                return online.results[i]
        return null
    }

    background: Rectangle {
        radius: Theme.radiusXL
        color: Theme.bg2
        border.width: 1
        border.color: Theme.strokeStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacingM
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 1
                Text {
                    text: qsTr("Online-Metadaten")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontXL - 4
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }
                Text {
                    text: [root.searchArtist, root.searchAlbum].filter(function(x) { return x && x.length > 0 }).join("  ·  ")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }
            }
            Item { Layout.fillWidth: true }
            IconButton {
                icon: "close"
                iconSize: 14
                buttonSize: 30
                tooltip: qsTr("Schließen")
                onClicked: root.close()
            }
        }

        Text {
            id: status
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.pendingStatus.length > 0 ? root.pendingStatus
                  : root.coverError.length > 0 ? root.coverError
                  : online.loading ? qsTr("Suche bei MusicBrainz …")
                  : online.error.length > 0 ? online.error
                  : qsTr("Wähle eine Veröffentlichung, um Titel, Albuminterpret, Jahr und Cover zu übernehmen.")
            color: Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: online.results
            spacing: 4
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: Rectangle {
                id: release
                required property var modelData
                width: ListView.view.width
                height: 64
                radius: Theme.radiusM
                color: relHover.hovered ? Theme.bg3 : Theme.bgGlass
                border.width: 1
                border.color: Theme.stroke
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            Layout.fillWidth: true
                            text: release.modelData.title
                            elide: Text.ElideRight
                            color: Theme.textPrimary
                            font.pixelSize: Theme.fontM
                            font.family: Theme.fontFamily
                        }
                        Text {
                            Layout.fillWidth: true
                            text: [release.modelData.artist, release.modelData.date,
                                   release.modelData.country,
                                   release.modelData.trackCount > 0
                                       ? qsTr("%1 Titel").arg(release.modelData.trackCount) : ""]
                                  .filter(function(x) { return x && x.length > 0 }).join("  ·  ")
                            elide: Text.ElideRight
                            color: Theme.textTertiary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                        }
                    }
                    AppButton {
                        text: qsTr("Übernehmen")
                        tone: 1
                        buttonHeight: 30
                        onClicked: {
                            root.pendingId = release.modelData.id
                            root.pendingStatus = qsTr("Lade Cover …")
                            online.downloadCover(release.modelData.id)
                        }
                    }
                }
                HoverHandler { id: relHover; cursorShape: Qt.PointingHandCursor }
            }
        }
    }
}
