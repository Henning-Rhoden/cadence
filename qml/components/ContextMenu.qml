import QtQuick
import QtQuick.Controls

// Shared right-click menu. `items` is a list of plain objects:
//   { type: "item",   label, icon, enabled, danger, action }
//   { type: "sep" }
//   { type: "rating", value, onRated }
// The popup lives on the window overlay so it is never clipped by a list row, and is
// positioned in window coordinates (rows pass scenePosition of the right click).
Popup {
    id: root
    property var items: []
    property int currentIndex: -1

    parent: Overlay.overlay
    modal: true
    focus: true
    padding: 6
    width: 236
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
    Overlay.modal: Rectangle { anchors.fill: parent; color: "transparent" }

    /// Opens the menu at a window coordinate, clamped to stay inside the window.
    function openAt(x, y) {
        const w = root.parent ? root.parent.width : 0
        const h = root.parent ? root.parent.height : 0
        root.x = Math.max(8, Math.min(x, w - root.width - 8))
        root.y = Math.max(8, y)
        root.currentIndex = -1
        root.open()
    }
    function actionable(index) {
        if (index < 0 || index >= root.items.length)
            return false
        const entry = root.items[index]
        return entry && entry.type !== "sep" && entry.type !== "rating" && entry.enabled !== false
    }
    function moveCursor(delta) {
        if (root.items.length === 0)
            return
        let next = root.currentIndex
        for (let step = 0; step < root.items.length; ++step) {
            next = (next + delta + root.items.length) % root.items.length
            if (actionable(next)) {
                root.currentIndex = next
                return
            }
        }
    }

    function runAction(entry) {
        root.close()
        if (entry.action)
            entry.action()
    }

    onOpened: {
        UiState.modalCount += 1
        // Height is only known after opening; pull the menu up if it would leave the window.
        const h = root.parent ? root.parent.height : 0
        if (root.y + root.height > h - 8)
            root.y = Math.max(8, h - root.height - 8)
    }

    background: Rectangle {
        radius: Theme.radiusM + 2
        color: Theme.bg2
        border.width: 1
        border.color: Theme.strokeStrong
    }

    contentItem: FocusScope {
        id: menuScope
        implicitHeight: menuColumn.implicitHeight
        implicitWidth: menuColumn.implicitWidth
        focus: true
        Keys.onUpPressed: (e) => { root.moveCursor(-1); e.accepted = true }
        Keys.onDownPressed: (e) => { root.moveCursor(1); e.accepted = true }
        Keys.onReturnPressed: (e) => {
            if (root.actionable(root.currentIndex))
                root.runAction(root.items[root.currentIndex])
            e.accepted = true
        }
        Keys.onEnterPressed: (e) => {
            if (root.actionable(root.currentIndex))
                root.runAction(root.items[root.currentIndex])
            e.accepted = true
        }

        Column {
        id: menuColumn
        width: parent.width
        spacing: 2

        Repeater {
            model: root.items
            delegate: Item {
                id: entry
                required property int index
                required property var modelData
                width: menuColumn.width

                readonly property bool isSep: entry.modelData.type === "sep"
                readonly property bool isRating: entry.modelData.type === "rating"
                readonly property bool enabledItem: entry.isSep || entry.isRating
                                                     || entry.modelData.enabled !== false
                height: entry.isSep ? 9 : (entry.isRating ? 36 : 32)

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radiusS
                    color: (entryMouse.hovered || root.currentIndex === index) && !entry.isSep && entry.enabledItem ? Theme.bg3
                                                                                   : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                }

                Rectangle {
                    visible: entry.isSep
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: 1
                    color: Theme.stroke
                }

                Row {
                    visible: !entry.isSep && !entry.isRating
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 9
                    opacity: entry.enabledItem ? 1 : 0.4

                    Icon {
                        visible: !!(entry.modelData.icon && entry.modelData.icon.length > 0)
                        name: entry.modelData.icon || ""
                        size: 14
                        color: entry.modelData.danger ? Theme.danger : Theme.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: entry.modelData.label || ""
                        color: entry.modelData.danger ? Theme.danger : Theme.textPrimary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        elide: Text.ElideRight
                        width: parent.width - 32
                    }
                }

                RatingStars {
                    visible: entry.isRating
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    rating: entry.isRating ? (entry.modelData.value || 0) : 0
                    size: 16
                    onRated: (v) => {
                        const cb = entry.modelData.onRated
                        root.close()
                        if (cb)
                            cb(v)
                    }
                }

                Accessible.role: entry.isSep ? Accessible.NoRole : Accessible.MenuItem
                Accessible.name: entry.modelData.label || ""
                Accessible.onPressAction: {
                    if (!entry.isSep && !entry.isRating && entry.enabledItem)
                        root.runAction(entry.modelData)
                }
                MouseArea {
                    id: entryMouse
                    anchors.fill: parent
                    enabled: !entry.isRating
                    hoverEnabled: !entry.isSep
                    acceptedButtons: Qt.LeftButton
                    cursorShape: entry.enabledItem && !entry.isSep ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: {
                        if (!entry.isSep && entry.enabledItem)
                            root.runAction(entry.modelData)
                    }
                }
            }
        }
    }
    }
}
