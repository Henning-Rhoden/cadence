import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var queue: Player.queue
    readonly property bool isNarrow: width < 1000
    signal browseRequested()

    function moveSelection(delta) {
        if (list.count === 0)
            return
        var base = list.currentIndex < 0
                   ? (delta > 0 ? -1 : list.count) : list.currentIndex
        var next = Math.max(0, Math.min(list.count - 1, base + delta))
        list.currentIndex = next
        list.positionViewAtIndex(next, ListView.Contain)
    }
    function playSelected() {
        if (list.currentIndex >= 0)
            Player.playQueueIndex(list.currentIndex)
    }
    function showMenu(items, x, y) {
        contextMenu.items = items
        contextMenu.openAt(x, y)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingM
            PageTitle {
                eyebrow: qsTr("Sammlung")
                title: qsTr("Warteschlange")
                subtitle: qsTr("%n Titel", "", root.queue.count) + "  ·  "
                          + Player.formatTime(root.queue.totalDurationMs)
            }
            Item { Layout.fillWidth: true }
            Rectangle {
                visible: root.queue.count > 0
                Layout.preferredHeight: 34
                Layout.preferredWidth: clearTxt.implicitWidth + 28
                radius: 17
                color: clearHover.hovered ? Theme.bg3 : "transparent"
                border.width: 1
                border.color: clearHover.hovered ? Theme.danger : Theme.stroke
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Warteschlange leeren")
                Accessible.onPressAction: clearPopup.open()
                Text {
                    id: clearTxt
                    anchors.centerIn: parent
                    text: qsTr("Leeren")
                    color: clearHover.hovered ? Theme.danger : Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                HoverHandler { id: clearHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: clearPopup.open() }
            }
        }

        // ------------------------------------------------ currently playing
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 76
            visible: Player.hasTrack
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.stroke

            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 13
                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    radius: Theme.radiusM
                    color: Theme.bg3
                    RoundedImage {
                        anchors.fill: parent
                        radius: Theme.radiusM
                        source: Player.coverSource
                        sourceSize: Qt.size(120, 120)
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    RowLayout {
                        spacing: 6
                        EqBars {
                            visible: Player.playing
                            running: Player.playing
                            barCount: 3
                        }
                        Text {
                            text: Player.playing ? qsTr("LÄUFT JETZT") : qsTr("PAUSIERT")
                            color: Theme.accent
                            font.pixelSize: 10
                            font.letterSpacing: 1.4
                            font.weight: Font.DemiBold
                            font.family: Theme.fontFamily
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: Player.title
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontM + 1
                        font.weight: Font.Medium
                        font.family: Theme.fontFamily
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: Player.artist + (Player.album.length > 0 ? "  ·  " + Player.album : "")
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        elide: Text.ElideRight
                    }
                }
                Text {
                    text: Player.formatTime(Player.positionMs) + " / " + Player.formatTime(Player.durationMs)
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                    font.features: { "tnum": 1 }
                }
                PlayButton {
                    buttonSize: 38
                    iconSize: 15
                    playing: Player.playing
                    onClicked: Player.togglePlay()
                }
            }
        }

        // ------------------------------------------------ column header
        RowLayout {
            Layout.fillWidth: true
            visible: root.queue.count > 0
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            spacing: 12
            Item { Layout.preferredWidth: 16 }
            Text {
                Layout.preferredWidth: 24
                text: "#"
                color: Theme.textTertiary
                font.pixelSize: 10
                font.letterSpacing: 1.2
                font.family: Theme.fontFamily
            }
            Item { Layout.preferredWidth: 38 }
            Text {
                Layout.fillWidth: true
                text: qsTr("TITEL")
                color: Theme.textTertiary
                font.pixelSize: 10
                font.letterSpacing: 1.2
                font.family: Theme.fontFamily
            }
            Text {
                visible: !root.isNarrow
                Layout.preferredWidth: 190
                text: qsTr("ALBUM")
                color: Theme.textTertiary
                font.pixelSize: 10
                font.letterSpacing: 1.2
                font.family: Theme.fontFamily
            }
            Text {
                Layout.preferredWidth: 48
                horizontalAlignment: Text.AlignRight
                text: qsTr("DAUER")
                color: Theme.textTertiary
                font.pixelSize: 10
                font.letterSpacing: 1.2
                font.family: Theme.fontFamily
            }
            Item { Layout.preferredWidth: 28 }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            activeFocusOnTab: true
            onActiveFocusChanged: {
                if (activeFocus) {
                    UiState.focusedList = list
                    if (currentIndex < 0 && count > 0)
                        currentIndex = Math.max(0, root.queue.currentIndex)
                } else if (UiState.focusedList === list) {
                    UiState.focusedList = null
                }
            }
            Keys.onUpPressed: (e) => { root.moveSelection(-1); e.accepted = true }
            Keys.onDownPressed: (e) => { root.moveSelection(1); e.accepted = true }
            Keys.onReturnPressed: (e) => { root.playSelected(); e.accepted = true }
            Keys.onEnterPressed: (e) => { root.playSelected(); e.accepted = true }
            property int dragActiveIndex: -1
            property int dropIndex: -1
            clip: true
            model: root.queue
            spacing: 0
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: list.count > 0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                visible: size < 0.999
                contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
            }

            add: Transition { NumberAnimation { properties: "opacity,scale"; from: 0; to: 1; duration: Theme.durBase } }
            remove: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.durBase } }
            displaced: Transition { NumberAnimation { properties: "y"; duration: Theme.durBase; easing.type: Theme.easeOut } }

            delegate: Rectangle {
                id: row
                required property int index
                required property string title
                required property string artist
                required property string album
                required property string path
                required property var duration
                required property bool isCurrent
                property bool dropActive: list.dropIndex === index && list.dragActiveIndex !== index
                readonly property bool dragging: list.dragActiveIndex === index
                readonly property bool keyboardCurrent: ListView.isCurrentItem && list.activeFocus
                width: ListView.view.width
                height: 54
                radius: Theme.radiusS
                color: row.dragging ? Theme.bg3
                       : (row.dropActive ? Theme.accentSoft
                          : (isCurrent ? Theme.accentSoft
                             : (row.keyboardCurrent || hh.hovered ? Theme.bgGlass : "transparent")))
                opacity: row.dragging ? 0.7 : 1.0
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Behavior on opacity { NumberAnimation { duration: Theme.durFast } }

                Rectangle {
                    width: 3
                    height: row.isCurrent ? 20 : 0
                    radius: 1.5
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.accent
                    Behavior on height { NumberAnimation { duration: Theme.durBase; easing.type: Theme.easeSpring } }
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    height: 1
                    color: Theme.stroke
                    visible: !row.isCurrent && index < list.count - 1
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 12

                    Item {
                        id: dragHandle
                        Layout.preferredWidth: 16
                        Layout.preferredHeight: 26
                        opacity: hh.hovered || dragArea.pressed ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
                        Icon { anchors.centerIn: parent; name: "grip"; size: 11; color: Theme.textTertiary }
                        MouseArea {
                            id: dragArea
                            anchors.fill: parent
                            hoverEnabled: true
                            preventStealing: true
                            cursorShape: Qt.OpenHandCursor
                            onPressed: {
                                list.dragActiveIndex = row.index
                                list.dropIndex = row.index
                            }
                            onPositionChanged: (mouse) => {
                                if (!pressed) return
                                // Scroll when dragging near an edge so long queues stay sortable.
                                var edge = mapToItem(list, mouse.x, mouse.y).y
                                if (edge < 36)
                                    list.contentY = Math.max(0, list.contentY - 10)
                                else if (edge > list.height - 36)
                                    list.contentY = Math.min(Math.max(0, list.contentHeight - list.height), list.contentY + 10)
                                var p = mapToItem(list.contentItem, mouse.x, mouse.y)
                                var target = list.indexAt(10, p.y)
                                if (target >= 0) list.dropIndex = target
                            }
                            onReleased: {
                                if (list.dropIndex >= 0 && list.dropIndex !== row.index)
                                    Player.queue.move(row.index, list.dropIndex)
                                list.dragActiveIndex = -1
                                list.dropIndex = -1
                            }
                            onCanceled: {
                                list.dragActiveIndex = -1
                                list.dropIndex = -1
                            }
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Titel verschieben")
                    }

                    Item {
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        EqBars {
                            anchors.centerIn: parent
                            visible: row.isCurrent && Player.playing
                            running: row.isCurrent && Player.playing
                            barCount: 3
                        }
                        Text {
                            anchors.centerIn: parent
                            visible: !(row.isCurrent && Player.playing) && !hh.hovered
                            text: row.index + 1
                            color: row.isCurrent ? Theme.accent : Theme.textTertiary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                            font.features: { "tnum": 1 }
                        }
                        Icon {
                            anchors.centerIn: parent
                            visible: hh.hovered
                            name: row.isCurrent && Player.playing ? "pause" : "play"
                            size: 13
                            color: row.isCurrent ? Theme.accent : Theme.textPrimary
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        radius: Theme.radiusS
                        color: Theme.bg3
                        RoundedImage {
                            anchors.fill: parent
                            radius: Theme.radiusS
                            source: "image://cover/" + encodeURIComponent(row.path)
                                    + "?t=" + Player.coverVersion
                            sourceSize: Qt.size(76, 76)
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text {
                            Layout.fillWidth: true
                            text: row.title
                            elide: Text.ElideRight
                            color: row.isCurrent ? Theme.accent : Theme.textPrimary
                            font.pixelSize: Theme.fontM - 1
                            font.weight: Font.Medium
                            font.family: Theme.fontFamily
                        }
                        Text {
                            Layout.fillWidth: true
                            text: row.artist
                            elide: Text.ElideRight
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontS
                            font.family: Theme.fontFamily
                        }
                    }

                    Text {
                        visible: !root.isNarrow
                        Layout.preferredWidth: 190
                        text: row.album
                        elide: Text.ElideRight
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }

                    Text {
                        Layout.preferredWidth: 48
                        horizontalAlignment: Text.AlignRight
                        text: Player.formatTime(row.duration)
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        font.features: { "tnum": 1 }
                    }
                    IconButton {
                        icon: "close"
                        iconSize: 12
                        buttonSize: 26
                        opacity: hh.hovered || row.keyboardCurrent ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Theme.durFast } }
                        tooltip: qsTr("Entfernen")
                        onClicked: Player.removeQueueRow(row.index)
                    }
                }
                Accessible.role: Accessible.ListItem
                Accessible.name: row.title
                Accessible.description: row.artist
                Accessible.onPressAction: Player.playQueueIndex(row.index)
                HoverHandler { id: hh }
                PlaylistPicker {
                    id: rowPicker
                    trackRow: row.index
                    paths: [row.path]
                    onPicked: (id) => Player.addQueueRowToPlaylist(row.index, id)
                }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onSingleTapped: (point) => {
                        list.forceActiveFocus()
                        list.currentIndex = row.index
                        const items = [
                            { type: "item", label: qsTr("Abspielen"), icon: "play",
                              action: () => Player.playQueueIndex(row.index) },
                            { type: "item", label: qsTr("Zu Playlist hinzufügen"), icon: "playlist",
                              action: () => rowPicker.open() },
                            { type: "item", label: qsTr("Tags bearbeiten…"), icon: "edit",
                              action: () => tagEditDialog.openFor([row.path]) },
                            { type: "rating", value: row.rating || 0,
                              onRated: (v) => Player.setPathRating(row.path, v) },
                            { type: "sep" },
                            { type: "item", label: qsTr("Im Ordner zeigen"), icon: "folder",
                              action: () => UiState.revealInFolder(row.path) },
                            { type: "sep" },
                            { type: "item", label: qsTr("Aus Warteschlange entfernen"), icon: "close",
                              danger: true, action: () => Player.removeQueueRow(row.index) }
                        ]
                        root.showMenu(items, point.scenePosition.x, point.scenePosition.y)
                    }
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
                    onDoubleTapped: Player.playQueueIndex(row.index)
                    onSingleTapped: {
                        list.forceActiveFocus()
                        list.currentIndex = row.index
                        if (row.isCurrent)
                            Player.togglePlay()
                        else
                            Player.playQueueIndex(row.index)
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                visible: root.queue.count === 0
                spacing: 10
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    implicitWidth: 64; implicitHeight: 64; radius: 20
                    color: Theme.bgGlass
                    border.width: 1
                    border.color: Theme.stroke
                    Icon { anchors.centerIn: parent; name: "queue"; size: 26; color: Theme.textTertiary }
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Die Warteschlange ist leer")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontL
                    font.weight: Font.Medium
                    font.family: Theme.fontFamily
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Wähle einen Titel in der Bibliothek oder öffne Dateien.")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 6
                    implicitHeight: 38
                    implicitWidth: cta.implicitWidth + 34
                    radius: 19
                    color: ctaHover.hovered ? Theme.accentHover : Theme.accent
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Bibliothek öffnen")
                    Accessible.onPressAction: root.browseRequested()
                    Text {
                        id: cta
                        anchors.centerIn: parent
                        text: qsTr("Bibliothek öffnen")
                        color: Theme.textOnAccent
                        font.pixelSize: Theme.fontS
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                    }
                    HoverHandler { id: ctaHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.browseRequested() }
                }
            }
        }
    }

    ContextMenu { id: contextMenu }
    TagEditDialog { id: tagEditDialog }

    Popup {
        id: clearPopup
        width: 400
        padding: 24
        modal: true
        focus: true
        anchors.centerIn: Overlay.overlay
        closePolicy: Popup.CloseOnEscape
        onOpened: UiState.modalCount += 1
        onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
        background: Rectangle {
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.strokeStrong
        }
        contentItem: ColumnLayout {
            spacing: Theme.spacingM
            Text {
                Layout.fillWidth: true
                text: qsTr("Warteschlange mit %n Titeln leeren?", "", root.queue.count)
                wrapMode: Text.WordWrap
                color: Theme.textPrimary
                font.pixelSize: Theme.fontM
                font.family: Theme.fontFamily
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Die Wiedergabe stoppt. Die Dateien selbst bleiben unberührt.")
                wrapMode: Text.WordWrap
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                AppButton { text: qsTr("Abbrechen"); tone: 1; onClicked: clearPopup.close() }
                AppButton {
                    text: qsTr("Leeren"); tone: 2
                    onClicked: {
                        Player.clearQueue()
                        clearPopup.close()
                    }
                }
            }
        }
    }
}
