import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var radio: Player.radio

    function hasQuery() {
        return searchField.text.trim().length > 0
                || genreField.text.trim().length > 0
                || countryField.text.trim().length > 0
    }

    function search() {
        if (!hasQuery())
            return
        radio.search(searchField.text.trim(), genreField.text.trim(), countryField.text.trim())
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacingM

        PageTitle {
            Layout.fillWidth: true
            eyebrow: qsTr("Online")
            title: qsTr("Radio")
            subtitle: qsTr("Sender aus dem Radio-Browser-Verzeichnis")
        }

        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacingS
            Column {
                spacing: 4
                Text {
                    text: qsTr("Sender")
                    height: 16
                    verticalAlignment: Text.AlignVCenter
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }
                SearchField {
                    id: searchField
                    width: Math.min(300, Math.max(200, root.width * 0.24))
                    placeholder: qsTr("Sender suchen …")
                    onAccepted: root.search()
                }
            }
            Column {
                spacing: 4
                Text {
                    text: qsTr("Genre")
                    height: 16
                    verticalAlignment: Text.AlignVCenter
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }
                TextField {
                    id: genreField
                    width: Math.round(165 * Math.max(1, Theme.scale))
                    height: 38
                    placeholderText: qsTr("Genre (optional)")
                    color: Theme.textPrimary
                    placeholderTextColor: Theme.textTertiary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                    selectByMouse: true
                    Accessible.name: qsTr("Genre (optional)")
                    background: Rectangle {
                        radius: Theme.radiusM
                        color: Theme.bgGlass
                        border.width: genreField.activeFocus ? 2 : 1
                        border.color: genreField.activeFocus ? Theme.accent : Theme.stroke
                    }
                    onAccepted: root.search()
                }
            }
            Column {
                spacing: 4
                Text {
                    text: qsTr("Land")
                    height: 16
                    verticalAlignment: Text.AlignVCenter
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }
                TextField {
                    id: countryField
                    width: Math.round(215 * Math.max(1, Theme.scale))
                    height: 38
                    placeholderText: qsTr("Land (z. B. Deutschland)")
                    color: Theme.textPrimary
                    placeholderTextColor: Theme.textTertiary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                    selectByMouse: true
                    Accessible.name: qsTr("Land (z. B. Deutschland)")
                    background: Rectangle {
                        radius: Theme.radiusM
                        color: Theme.bgGlass
                        border.width: countryField.activeFocus ? 2 : 1
                        border.color: countryField.activeFocus ? Theme.accent : Theme.stroke
                    }
                    onAccepted: root.search()
                }
            }
            Item {
                width: searchButton.implicitWidth
                height: 58
                AppButton {
                    id: searchButton
                    anchors.bottom: parent.bottom
                    text: qsTr("Suchen")
                    icon: "search"
                    onClicked: root.search()
                }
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
                Layout.alignment: Qt.AlignVCenter
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 36
                visible: radio.favorites.length > 0
                Flickable {
                    id: favFlick
                    anchors.fill: parent
                    contentWidth: favRow.width + 30
                    contentHeight: height
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                    Row {
                        id: favRow
                        spacing: 6
                        y: (favFlick.height - height) / 2
                        Repeater {
                            model: radio.favorites
                            Rectangle {
                                required property var modelData
                                height: 28
                                width: Math.min(favLabel.implicitWidth, 150) + 46
                                radius: 14
                                color: favHover.hovered ? Theme.bg3 : Theme.bgGlass
                                border.width: 1
                                border.color: Theme.stroke
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.rightMargin: 26
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: Player.playRadioStream(modelData.name,
                                                                      modelData.country || "Radio",
                                                                      modelData.url)
                                }
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 4
                                    spacing: 2
                                    Text {
                                        id: favLabel
                                        Layout.fillWidth: true
                                        Layout.maximumWidth: 150
                                        text: modelData.name
                                        color: Theme.textSecondary
                                        font.pixelSize: Theme.fontXS
                                        font.family: Theme.fontFamily
                                        elide: Text.ElideRight
                                    }
                                    IconButton {
                                        icon: "close"
                                        iconSize: 10
                                        buttonSize: 22
                                        tooltip: qsTr("Aus Favoriten entfernen")
                                        onClicked: Player.radio.toggleFavorite(modelData)
                                    }
                                }
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Favorit abspielen: %1").arg(modelData.name)
                                Accessible.onPressAction: Player.playRadioStream(modelData.name,
                                                                                 modelData.country || "Radio",
                                                                                 modelData.url)
                                HoverHandler { id: favHover; cursorShape: Qt.PointingHandCursor }
                            }
                        }
                    }
                }
                Rectangle {
                    visible: favFlick.contentX > 1
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    width: 28
                    height: 28
                    radius: 14
                    color: Theme.bg2
                    border.width: 1
                    border.color: Theme.stroke
                    IconButton {
                        anchors.fill: parent
                        icon: "back"
                        iconSize: 14
                        buttonSize: 28
                        tooltip: qsTr("Zurück")
                        onClicked: favFlick.contentX = Math.max(0, favFlick.contentX
                                                                  - Math.max(120, favFlick.width * 0.6))
                    }
                }
                Rectangle {
                    visible: favFlick.contentX + favFlick.width < favFlick.contentWidth - 1
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: 28
                    height: 28
                    radius: 14
                    color: Theme.bg2
                    border.width: 1
                    border.color: Theme.stroke
                    IconButton {
                        anchors.fill: parent
                        icon: "next"
                        iconSize: 14
                        buttonSize: 28
                        tooltip: qsTr("Weiter")
                        onClicked: favFlick.contentX = Math.min(favFlick.contentWidth - favFlick.width,
                                                                 favFlick.contentX
                                                                 + Math.max(120, favFlick.width * 0.6))
                    }
                }
            }
            Text {
                visible: radio.favorites.length === 0
                text: qsTr("Noch keine Favoriten")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
                Layout.alignment: Qt.AlignVCenter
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
                          : qsTr("Sender suchen – nach Name, Genre oder Land (z. B. „Jazz“, „Klassik“, „Deutschland“).")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                AppButton {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.hasQuery() ? qsTr("Erneut suchen") : qsTr("Sender suchen")
                    icon: "search"
                    onClicked: {
                        if (root.hasQuery())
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
                            onClicked: Player.playRadioStream(station.modelData.name,
                                                              station.modelData.country || "Radio",
                                                              station.modelData.url)
                        }
                    }
                    Accessible.role: Accessible.ListItem
                    Accessible.name: station.modelData.name
                    Accessible.onPressAction: Player.playRadioStream(station.modelData.name,
                                                                     station.modelData.country || "Radio",
                                                                     station.modelData.url)
                    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onDoubleTapped: Player.playRadioStream(station.modelData.name,
                                                               station.modelData.country || "Radio",
                                                               station.modelData.url)
                    }
                }
            }
        }
    }
}
