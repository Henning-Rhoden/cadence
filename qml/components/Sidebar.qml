import QtQuick
import QtQuick.Layouts

// Studio navigation rail: quiet type, amber active state, compact icon rail.
Rectangle {
    id: root
    property int page: 0
    property bool compact: false
    property bool actionsExpanded: false
    signal pageSelected(int index)
    signal addFolder()
    signal importPlaylist()
    signal exportPlaylist()
    signal openFiles()
    signal rescan()

    implicitWidth: compact ? Theme.sidebarCompactWidth : Theme.sidebarWidth
    Behavior on implicitWidth { NumberAnimation { duration: Theme.durSlow; easing.type: Theme.easeOut } }

    color: Theme.bg1
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.stroke }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacingM + 4
        spacing: 3

        // ------------------------------------------------------------ brand
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            Layout.bottomMargin: 12

            Rectangle {
                id: mark
                width: 34
                height: 34
                radius: 10
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Theme.accent }
                    GradientStop { position: 1; color: Theme.accentAlt }
                }
                Row {
                    anchors.centerIn: parent
                    spacing: 2.5
                    Repeater {
                        model: [10, 18, 13, 7]
                        Rectangle {
                            required property int modelData
                            width: 3
                            height: modelData
                            radius: 1.5
                            color: Theme.textOnAccent
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                }
            }

            Column {
                visible: !root.compact
                anchors.left: mark.right
                anchors.leftMargin: 11
                anchors.verticalCenter: parent.verticalCenter
                spacing: -1
                Text {
                    text: "Cadence"
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontL + 3
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.3
                    font.family: Theme.fontFamily
                }
                Text {
                    text: qsTr("STUDIO PLAYER")
                    color: Theme.textTertiary
                    font.pixelSize: 10
                    font.letterSpacing: 1.7
                    font.weight: Font.Medium
                    font.family: Theme.fontFamily
                }
            }
        }

        Text {
            visible: !root.compact
            text: qsTr("NAVIGATION")
            color: Theme.textTertiary
            font.pixelSize: 10
            font.letterSpacing: 1.7
            font.weight: Font.DemiBold
            font.family: Theme.fontFamily
            Layout.leftMargin: 9
            Layout.bottomMargin: 3
        }

        Repeater {
            model: [
                { icon: "cover", label: qsTr("Wiedergabe") },
                { icon: "queue", label: qsTr("Warteschlange") },
                { icon: "library", label: qsTr("Bibliothek") },
                { icon: "playlist", label: qsTr("Playlists") },
                { icon: "search", label: qsTr("Smart Playlists") },
                { icon: "radio", label: qsTr("Radio") },
                { icon: "podcast", label: qsTr("Podcasts") },
                { icon: "settings", label: qsTr("Einstellungen") }
            ]
            delegate: Rectangle {
                id: navItem
                required property int index
                required property var modelData
                property bool acceptsSpaceKey: true
                readonly property bool selected: root.page === index
                readonly property int badgeCount: index === 1 ? Player.queue.count : 0
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                radius: Theme.radiusM
                activeFocusOnTab: true
                color: selected ? Theme.bg3 : (hover.hovered ? Theme.bgGlass : "transparent")
                border.width: navItem.activeFocus && !selected ? 2 : 0
                border.color: Theme.accent
                Behavior on color { ColorAnimation { duration: Theme.durFast } }

                Rectangle {
                    width: 3
                    radius: 1.5
                    height: navItem.selected ? 18 : 0
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.accent
                    Behavior on height { NumberAnimation { duration: Theme.durFast; easing.type: Theme.easeOut } }
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.compact ? 0 : 15
                    anchors.rightMargin: root.compact ? 0 : 10
                    spacing: 12
                    Item { Layout.fillWidth: root.compact; visible: root.compact }
                    Icon {
                        name: navItem.modelData.icon
                        size: 18
                        color: navItem.selected ? Theme.accent : Theme.textSecondary
                    }
                    Text {
                        visible: !root.compact
                        Layout.fillWidth: true
                        text: navItem.modelData.label
                        elide: Text.ElideRight
                        color: navItem.selected ? Theme.textPrimary : Theme.textSecondary
                        font.pixelSize: Theme.fontM - 1
                        font.family: Theme.fontFamily
                        font.weight: navItem.selected ? Font.Medium : Font.Normal
                    }
                    Rectangle {
                        visible: !root.compact && navItem.badgeCount > 0
                        implicitWidth: badgeText.implicitWidth + 12
                        implicitHeight: 18
                        radius: 9
                        color: navItem.selected ? Theme.accentSoft : Theme.bg3
                        Text {
                            id: badgeText
                            anchors.centerIn: parent
                            text: navItem.badgeCount
                            color: navItem.selected ? Theme.accent : Theme.textTertiary
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.family: Theme.fontFamily
                        }
                    }
                    Item { Layout.fillWidth: root.compact; visible: root.compact }
                }
                Keys.onReturnPressed: (e) => { root.pageSelected(navItem.index); e.accepted = true }
                Keys.onEnterPressed: (e) => { root.pageSelected(navItem.index); e.accepted = true }
                Keys.onSpacePressed: (e) => { root.pageSelected(navItem.index); e.accepted = true }
                Accessible.role: Accessible.PageTab
                Accessible.name: navItem.modelData.label
                Accessible.selected: navItem.selected
                Accessible.onPressAction: root.pageSelected(navItem.index)
                HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.pageSelected(navItem.index) }
                Rectangle {
                    visible: root.compact && (hover.hovered || navItem.activeFocus)
                    x: navItem.width + 6
                    y: (navItem.height - height) / 2
                    width: navTipText.implicitWidth + 16
                    height: 24
                    radius: 6
                    color: Theme.bg4
                    border.width: 1
                    border.color: Theme.strokeStrong
                    z: 100
                    Text {
                        id: navTipText
                        anchors.centerIn: parent
                        text: navItem.modelData.label
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }

        Rectangle {
            id: collectionHeader
            property bool acceptsSpaceKey: true
            visible: !root.compact
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            Layout.bottomMargin: 2
            radius: Theme.radiusS
            activeFocusOnTab: !root.compact
            color: collectionHover.hovered || collectionHeader.activeFocus ? Theme.bgGlass : "transparent"
            border.width: collectionHeader.activeFocus ? 2 : 0
            border.color: Theme.accent
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 9
                anchors.rightMargin: 9
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: qsTr("SAMMLUNG")
                    color: Theme.textTertiary
                    font.pixelSize: 10
                    font.letterSpacing: 1.7
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }
                Icon {
                    name: "next"
                    size: 11
                    rotation: root.actionsExpanded ? 90 : 0
                    color: collectionHover.hovered ? Theme.textSecondary : Theme.textTertiary
                    Behavior on rotation { NumberAnimation { duration: Theme.durFast; easing.type: Theme.easeOut } }
                }
            }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Sammlung")
            Accessible.description: root.actionsExpanded ? qsTr("Aktionen ausblenden") : qsTr("Aktionen einblenden")
            Accessible.onPressAction: root.actionsExpanded = !root.actionsExpanded
            Keys.onReturnPressed: (e) => { root.actionsExpanded = !root.actionsExpanded; e.accepted = true }
            Keys.onEnterPressed: (e) => { root.actionsExpanded = !root.actionsExpanded; e.accepted = true }
            Keys.onSpacePressed: (e) => { root.actionsExpanded = !root.actionsExpanded; e.accepted = true }
            HoverHandler { id: collectionHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.actionsExpanded = !root.actionsExpanded }
        }
        Repeater {
            model: [
                { icon: "folder", label: qsTr("Ordner hinzufügen"), act: 0 },
                { icon: "plus", label: qsTr("Dateien öffnen"), act: 1 },
                { icon: "playlist", label: qsTr("Playlist importieren"), act: 2 },
                { icon: "queue", label: qsTr("Warteschlange exportieren"), act: 3 }
            ]
            delegate: Rectangle {
                id: act
                required property var modelData
                property bool acceptsSpaceKey: true
                visible: root.compact || root.actionsExpanded
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                radius: Theme.radiusS
                activeFocusOnTab: true
                color: h2.hovered || act.activeFocus ? Theme.bgGlass : "transparent"
                border.width: act.activeFocus ? 2 : 0
                border.color: Theme.accent
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.compact ? 0 : 13
                    spacing: 12
                    Item { Layout.fillWidth: root.compact; visible: root.compact }
                    Icon {
                        name: act.modelData.icon
                        size: 15
                        color: h2.hovered ? Theme.textSecondary : Theme.textTertiary
                    }
                    Text {
                        visible: !root.compact
                        Layout.fillWidth: true
                        text: act.modelData.label
                        color: h2.hovered ? Theme.textPrimary : Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        elide: Text.ElideRight
                    }
                    Item { Layout.fillWidth: root.compact; visible: root.compact }
                }
                Keys.onReturnPressed: (e) => { act.activate(); e.accepted = true }
                Keys.onEnterPressed: (e) => { act.activate(); e.accepted = true }
                Keys.onSpacePressed: (e) => { act.activate(); e.accepted = true }
                Accessible.role: Accessible.Button
                Accessible.name: act.modelData.label
                Accessible.onPressAction: act.activate()
                function activate() {
                    switch (act.modelData.act) {
                    case 0: root.addFolder(); break
                    case 1: root.openFiles(); break
                    case 2: root.importPlaylist(); break
                    case 3: root.exportPlaylist(); break
                    }
                }
                HoverHandler { id: h2; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: act.activate() }
                Rectangle {
                    visible: root.compact && (h2.hovered || act.activeFocus)
                    x: act.width + 6
                    y: (act.height - height) / 2
                    width: actTipText.implicitWidth + 16
                    height: 24
                    radius: 6
                    color: Theme.bg4
                    border.width: 1
                    border.color: Theme.strokeStrong
                    z: 100
                    Text {
                        id: actTipText
                        anchors.centerIn: parent
                        text: act.modelData.label
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 8
            Layout.preferredHeight: 1
            color: Theme.stroke
            visible: !root.compact && root.actionsExpanded
        }

        Rectangle {
            id: rescanItem
            property bool acceptsSpaceKey: true
            visible: root.compact || root.actionsExpanded
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            radius: Theme.radiusS
            activeFocusOnTab: true
            color: rescanHover.hovered || rescanItem.activeFocus ? Theme.bgGlass : "transparent"
            border.width: rescanItem.activeFocus ? 2 : 0
            border.color: Theme.accent
            Behavior on color { ColorAnimation { duration: Theme.durFast } }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: root.compact ? 0 : 13
                spacing: 12
                Item { Layout.fillWidth: root.compact; visible: root.compact }
                Icon { name: "library"; size: 15; color: Theme.textTertiary }
                Text {
                    visible: !root.compact
                    text: qsTr("Bibliothek neu einlesen")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                Item { Layout.fillWidth: root.compact; visible: root.compact }
            }
            Keys.onReturnPressed: (e) => { root.rescan(); e.accepted = true }
            Keys.onEnterPressed: (e) => { root.rescan(); e.accepted = true }
            Keys.onSpacePressed: (e) => { root.rescan(); e.accepted = true }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Bibliothek neu einlesen")
            Accessible.onPressAction: root.rescan()
            HoverHandler { id: rescanHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.rescan() }
            Rectangle {
                visible: root.compact && (rescanHover.hovered || rescanItem.activeFocus)
                x: rescanItem.width + 6
                y: (rescanItem.height - height) / 2
                width: rescanTipText.implicitWidth + 16
                height: 24
                radius: 6
                color: Theme.bg4
                border.width: 1
                border.color: Theme.strokeStrong
                z: 100
                Text {
                    id: rescanTipText
                    anchors.centerIn: parent
                    text: qsTr("Bibliothek neu einlesen")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
            }
        }

        Text {
            visible: !root.compact
            Layout.fillWidth: true
            Layout.topMargin: 3
            text: "Cadence  ·  GPL-3.0"
            color: Theme.textTertiary
            opacity: 0.75
            font.pixelSize: 10
            font.family: Theme.fontFamily
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
