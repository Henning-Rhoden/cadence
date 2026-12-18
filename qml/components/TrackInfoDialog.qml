import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    property var info: ({})
    width: 500
    padding: 22
    modal: true
    focus: true
    onOpened: UiState.modalCount += 1
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    function openFor(path) {
        info = Player.trackInfo(path)
        open()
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
            Text {
                Layout.fillWidth: true
                text: root.info.title || qsTr("Titelinformationen")
                elide: Text.ElideRight
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL - 4
                font.weight: Font.DemiBold
                font.family: Theme.fontFamily
            }
            IconButton {
                icon: "close"
                iconSize: 14
                buttonSize: 30
                tooltip: qsTr("Schließen")
                onClicked: root.close()
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: [
                    [qsTr("Künstler"), root.info.artist],
                    [qsTr("Album"), root.info.album],
                    [qsTr("Albuminterpret"), root.info.albumArtist],
                    [qsTr("Genre"), root.info.genre],
                    [qsTr("Jahr"), root.info.year > 0 ? String(root.info.year) : ""],
                    [qsTr("Disc / Titel"), (root.info.track > 0 || root.info.disc > 0)
                        ? (root.info.disc > 0 ? root.info.disc + " / " : "") + root.info.track : ""],
                    [qsTr("Format"), root.info.format],
                    [qsTr("Bitrate"), root.info.bitrate > 0 ? root.info.bitrate + " kbps" : ""],
                    [qsTr("Abtastrate"), root.info.sampleRate > 0 ? (root.info.sampleRate / 1000).toFixed(1) + " kHz" : ""],
                    [qsTr("Kanäle"), root.info.channels > 0 ? String(root.info.channels) : ""],
                    [qsTr("Dauer"), root.info.durationMs > 0 ? Player.formatTime(root.info.durationMs) : ""],
                    [qsTr("Bewertung"), root.info.rating > 0 ? root.info.rating + " / 5" : ""],
                    [qsTr("Wiedergaben"), String(root.info.playCount || 0)],
                    [qsTr("Zuletzt gespielt"), root.info.lastPlayedMs > 0
                        ? new Date(root.info.lastPlayedMs).toLocaleString() : ""]
                ]
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 18
                    Text {
                        Layout.preferredWidth: 150
                        text: modelData[0]
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }
                    Text {
                        Layout.fillWidth: true
                        text: modelData[1] && String(modelData[1]).length > 0 ? modelData[1] : "–"
                        color: Theme.textPrimary
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.stroke
        }
        Text {
            Layout.fillWidth: true
            text: root.info.path || ""
            wrapMode: Text.WrapAnywhere
            color: Theme.textTertiary
            font.pixelSize: Theme.fontXS
            font.family: Theme.fontFamily
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            AppButton {
                text: qsTr("Im Ordner zeigen")
                icon: "folder"
                tone: 1
                onClicked: UiState.revealInFolder(root.info.path || "")
            }
            AppButton { text: qsTr("Schließen"); tone: 0; onClicked: root.close() }
        }
    }
}
