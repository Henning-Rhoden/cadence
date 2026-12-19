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

        PageTitle {
            Layout.fillWidth: true
            eyebrow: qsTr("Online")
            title: qsTr("Podcasts")
            subtitle: qsTr("Abos und Folgen aus öffentlichen RSS-Feeds")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingS
            SearchField {
                id: searchField
                Layout.fillWidth: true
                Layout.minimumWidth: 150
                Layout.maximumWidth: 420
                placeholder: qsTr("Podcast suchen …")
                onAccepted: root.search()
            }
            AppButton {
                text: qsTr("Suchen")
                icon: "search"
                enabled: searchField.text.trim().length > 0
                onClicked: root.search()
            }
            Item { Layout.fillWidth: true }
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
                    width: Math.min(subLabel.implicitWidth, 190) + 26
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
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Item {
                                Layout.preferredWidth: 52
                                Layout.preferredHeight: 52
                                RoundedImage {
                                    id: resultArt
                                    anchors.fill: parent
                                    radius: Theme.radiusS
                                    source: modelData.artwork || ""
                                    sourceSize: Qt.size(104, 104)
                                    fallback: Theme.bg3
                                }
                                Icon {
                                    anchors.centerIn: parent
                                    visible: resultArt.status !== Image.Ready
                                    name: "podcast"
                                    size: 20
                                    color: Theme.textTertiary
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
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
                            }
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
                                readonly property bool subscribed: {
                                    const revision = podcasts.subscriptions.length
                                    return podcasts.isSubscribed(modelData)
                                }
                                icon: subscribed ? "check" : "plus"
                                iconSize: 13
                                buttonSize: 28
                                tooltip: subscribed ? qsTr("Abo entfernen") : qsTr("Abonnieren")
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

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 48
                spacing: 14
                visible: podcasts.episodes.length === 0 && !podcasts.loading
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: podcasts.error.length > 0 ? podcasts.error
                                                    : qsTr("Podcast suchen, abonnieren und eine Folge auswählen.")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 10
                    AppButton {
                        text: qsTr("Podcast suchen")
                        icon: "search"
                        onClicked: searchField.forceActiveFocus()
                    }
                    AppButton {
                        text: qsTr("Feed-URL öffnen")
                        icon: "plus"
                        tone: 1
                        onClicked: feedDialog.open()
                    }
                }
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
                        height: 70
                        radius: Theme.radiusS
                        color: epHover.hovered ? Theme.bgGlass : "transparent"
                        readonly property bool done: episode.modelData.done === true
                        readonly property real progressFraction: episode.modelData.progressFraction || 0
                        Rectangle {
                            visible: episode.progressFraction > 0 && !episode.done
                            anchors.left: parent.left
                            anchors.bottom: parent.bottom
                            anchors.leftMargin: 50
                            anchors.rightMargin: 8
                            width: Math.max(0, (parent.width - 58) * episode.progressFraction)
                            height: 2
                            radius: 1
                            color: Theme.accent
                        }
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
                                    color: episode.done ? Theme.textTertiary : Theme.textPrimary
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
                                Text {
                                    Layout.fillWidth: true
                                    visible: !episode.done && (episode.modelData.progressMs || 0) > 0
                                    text: qsTr("Weiter bei %1").arg(Player.formatTime(episode.modelData.progressMs || 0))
                                    elide: Text.ElideRight
                                    color: Theme.accent
                                    font.pixelSize: Theme.fontXS
                                    font.family: Theme.fontFamily
                                }
                            }
                            IconButton {
                                icon: "check"
                                iconSize: 15
                                buttonSize: 32
                                active: episode.done
                                tooltip: episode.done ? qsTr("Als ungehört markieren")
                                                       : qsTr("Als gehört markieren")
                                onClicked: podcasts.setEpisodeDone(episode.modelData.url, !episode.done)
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

    Popup {
        id: feedDialog
        width: Math.min(520, Overlay.overlay ? Overlay.overlay.width - 48 : 520)
        padding: 24
        modal: true
        focus: true
        anchors.centerIn: Overlay.overlay
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        Overlay.modal: Rectangle { anchors.fill: parent; color: "transparent" }
        onOpened: {
            UiState.modalCount += 1
            feedUrlField.text = ""
            feedUrlField.forceActiveFocus()
        }
        onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
        background: Rectangle {
            radius: Theme.radiusXL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.strokeStrong
        }
        contentItem: ColumnLayout {
            spacing: 14
            Text {
                text: qsTr("Podcast-Feed öffnen")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL - 6
                font.weight: Font.DemiBold
                font.family: Theme.fontFamily
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("RSS- oder Atom-Feed-Adresse eingeben.")
                color: Theme.textTertiary
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            TextField {
                id: feedUrlField
                Layout.fillWidth: true
                height: 38
                placeholderText: "https://…"
                color: Theme.textPrimary
                placeholderTextColor: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
                selectByMouse: true
                background: Rectangle {
                    radius: Theme.radiusM
                    color: Theme.bg3
                    border.width: feedUrlField.activeFocus ? 2 : 1
                    border.color: feedUrlField.activeFocus ? Theme.accent : Theme.stroke
                }
                onAccepted: {
                    if (text.trim().length > 0) {
                        podcasts.openFeedUrl(text.trim(), "")
                        feedDialog.close()
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Item { Layout.fillWidth: true }
                AppButton { text: qsTr("Abbrechen"); tone: 1; onClicked: feedDialog.close() }
                AppButton {
                    text: qsTr("Öffnen")
                    enabled: feedUrlField.text.trim().length > 0
                    onClicked: {
                        podcasts.openFeedUrl(feedUrlField.text.trim(), "")
                        feedDialog.close()
                    }
                }
            }
        }
    }
}
