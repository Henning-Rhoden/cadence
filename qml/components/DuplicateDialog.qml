import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Finds tracks that share title and artist. Removing an entry only touches the library
// database; the files on disk stay where they are.
Popup {
    id: root
    modal: true
    focus: true
    onOpened: UiState.modalCount += 1
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
    anchors.centerIn: Overlay.overlay
    width: Math.min(840, Overlay.overlay ? Overlay.overlay.width - 48 : 840)
    height: Math.min(640, Overlay.overlay ? Overlay.overlay.height - 48 : 640)
    padding: 24
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property var groups: []
    property var selected: []
    property int groupCount: 0
    // Focusable track rows in visual order, for Up/Down navigation across groups.
    property var rowItems: []

    function registerRow(row) {
        const next = rowItems.slice()
        next.push(row)
        rowItems = next
    }
    function unregisterRow(row) {
        rowItems = rowItems.filter(function(r) { return r !== row })
    }
    function focusRow(row, delta) {
        const at = rowItems.indexOf(row)
        if (at < 0)
            return
        const target = rowItems[Math.max(0, Math.min(rowItems.length - 1, at + delta))]
        if (target)
            target.forceActiveFocus()
    }

    function openDialog() {
        selected = []
        refresh()
        open()
    }
    function refresh() {
        groups = Player.findDuplicates()
        groupCount = groups.length
    }
    function toggle(path) {
        const next = selected.slice()
        const at = next.indexOf(path)
        if (at >= 0)
            next.splice(at, 1)
        else
            next.push(path)
        selected = next
    }
    function removeSelected() {
        if (selected.length === 0)
            return
        Player.removeLibraryPaths(selected)
        selected = []
        refresh()
    }
    function formatSize(bytes) {
        if (!bytes || bytes <= 0)
            return "–"
        const mb = bytes / (1024 * 1024)
        return mb >= 1 ? mb.toFixed(1) + " MB" : Math.max(1, Math.round(bytes / 1024)) + " KB"
    }

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durBase }
        NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Theme.durBase; easing.type: Theme.easeOut }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.durFast } }

    background: Rectangle {
        radius: Theme.radiusXL
        color: Theme.bg1
        border.color: Theme.strokeStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacingM

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Dubletten")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL
                font.family: Theme.fontFamily
                font.bold: true
                Layout.fillWidth: true
            }
            Text {
                text: root.groupCount === 1 ? qsTr("1 Gruppe")
                                            : qsTr("%n Gruppen", "", root.groupCount)
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            IconButton {
                icon: "close"; iconSize: 16; buttonSize: 32
                tooltip: qsTr("Schließen")
                onClicked: root.close()
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Titel mit gleichem Namen und Künstler. Entfernen löscht nur den Eintrag aus der Bibliothek – die Dateien bleiben erhalten.")
            wrapMode: Text.WordWrap
            color: Theme.textTertiary
            font.pixelSize: Theme.fontXS
            font.family: Theme.fontFamily
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            visible: root.groups.length === 0
            text: qsTr("Keine Dubletten gefunden.")
            color: Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.groups.length > 0
            clip: true
            spacing: 8
            model: root.groups
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                id: groupCard
                required property var modelData
                width: ListView.view.width
                height: groupCol.implicitHeight + 20
                radius: Theme.radiusM
                color: Theme.bg2
                border.width: 1
                border.color: Theme.stroke

                ColumnLayout {
                    id: groupCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 4

                    Text {
                        Layout.fillWidth: true
                        text: {
                            const a = groupCard.modelData.artist || ""
                            return a.length > 0 ? groupCard.modelData.title + "  ·  " + a
                                                : groupCard.modelData.title
                        }
                        elide: Text.ElideRight
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontM
                        font.weight: Font.Medium
                        font.family: Theme.fontFamily
                    }

                    Repeater {
                        model: groupCard.modelData.tracks
                        delegate: Rectangle {
                            id: trackRow
                            required property var modelData
                            readonly property bool picked: root.selected.indexOf(trackRow.modelData.path) >= 0
                            Layout.fillWidth: true
                            height: 46
                            radius: Theme.radiusS
                            activeFocusOnTab: true
                            color: (trackRow.activeFocus || rowHover.hovered) ? Theme.bg3 : "transparent"
                            border.width: trackRow.activeFocus ? 1 : 0
                            border.color: Theme.accent
                            Keys.onUpPressed: (e) => { root.focusRow(trackRow, -1); e.accepted = true }
                            Keys.onDownPressed: (e) => { root.focusRow(trackRow, 1); e.accepted = true }
                            Keys.onSpacePressed: (e) => { root.toggle(trackRow.modelData.path); e.accepted = true }
                            Keys.onReturnPressed: (e) => { root.toggle(trackRow.modelData.path); e.accepted = true }
                            Keys.onEnterPressed: (e) => { root.toggle(trackRow.modelData.path); e.accepted = true }
                            Component.onCompleted: root.registerRow(trackRow)
                            Component.onDestruction: root.unregisterRow(trackRow)

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                spacing: 10

                                Rectangle {
                                    Layout.preferredWidth: 18
                                    Layout.preferredHeight: 18
                                    radius: 4
                                    color: trackRow.picked ? Theme.accent : "transparent"
                                    border.width: 1
                                    border.color: trackRow.picked ? Theme.accent : Theme.strokeStrong
                                    Icon {
                                        anchors.centerIn: parent
                                        visible: trackRow.picked
                                        name: "check"
                                        size: 11
                                        color: Theme.textOnAccent
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        Layout.fillWidth: true
                                        text: [trackRow.modelData.album, trackRow.modelData.format,
                                               trackRow.modelData.bitrate > 0 ? trackRow.modelData.bitrate + " kbit/s" : ""]
                                              .filter(function(x) { return x && x.length > 0 }).join("  ·  ")
                                        elide: Text.ElideRight
                                        color: Theme.textSecondary
                                        font.pixelSize: Theme.fontS
                                        font.family: Theme.fontFamily
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: Player.formatTime(trackRow.modelData.durationMs)
                                              + "  ·  " + root.formatSize(trackRow.modelData.sizeBytes)
                                              + "  ·  " + trackRow.modelData.path
                                        elide: Text.ElideMiddle
                                        color: Theme.textTertiary
                                        font.pixelSize: Theme.fontXS
                                        font.family: Theme.fontFamily
                                    }
                                }
                                IconButton {
                                    icon: "folder"
                                    iconSize: 13
                                    buttonSize: 28
                                    tooltip: qsTr("Im Ordner zeigen")
                                    onClicked: UiState.revealInFolder(trackRow.modelData.path)
                                }
                            }
                            HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                            Accessible.role: Accessible.CheckBox
                            Accessible.name: trackRow.modelData.path
                            Accessible.checkable: true
                            Accessible.checked: trackRow.picked
                            Accessible.onPressAction: root.toggle(trackRow.modelData.path)
                            TapHandler { onTapped: root.toggle(trackRow.modelData.path) }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingS
            Text {
                text: root.selected.length === 0 ? qsTr("Einträge auswählen")
                                                 : qsTr("%1 ausgewählt").arg(root.selected.length)
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            Item { Layout.fillWidth: true }
            AppButton {
                text: qsTr("Schließen")
                tone: 1
                onClicked: root.close()
            }
            AppButton {
                text: qsTr("Aus Bibliothek entfernen")
                tone: 2
                enabled: root.selected.length > 0
                onClicked: root.removeSelected()
            }
        }
    }
}
