import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    width: 460
    height: Math.min(560, Overlay.overlay ? Overlay.overlay.height - 48 : 560)
    padding: 22
    modal: true
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    readonly property var shortcuts: [
        ["Space", qsTr("Wiedergabe / Pause")],
        ["N / P", qsTr("Nächster / vorheriger Titel")],
        ["← / →", qsTr("5 Sekunden zurück / vor")],
        ["↑ / ↓", qsTr("Lautstärke")],
        ["M", qsTr("Stumm")],
        ["S", qsTr("Zufallswiedergabe")],
        ["R", qsTr("Wiederholen")],
        ["1 – 5", qsTr("Wiedergabe, Queue, Bibliothek, Playlists, Smart")],
        ["6 – 8", qsTr("Radio, Podcasts, Einstellungen")],
        ["Ctrl+O", qsTr("Dateien öffnen")],
        ["Ctrl+F", qsTr("Bibliothek durchsuchen")],
        ["Ctrl+Shift+R", qsTr("Bibliothek neu einlesen")],
        ["F1", qsTr("Über Cadence")],
        ["Esc", qsTr("Dialog / Suche schließen")]
    ]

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
                text: qsTr("Tastenkürzel")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL - 4
                font.weight: Font.DemiBold
                font.family: Theme.fontFamily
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
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.shortcuts
            spacing: 6
            delegate: RowLayout {
                required property var modelData
                width: ListView.view.width
                spacing: 12
                Rectangle {
                    implicitWidth: 108
                    height: 26
                    radius: 6
                    color: Theme.bg3
                    border.width: 1
                    border.color: Theme.stroke
                    Text {
                        anchors.centerIn: parent
                        text: modelData[0]
                        color: Theme.accent
                        font.pixelSize: Theme.fontXS
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: modelData[1]
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
            }
        }
    }
}
