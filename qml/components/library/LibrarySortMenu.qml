import QtQuick
import QtQuick.Controls

// Library sort button with its popup. The owning view decides when to show it.
Rectangle {
    id: sortButton
    property bool acceptsSpaceKey: true
    property int sortKey: 0
    property bool descending: false
    property bool narrow: false
    property int currentIndex: -1
    signal sortKeyPicked(int key)
    signal descendingToggled()

    // Keyboard cursor: one entry per sort field, the last entry toggles the direction.
    function moveCursor(delta) {
        const count = labels.length + 1
        if (currentIndex < 0)
            currentIndex = delta > 0 ? 0 : count - 1
        else
            currentIndex = (currentIndex + delta + count) % count
    }
    function activateCurrent() {
        if (currentIndex < 0 || currentIndex > labels.length)
            return
        if (currentIndex === labels.length) {
            sortButton.descendingToggled()
        } else {
            sortButton.sortKeyPicked(currentIndex)
            sortPopup.close()
        }
    }

    readonly property var labels: [qsTr("Titel"), qsTr("Künstler"), qsTr("Album"), qsTr("Dauer"),
                                    qsTr("Zuletzt"), qsTr("Bewertung"), qsTr("Wiedergaben"),
                                    qsTr("Jahr")]

    implicitHeight: 36
    implicitWidth: sortRow.implicitWidth + 22
    radius: Theme.radiusS + 2
    color: sortHover.hovered || sortPopup.visible ? Theme.bg3 : Theme.bgGlass
    border.width: 1
    Behavior on color { ColorAnimation { duration: Theme.durFast } }

    Row {
        id: sortRow
        anchors.centerIn: parent
        spacing: 7
        Icon {
            name: "sort"
            size: 13
            color: sortPopup.visible ? Theme.accent : Theme.textSecondary
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            visible: !sortButton.narrow
            text: sortButton.labels[sortButton.sortKey]
            color: Theme.textSecondary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            text: sortButton.descending ? "↓" : "↑"
            color: Theme.textTertiary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Sortierung: %1").arg(sortButton.labels[sortButton.sortKey])
    Accessible.onPressAction: sortPopup.opened ? sortPopup.close() : sortPopup.open()
    activeFocusOnTab: true
    Keys.onSpacePressed: (e) => { if (sortPopup.opened) sortPopup.close(); else sortPopup.open(); e.accepted = true }
    Keys.onReturnPressed: (e) => { if (sortPopup.opened) sortPopup.close(); else sortPopup.open(); e.accepted = true }
    Keys.onEnterPressed: (e) => { if (sortPopup.opened) sortPopup.close(); else sortPopup.open(); e.accepted = true }
    border.color: sortButton.activeFocus ? Theme.accent : (sortPopup.visible ? Theme.strokeStrong : Theme.stroke)
    HoverHandler { id: sortHover; cursorShape: Qt.PointingHandCursor }
    TapHandler { onTapped: sortPopup.opened ? sortPopup.close() : sortPopup.open() }

    Popup {
        id: sortPopup
        parent: sortButton
        x: sortButton.width - width
        y: sortButton.height + 6
        width: 224
        padding: 6
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onOpened: sortButton.currentIndex = sortButton.sortKey
        Overlay.modal: Rectangle { anchors.fill: parent; color: "transparent" }
        background: Rectangle {
            radius: Theme.radiusM + 2
            color: Theme.bg2
            border.width: 1
            border.color: Theme.strokeStrong
        }
        contentItem: FocusScope {
            implicitWidth: sortColumn.implicitWidth
            implicitHeight: sortColumn.implicitHeight
            focus: true
            Keys.onUpPressed: (e) => { sortButton.moveCursor(-1); e.accepted = true }
            Keys.onDownPressed: (e) => { sortButton.moveCursor(1); e.accepted = true }
            Keys.onReturnPressed: (e) => { sortButton.activateCurrent(); e.accepted = true }
            Keys.onEnterPressed: (e) => { sortButton.activateCurrent(); e.accepted = true }
            Keys.onSpacePressed: (e) => { sortButton.activateCurrent(); e.accepted = true }
            Column {
            id: sortColumn
            width: parent.width
            spacing: 2
            Text {
                text: qsTr("SORTIEREN")
                color: Theme.textTertiary
                font.pixelSize: 10
                font.letterSpacing: 1.5
                font.weight: Font.DemiBold
                font.family: Theme.fontFamily
                leftPadding: 10
                topPadding: 6
                bottomPadding: 6
            }
            Repeater {
                model: sortButton.labels
                delegate: Rectangle {
                    id: sortItem
                    required property int index
                    required property string modelData
                    width: sortPopup.width - 12
                    height: 34
                    radius: Theme.radiusS
                    color: sortButton.sortKey === index && sortButton.currentIndex !== index ? Theme.accentSoft
                           : ((sortItemHover.hovered || sortButton.currentIndex === index) ? Theme.bg3 : "transparent")
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 8
                        Icon {
                            name: "check"
                            size: 11
                            color: Theme.accent
                            visible: sortButton.sortKey === index
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: sortItem.modelData
                            color: sortButton.sortKey === index ? Theme.textPrimary : Theme.textSecondary
                            font.pixelSize: Theme.fontS
                            font.family: Theme.fontFamily
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    Accessible.role: Accessible.MenuItem
                    Accessible.name: sortItem.modelData
                    Accessible.selected: sortButton.sortKey === index
                    Accessible.onPressAction: {
                        sortButton.sortKeyPicked(sortItem.index)
                        sortPopup.close()
                    }
                    MouseArea {
                        id: sortItemHover
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            sortButton.sortKeyPicked(sortItem.index)
                            sortPopup.close()
                        }
                    }
                }
            }
            Rectangle { width: parent.width; height: 1; color: Theme.stroke }
            Rectangle {
                width: sortPopup.width - 12
                height: 36
                radius: Theme.radiusS
                color: (directionHover.hovered || sortButton.currentIndex === sortButton.labels.length)
                       ? Theme.bg3 : "transparent"
                Row {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 8
                    Icon {
                        name: "check"
                        size: 11
                        color: Theme.accent
                        visible: sortButton.descending
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: qsTr("Absteigend")
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                MouseArea {
                    id: directionHover
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: sortButton.descendingToggled()
                }
            }
            }
        }
    }
}
