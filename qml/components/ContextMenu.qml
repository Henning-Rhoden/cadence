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

    parent: Overlay.overlay
    modal: false
    focus: true
    padding: 6
    width: 236
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    /// Opens the menu at a window coordinate, clamped to stay inside the window.
    function openAt(x, y) {
        const w = root.parent ? root.parent.width : 0
        const h = root.parent ? root.parent.height : 0
        root.x = Math.max(8, Math.min(x, w - root.width - 8))
        root.y = Math.max(8, y)
        root.open()
    }

    function runAction(entry) {
        root.close()
        if (entry.action)
            entry.action()
    }

    onOpened: {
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

    contentItem: Column {
        spacing: 2

        Repeater {
            model: root.items
            delegate: Item {
                id: entry
                required property var modelData
                width: root.width - 12

                readonly property bool isSep: entry.modelData.type === "sep"
                readonly property bool isRating: entry.modelData.type === "rating"
                readonly property bool enabledItem: entry.isSep || entry.isRating
                                                     || entry.modelData.enabled !== false
                height: entry.isSep ? 9 : (entry.isRating ? 36 : 32)

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radiusS
                    color: entryHover.hovered && !entry.isSep && entry.enabledItem ? Theme.bg3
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
                HoverHandler {
                    id: entryHover
                    enabled: !entry.isSep
                    cursorShape: entry.enabledItem ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
                TapHandler {
                    enabled: !entry.isSep && !entry.isRating && entry.enabledItem
                    onTapped: root.runAction(entry.modelData)
                }
            }
        }
    }
}
