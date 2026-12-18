import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    width: Math.min(560, Overlay.overlay ? Overlay.overlay.width - 48 : 560)
    height: Math.min(620, Overlay.overlay ? Overlay.overlay.height - 48 : 620)
    padding: 22
    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    readonly property var lyrics: Player.lyrics
    readonly property int activeLine: {
        var lines = lyrics.lines
        var pos = Player.positionMs
        var at = -1
        for (var i = 0; i < lines.length; ++i) {
            if (lines[i].timeMs <= pos) at = i
            else break
        }
        return at
    }

    function scrollToActive() {
        if (!root.opened || root.activeLine < 0 || root.activeLine >= lineList.count)
            return
        lineList.positionViewAtIndex(root.activeLine, ListView.Center)
    }

    onOpened: {
        UiState.modalCount += 1
        lineList.positionViewAtIndex(Math.max(0, activeLine), ListView.Contain)
    }
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
    onActiveLineChanged: scrollToActive()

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
                    text: qsTr("Lyrics")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontXL - 4
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }
                Text {
                    text: Player.hasTrack ? Player.title : qsTr("Kein Titel")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
            }
            Item { Layout.fillWidth: true }
            Text {
                visible: root.lyrics.source.length > 0
                text: root.lyrics.source
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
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

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusL
            color: Theme.bg1
            border.width: 1
            border.color: Theme.stroke

            Text {
                anchors.centerIn: parent
                visible: root.lyrics.loading
                text: qsTr("Suche Lyrics …")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            Text {
                anchors.centerIn: parent
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: !root.lyrics.loading && !root.lyrics.hasLyrics
                text: qsTr("Keine Lyrics gefunden. Lege eine .lrc- oder .txt-Datei neben die Audiodatei oder versuche es später erneut.")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }

            ListView {
                id: lineList
                anchors.fill: parent
                anchors.margins: 18
                visible: root.lyrics.lines.length > 0
                clip: true
                model: root.lyrics.lines
                spacing: 10
                boundsBehavior: Flickable.StopAtBounds
                delegate: Text {
                    required property int index
                    required property var modelData
                    width: lineList.width
                    text: modelData.text
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    color: index === root.activeLine ? Theme.accent
                         : index === root.activeLine + 1 ? Theme.textPrimary : Theme.textTertiary
                    font.pixelSize: index === root.activeLine ? Theme.fontL : Theme.fontM
                    font.weight: index === root.activeLine ? Font.DemiBold : Font.Normal
                    font.family: Theme.fontFamily
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                }
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            }

            Flickable {
                anchors.fill: parent
                anchors.margins: 20
                visible: root.lyrics.lines.length === 0 && root.lyrics.plainText.length > 0
                clip: true
                contentHeight: plainText.height
                boundsBehavior: Flickable.StopAtBounds
                Text {
                    id: plainText
                    width: parent.width
                    text: root.lyrics.plainText
                    wrapMode: Text.WordWrap
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontM
                    lineHeight: 1.45
                    font.family: Theme.fontFamily
                }
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            }
        }
    }
}
