import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var podcasts: Player.podcasts

    function search() {
        const q = searchField.text.trim()
        if (q.length > 0)
            podcasts.search(q)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacingM

        RowLayout {
            Layout.fillWidth: true
            PageTitle {
                eyebrow: qsTr("Online")
                title: qsTr("Podcasts")
                subtitle: qsTr("Abos und Folgen aus öffentlichen RSS-Feeds")
            }
            Item { Layout.fillWidth: true }
            SearchField {
                id: searchField
                Layout.preferredWidth: Math.min(320, root.width * 0.3)
                placeholder: qsTr("Podcast suchen …")
                onAccepted: root.search()
            }
            AppButton {
                text: qsTr("Suchen")
                icon: "search"
                enabled: searchField.text.trim().length > 0
                onClicked: root.search()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingS
            Text {
                text: qsTr("ABOS")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.letterSpacing: 1.2
                font.family: Theme.fontFamily
            }
            Repeater {
                model: podcasts.subscriptions
                Rectangle {
                    required property var modelData
                    height: 30
                    width: subLabel.implicitWidth + 26
                    radius: 15
                    color: subHover.hovered ? Theme.bg3 : Theme.bgGlass
                    border.width: 1
                    border.color: Theme.stroke
                    Text {
                        id: subLabel
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, 190)
                        text: modelData.title
                        elide: Text.ElideRight
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontXS
                        font.family: Theme.fontFamily
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Podcast öffnen: %1").arg(modelData.title)
                    Accessible.onPressAction: podcasts.openFeed(modelData)
                    HoverHandler { id: subHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: podcasts.openFeed(modelData) }
                }
            }
            Item { Layout.fillWidth: true }
            Text {
                visible: podcasts.subscriptions.length === 0
                text: qsTr("Noch keine Abos")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(190, root.height * 0.28)
            visible: podcasts.results.length > 0
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.stroke
            clip: true

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                orientation: ListView.Horizontal
                spacing: 8
                model: podcasts.results
                delegate: Rectangle {
                    required property var modelData
                    width: 220
                    height: 168
                    radius: Theme.radiusM
                    color: cardHover.hovered ? Theme.bg3 : Theme.bgGlass
                    border.width: 1
                    border.color: Theme.stroke
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 4
                        Text {
                            Layout.fillWidth: true
                            text: modelData.title
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            color: Theme.textPrimary
                            font.pixelSize: Theme.fontM
                            font.weight: Font.Medium
                            font.family: Theme.fontFamily
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.author
                            elide: Text.ElideRight
                            color: Theme.textTertiary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                        }
                        Item { Layout.fillHeight: true }
                        RowLayout {
                            Layout.fillWidth: true
                            AppButton {
                                text: qsTr("Öffnen")
                                tone: 1
                                buttonHeight: 28
                                onClicked: podcasts.openFeed(modelData)
                            }
                            Item { Layout.fillWidth: true }
                            IconButton {
                                icon: podcasts.isSubscribed(modelData) ? "check" : "plus"
                                iconSize: 13
                                buttonSize: 28
                                tooltip: podcasts.isSubscribed(modelData)
                                         ? qsTr("Abo entfernen") : qsTr("Abonnieren")
                                onClicked: podcasts.toggleSubscription(modelData)
                            }
                        }
                    }
                    HoverHandler { id: cardHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onDoubleTapped: podcasts.openFeed(modelData) }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.stroke

            Text {
                anchors.centerIn: parent
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: podcasts.episodes.length === 0 && !podcasts.loading
                text: podcasts.error.length > 0 ? podcasts.error
                                                : qsTr("Podcast suchen, abonnieren und eine Folge auswählen.")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            Text {
                anchors.centerIn: parent
                visible: podcasts.loading
                text: qsTr("Lade Folgen …")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8
                visible: podcasts.episodes.length > 0
                Text {
                    Layout.fillWidth: true
                    text: podcasts.currentTitle
                    elide: Text.ElideRight
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontL
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: podcasts.episodes
                    spacing: 2
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: Rectangle {
                        id: episode
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        height: 62
                        radius: Theme.radiusS
                        color: epHover.hovered ? Theme.bgGlass : "transparent"
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 12
                            IconButton {
                                icon: "play"
                                iconSize: 15
                                buttonSize: 32
                                tooltip: qsTr("Folge abspielen")
                                onClicked: Player.playStream(episode.modelData.title,
                                                             episode.modelData.podcast,
                                                             episode.modelData.url)
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Text {
                                    Layout.fillWidth: true
                                    text: episode.modelData.title || qsTr("Ohne Titel")
                                    elide: Text.ElideRight
                                    color: Theme.textPrimary
                                    font.pixelSize: Theme.fontM - 1
                                    font.family: Theme.fontFamily
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: [episode.modelData.date, episode.modelData.duration,
                                           episode.modelData.description].filter(function(x) { return x && x.length > 0 }).join("  ·  ")
                                    elide: Text.ElideRight
                                    color: Theme.textTertiary
                                    font.pixelSize: Theme.fontXS
                                    font.family: Theme.fontFamily
                                }
                            }
                            IconButton {
                                icon: "queue"
                                iconSize: 14
                                buttonSize: 30
                                tooltip: qsTr("Folge einreihen")
                                onClicked: Player.enqueueStream(episode.modelData.title,
                                                               episode.modelData.podcast,
                                                               episode.modelData.url)
                            }
                        }
                        Accessible.role: Accessible.ListItem
                        Accessible.name: episode.modelData.title
                        Accessible.onPressAction: Player.playStream(episode.modelData.title,
                                                                   episode.modelData.podcast,
                                                                   episode.modelData.url)
                        HoverHandler { id: epHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onDoubleTapped: Player.playStream(episode.modelData.title,
                                                              episode.modelData.podcast,
                                                              episode.modelData.url)
                        }
                    }
                }
            }
        }
    }
}
