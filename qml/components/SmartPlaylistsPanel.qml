import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Smart-playlist manager: templates, saved rules, play / enqueue / edit / delete.
Item {
    id: root
    property var list: []

    function reload() {
        list = Player.smartPlaylists()
    }
    function showMenu(items, x, y) {
        contextMenu.items = items
        contextMenu.openAt(x, y)
    }

    Component.onCompleted: reload()
    Connections {
        target: Player
        function onSmartPlaylistsChanged() { root.reload() }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingM
            PageTitle {
                eyebrow: qsTr("Dynamisch")
                title: qsTr("Smart Playlists")
                subtitle: qsTr("Regelbasiert aus deiner Bibliothek berechnet")
            }
            Item { Layout.fillWidth: true }
            AppButton {
                text: qsTr("Importieren")
                tone: 1
                buttonHeight: 38
                onClicked: importDialog.open()
            }
            AppButton {
                text: qsTr("Exportieren")
                tone: 1
                buttonHeight: 38
                enabled: root.list.length > 0
                onClicked: exportAllDialog.open()
            }
            Rectangle {
                id: newRule
                property bool acceptsSpaceKey: true
                function activate() { editor.openFor(0) }
                implicitHeight: 38
                implicitWidth: newLabel.implicitWidth + 34
                radius: 19
                color: newHover.hovered ? Theme.accentHover : Theme.accent
                border.width: newRule.activeFocus ? 2 : 0
                border.color: Theme.accentAlt
                activeFocusOnTab: true
                Keys.onSpacePressed: (e) => { newRule.activate(); e.accepted = true }
                Keys.onReturnPressed: (e) => { newRule.activate(); e.accepted = true }
                Keys.onEnterPressed: (e) => { newRule.activate(); e.accepted = true }
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Row {
                    anchors.centerIn: parent
                    spacing: 7
                    Icon { name: "plus"; size: 12; color: Theme.textOnAccent
                           anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        id: newLabel
                        text: qsTr("Neue Regel")
                        color: Theme.textOnAccent
                        font.pixelSize: Theme.fontS
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Neue Smart Playlist")
                Accessible.onPressAction: newRule.activate()
                HoverHandler { id: newHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: newRule.activate() }
            }
        }

        // ------------------------------------------------ templates
        Text {
            text: qsTr("VORLAGEN")
            color: Theme.textTertiary
            font.pixelSize: 10
            font.letterSpacing: 1.6
            font.weight: Font.DemiBold
            font.family: Theme.fontFamily
            Layout.topMargin: 2
        }
        GridLayout {
            Layout.fillWidth: true
            columns: root.width < 900 ? 3 : 6
            columnSpacing: 8
            rowSpacing: 8
            Repeater {
                model: [
                    { key: "recent", label: qsTr("Zuletzt hinzugefügt"), icon: "plus" },
                    { key: "never", label: qsTr("Nie gehört"), icon: "mute" },
                    { key: "top_rated", label: qsTr("Top bewertet"), icon: "check" },
                    { key: "most_played", label: qsTr("Oft gehört"), icon: "play" },
                    { key: "long", label: qsTr("Lange Tracks"), icon: "queue" },
                    { key: "jazz", label: qsTr("Genre: Jazz"), icon: "disc" }
                ]
                delegate: Rectangle {
                    id: chip
                    required property int index
                    required property var modelData
                    property bool acceptsSpaceKey: true
                    function useTemplate() {
                        const rules = Player.smartPlaylistTemplate(modelData.key)
                        const id = Player.createSmartPlaylist(modelData.label, rules, 0, "title", false)
                        if (id > 0) root.reload()
                    }
                    Layout.fillWidth: true
                    Layout.preferredHeight: 54
                    radius: Theme.radiusM
                    color: chipHh.hovered ? Theme.bg3 : Theme.bg2
                    border.width: chip.activeFocus ? 2 : 1
                    border.color: chip.activeFocus ? Theme.accent
                                  : (chipHh.hovered ? Theme.strokeStrong : Theme.stroke)
                    activeFocusOnTab: true
                    Keys.onSpacePressed: (e) => { chip.useTemplate(); e.accepted = true }
                    Keys.onReturnPressed: (e) => { chip.useTemplate(); e.accepted = true }
                    Keys.onEnterPressed: (e) => { chip.useTemplate(); e.accepted = true }
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 13
                        anchors.rightMargin: 11
                        spacing: 10
                        Rectangle {
                            implicitWidth: 28; implicitHeight: 28; radius: 8
                            color: chipHh.hovered ? Theme.accentSoft : Theme.bg3
                            Icon {
                                anchors.centerIn: parent
                                name: chipHh.hovered ? "plus" : modelData.icon
                                size: 13
                                color: chipHh.hovered ? Theme.accent : Theme.textSecondary
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.label
                            color: chipHh.hovered ? Theme.textPrimary : Theme.textSecondary
                            font.pixelSize: Theme.fontS
                            font.family: Theme.fontFamily
                            elide: Text.ElideRight
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Vorlage %1 verwenden").arg(modelData.label)
                    Accessible.onPressAction: chip.useTemplate()
                    HoverHandler { id: chipHh; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: chip.useTemplate() }
                }
            }
        }

        // ------------------------------------------------ saved rules
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            Text {
                text: qsTr("DEINE REGELN")
                color: Theme.textTertiary
                font.pixelSize: 10
                font.letterSpacing: 1.6
                font.weight: Font.DemiBold
                font.family: Theme.fontFamily
            }
            Item { Layout.fillWidth: true }
            Text {
                text: root.list.length === 0 ? qsTr("Keine Smart Playlists")
                      : root.list.length === 1 ? qsTr("1 Smart Playlist")
                      : qsTr("%1 Smart Playlists").arg(root.list.length)
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
        }

        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 0
            model: root.list
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: listView.count > 0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                visible: size < 0.999
                contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
            }
            delegate: Rectangle {
                id: row
                required property int index
                required property var modelData
                width: listView.width
                height: 62
                radius: Theme.radiusS
                color: rowHh.hovered ? Theme.bg2 : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.durFast } }

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: Theme.stroke
                    visible: index < listView.count - 1
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 13

                    Rectangle {
                        implicitWidth: 36; implicitHeight: 36; radius: 9
                        color: Theme.accentSoft
                        border.width: 1
                        border.color: Theme.accentGlow
                        Icon { anchors.centerIn: parent; name: "search"; size: 15; color: Theme.accent }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text {
                            text: row.modelData.name
                            color: Theme.textPrimary
                            font.pixelSize: Theme.fontM - 1
                            font.weight: Font.Medium
                            font.family: Theme.fontFamily
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Text {
                            text: {
                                const info = Player.smartPlaylistInfo(row.modelData.id)
                                return qsTr("%1 Titel").arg(info.trackCount || 0)
                            }
                            color: Theme.textTertiary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                        }
                    }

                    Rectangle {
                        id: playPill
                        property bool acceptsSpaceKey: true
                        function activate() { Player.playSmartPlaylist(row.modelData.id) }
                        implicitHeight: 30
                        implicitWidth: playRow.implicitWidth + 22
                        radius: 15
                        color: playHh.hovered ? Theme.accent : Theme.bgGlass
                        border.width: playPill.activeFocus ? 2 : 1
                        border.color: playPill.activeFocus || playHh.hovered ? Theme.accent : Theme.stroke
                        activeFocusOnTab: true
                        Keys.onSpacePressed: (e) => { playPill.activate(); e.accepted = true }
                        Keys.onReturnPressed: (e) => { playPill.activate(); e.accepted = true }
                        Keys.onEnterPressed: (e) => { playPill.activate(); e.accepted = true }
                        Behavior on color { ColorAnimation { duration: Theme.durFast } }
                        Row {
                            id: playRow
                            anchors.centerIn: parent
                            spacing: 6
                            Icon {
                                name: "play"; size: 11
                                color: playHh.hovered ? Theme.textOnAccent : Theme.textSecondary
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: qsTr("Abspielen")
                                color: playHh.hovered ? Theme.textOnAccent : Theme.textSecondary
                                font.pixelSize: Theme.fontXS
                                font.family: Theme.fontFamily
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                        HoverHandler { id: playHh; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: playPill.activate() }
                    }
                    IconButton {
                        icon: "plus"; iconSize: 15; buttonSize: 30
                        tooltip: qsTr("Zur Warteschlange")
                        onClicked: Player.enqueueSmartPlaylist(row.modelData.id)
                    }
                    IconButton {
                        icon: "edit"; iconSize: 14; buttonSize: 30
                        tooltip: qsTr("Regeln bearbeiten")
                        onClicked: editor.openFor(row.modelData.id)
                    }
                    IconButton {
                        icon: "close"; iconSize: 12; buttonSize: 28
                        tooltip: qsTr("Löschen")
                        onClicked: {
                            Player.deleteSmartPlaylist(row.modelData.id)
                            root.reload()
                        }
                    }
                }
                Accessible.role: Accessible.ListItem
                Accessible.name: row.modelData.name
                HoverHandler { id: rowHh }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onSingleTapped: (point) => {
                        const items = [
                            { type: "item", label: qsTr("Abspielen"), icon: "play",
                              action: () => Player.playSmartPlaylist(row.modelData.id) },
                            { type: "item", label: qsTr("Zur Warteschlange"), icon: "plus",
                              action: () => Player.enqueueSmartPlaylist(row.modelData.id) },
                            { type: "sep" },
                            { type: "item", label: qsTr("Regeln bearbeiten"), icon: "edit",
                              action: () => editor.openFor(row.modelData.id) },
                            { type: "item", label: qsTr("Als JSON exportieren…"), icon: "playlist",
                              action: () => {
                                  exportOneDialog.targetId = row.modelData.id
                                  exportOneDialog.open()
                              } },
                            { type: "sep" },
                            { type: "item", label: qsTr("Löschen"), icon: "close", danger: true,
                              action: () => {
                                  Player.deleteSmartPlaylist(row.modelData.id)
                                  root.reload()
                              } }
                        ]
                        root.showMenu(items, point.scenePosition.x, point.scenePosition.y)
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                visible: listView.count === 0
                spacing: 8
                Icon { Layout.alignment: Qt.AlignHCenter; name: "search"; size: 30; color: Theme.bg4 }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Noch keine Smart Playlist")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontM
                    font.family: Theme.fontFamily
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Wähle oben eine Vorlage oder lege eine eigene Regel an.")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
            }
        }
    }

    ContextMenu { id: contextMenu }

    FileDialog {
        id: importDialog
        title: qsTr("Smart Playlists importieren")
        nameFilters: [qsTr("JSON-Dateien (*.json)")]
        onAccepted: Player.importSmartPlaylists(selectedFile)
    }
    FileDialog {
        id: exportAllDialog
        title: qsTr("Smart Playlists exportieren")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("JSON-Dateien (*.json)")]
        onAccepted: Player.exportSmartPlaylists(selectedFile)
    }
    FileDialog {
        id: exportOneDialog
        property int targetId: 0
        title: qsTr("Smart Playlist exportieren")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("JSON-Dateien (*.json)")]
        onAccepted: Player.exportSmartPlaylist(targetId, selectedFile)
    }

    SmartPlaylistEditor {
        id: editor
    }
}
