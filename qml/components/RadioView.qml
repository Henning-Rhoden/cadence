import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var radio: Player.radio

    function search() {
        const q = searchField.text.trim()
        if (q.length === 0)
            return
        radio.search(q, genreField.text.trim())
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacingM

        RowLayout {
            Layout.fillWidth: true
            PageTitle {
                eyebrow: qsTr("Online")
                title: qsTr("Radio")
                subtitle: qsTr("Sender aus dem Radio-Browser-Verzeichnis")
            }
            Item { Layout.fillWidth: true }
            SearchField {
                id: searchField
                Layout.preferredWidth: Math.min(300, root.width * 0.3)
                placeholder: qsTr("Sender suchen …")
                onAccepted: root.search()
            }
            TextField {
                id: genreField
                Layout.preferredWidth: 150
                height: 38
                placeholderText: qsTr("Genre (optional)")
                color: Theme.textPrimary
                placeholderTextColor: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
                selectByMouse: true
                background: Rectangle {
                    radius: Theme.radiusM
                    color: Theme.bgGlass
                    border.width: genreField.activeFocus ? 2 : 1
                    border.color: genreField.activeFocus ? Theme.accent : Theme.stroke
                }
                onAccepted: root.search()
            }
            AppButton {
                text: qsTr("Suchen")
                icon: "search"
                onClicked: root.search()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingS
            Text {
                text: qsTr("Favoriten")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.letterSpacing: 1.2
                font.family: Theme.fontFamily
            }
            Repeater {
                model: radio.favorites
                Rectangle {
                    required property var modelData
                    height: 28
                    width: Math.min(favLabel.implicitWidth, 160) + 26
                    radius: 14
                    color: favHover.hovered ? Theme.bg3 : Theme.bgGlass
                    border.width: 1
                    border.color: Theme.stroke
                    Text {
                        id: favLabel
                        anchors.centerIn: parent
                        text: modelData.name
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontXS
                        font.family: Theme.fontFamily
                        elide: Text.ElideRight
                        width: Math.min(implicitWidth, 160)
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Favorit abspielen: %1").arg(modelData.name)
                    Accessible.onPressAction: Player.playStream(modelData.name, modelData.country || "Radio", modelData.url)
                    HoverHandler { id: favHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: Player.playStream(modelData.name, modelData.country || "Radio", modelData.url)
                    }
                }
            }
            Item { Layout.fillWidth: true }
            Text {
                visible: radio.favorites.length === 0
                text: qsTr("Noch keine Favoriten")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.stroke

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 48
                spacing: 14
                visible: radio.stations.length === 0 && !radio.loading
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: radio.error.length > 0
                          ? radio.error
                          : qsTr("Sender suchen – zum Beispiel nach „Jazz“, „Klassik“ oder einem Land.")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                AppButton {
                    Layout.alignment: Qt.AlignHCenter
                    text: searchField.text.trim().length > 0 ? qsTr("Erneut suchen") : qsTr("Sender suchen")
                    icon: "search"
                    onClicked: {
                        if (searchField.text.trim().length > 0)
                            root.search()
                        else
                            searchField.forceActiveFocus()
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: radio.loading
                text: qsTr("Suche Sender …")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                clip: true
                visible: radio.stations.length > 0
                model: radio.stations
                spacing: 2
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Rectangle {
                    id: station
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: 58
                    radius: Theme.radiusS
                    color: hover.hovered ? Theme.bgGlass : "transparent"
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 8
                        spacing: 12
                        Rectangle {
                            Layout.preferredWidth: 38
                            Layout.preferredHeight: 38
                            radius: 10
                            color: Theme.accentSoft
                            Text {
                                anchors.centerIn: parent
                                text: (station.modelData.name || "?").charAt(0).toUpperCase()
                                color: Theme.accent
                                font.pixelSize: Theme.fontL
                                font.weight: Font.DemiBold
                                font.family: Theme.fontFamily
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text {
                                Layout.fillWidth: true
                                text: station.modelData.name
                                elide: Text.ElideRight
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontM - 1
                                font.family: Theme.fontFamily
                            }
                            Text {
                                Layout.fillWidth: true
                                text: [station.modelData.country, station.modelData.tags,
                                       station.modelData.bitrate > 0 ? station.modelData.bitrate + " kbps" : "",
                                       station.modelData.codec].filter(function(x) { return x && x.length > 0 }).join("  ·  ")
                                elide: Text.ElideRight
                                color: Theme.textTertiary
                                font.pixelSize: Theme.fontXS
                                font.family: Theme.fontFamily
                            }
                        }
                        IconButton {
                            readonly property bool favorite: {
                        const revision = Player.radio.favorites.length
                        return Player.radio.isFavorite(station.modelData)
                    }
                    icon: favorite ? "check" : "plus"
                            iconSize: 14
                            buttonSize: 30
                            tooltip: favorite ? qsTr("Aus Favoriten entfernen") : qsTr("Zu Favoriten")
                            onClicked: Player.radio.toggleFavorite(station.modelData)
                        }
                        IconButton {
                            icon: "play"
                            iconSize: 16
                            buttonSize: 34
                            tooltip: qsTr("Sender abspielen")
                            onClicked: Player.playStream(station.modelData.name,
                                                         station.modelData.country || "Radio",
                                                         station.modelData.url)
                        }
                    }
                    Accessible.role: Accessible.ListItem
                    Accessible.name: station.modelData.name
                    Accessible.onPressAction: Player.playStream(station.modelData.name,
                                                               station.modelData.country || "Radio",
                                                               station.modelData.url)
                    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onDoubleTapped: Player.playStream(station.modelData.name,
                                                          station.modelData.country || "Radio",
                                                          station.modelData.url)
                    }
                }
            }
        }
    }
}
