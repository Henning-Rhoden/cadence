pragma Singleton
import QtQuick
import QtCore

// Configurable keyboard shortcuts.
//
// Every global shortcut in Main.qml asks this singleton for its key sequence, so a user can
// reassign it in the shortcuts dialog. Overrides are stored as JSON in QSettings; actions without
// an override fall back to the built-in sequence below.
QtObject {
    id: root

    /// Actions in the order the shortcuts dialog shows them.
    readonly property var actions: [
        { id: "play", label: qsTr("Wiedergabe / Pause"), def: "Space" },
        { id: "previous", label: qsTr("Vorheriger Titel"), def: "P" },
        { id: "next", label: qsTr("Nächster Titel"), def: "N" },
        { id: "seekBack", label: qsTr("5 Sekunden zurück"), def: "Left" },
        { id: "seekFwd", label: qsTr("5 Sekunden vor"), def: "Right" },
        { id: "volUp", label: qsTr("Lauter"), def: "Up" },
        { id: "volDown", label: qsTr("Leiser"), def: "Down" },
        { id: "mute", label: qsTr("Stumm"), def: "M" },
        { id: "shuffle", label: qsTr("Zufallswiedergabe"), def: "S" },
        { id: "repeat", label: qsTr("Wiederholen"), def: "R" },
        { id: "openFiles", label: qsTr("Dateien öffnen"), def: "Ctrl+O" },
        { id: "search", label: qsTr("Bibliothek durchsuchen"), def: "Ctrl+F" },
        { id: "rescan", label: qsTr("Bibliothek neu einlesen"), def: "Ctrl+Shift+R" },
        { id: "about", label: qsTr("Über Cadence"), def: "F1" },
        { id: "shortcuts", label: qsTr("Tastenkürzel anzeigen"), def: "?" },
        { id: "page0", label: qsTr("Seite: Wiedergabe"), def: "1" },
        { id: "page1", label: qsTr("Seite: Warteschlange"), def: "2" },
        { id: "page2", label: qsTr("Seite: Bibliothek"), def: "3" },
        { id: "page3", label: qsTr("Seite: Playlists"), def: "4" },
        { id: "page4", label: qsTr("Seite: Smart Playlists"), def: "5" },
        { id: "page5", label: qsTr("Seite: Radio"), def: "6" },
        { id: "page6", label: qsTr("Seite: Podcasts"), def: "7" },
        { id: "page7", label: qsTr("Seite: Einstellungen"), def: "8" }
    ]

    /// action -> sequence. Only reassigned actions appear here.
    property var bindings: ({})

    // QtObject has no default property, so the store is held explicitly.
    property Settings store: Settings {
        category: "shortcuts"
        property string overrides: "{}"
    }

    Component.onCompleted: restore()

    function restore() {
        try {
            const parsed = JSON.parse(store.overrides)
            bindings = (parsed && typeof parsed === "object") ? parsed : ({})
        } catch (e) {
            bindings = ({})
        }
    }

    function defaultSequence(action) {
        for (let i = 0; i < actions.length; ++i)
            if (actions[i].id === action)
                return actions[i].def
        return ""
    }

    /// Current sequence for an action. Reading the `bindings` property here makes every
    /// `sequence: Keymap.sequence("…")` binding update when a shortcut changes.
    function sequence(action) {
        if (Object.prototype.hasOwnProperty.call(bindings, action))
            return bindings[action] || "" // "" disables an action whose default was taken
        return defaultSequence(action)
    }

    function isCustom(action) {
        return Object.prototype.hasOwnProperty.call(bindings, action)
                && bindings[action] !== defaultSequence(action)
    }

    /// Assigns `sequence` to `action`. A sequence already used by another action is released
    /// there, because two identical global shortcuts would make one of them dead.
    function setBinding(action, seq) {
        if (!seq || action === "")
            return false
        const next = Object.assign({}, bindings)
        // Also disable a conflicting *default* shortcut; deleting only custom overrides
        // left the default active and two actions ran on the same key.
        for (let i = 0; i < actions.length; ++i) {
            const id = actions[i].id
            if (id !== action && sequence(id) === seq)
                next[id] = ""
        }
        next[action] = seq
        bindings = next
        persist()
        return true
    }

    function clearBinding(action) {
        const next = Object.assign({}, bindings)
        delete next[action]
        bindings = next
        persist()
    }

    function resetAll() {
        bindings = ({})
        persist()
    }

    function persist() {
        store.overrides = JSON.stringify(bindings)
    }

    /// "Ctrl+Shift+R" -> "Strg+Umschalt+R" is not needed: Qt accepts the English names.
    /// This only shortens the display in the dialog.
    function displaySequence(action) {
        return sequence(action)
                .replace("Left", "←").replace("Right", "→")
                .replace("Up", "↑").replace("Down", "↓")
                .replace("Space", qsTr("Leertaste"))
    }

    function modifierPrefix(event) {
        let parts = []
        if (event.modifiers & Qt.ControlModifier)
            parts.push("Ctrl")
        if (event.modifiers & Qt.AltModifier)
            parts.push("Alt")
        if (event.modifiers & Qt.ShiftModifier)
            parts.push("Shift")
        if (event.modifiers & Qt.MetaModifier)
            parts.push("Meta")
        return parts.join("+")
    }

    /// Key name for a pressed key, or "" when the press is only a modifier.
    function keyName(event) {
        const key = event.key
        if (key === Qt.Key_Control || key === Qt.Key_Shift || key === Qt.Key_Alt || key === Qt.Key_Meta)
            return ""
        if (key >= Qt.Key_A && key <= Qt.Key_Z)
            return String.fromCharCode(key)
        if (key >= Qt.Key_0 && key <= Qt.Key_9)
            return String.fromCharCode(key)
        if (key >= Qt.Key_F1 && key <= Qt.Key_F35)
            return "F" + (key - Qt.Key_F1 + 1)
        switch (key) {
        case Qt.Key_Space: return "Space"
        case Qt.Key_Left: return "Left"
        case Qt.Key_Right: return "Right"
        case Qt.Key_Up: return "Up"
        case Qt.Key_Down: return "Down"
        case Qt.Key_Return: return "Return"
        case Qt.Key_Enter: return "Enter"
        case Qt.Key_Tab: return "Tab"
        case Qt.Key_Backspace: return "Backspace"
        case Qt.Key_Delete: return "Delete"
        case Qt.Key_Home: return "Home"
        case Qt.Key_End: return "End"
        case Qt.Key_PageUp: return "PageUp"
        case Qt.Key_PageDown: return "PageDown"
        case Qt.Key_Comma: return ","
        case Qt.Key_Period: return "."
        case Qt.Key_Minus: return "-"
        case Qt.Key_Plus: return "+"
        default: break
        }
        const text = String(event.text || "")
        return text.length === 1 ? text : ""
    }

    /// Complete sequence for a key press ("Ctrl+F"), or "" if it cannot be used as a shortcut.
    function sequenceForEvent(event) {
        const name = keyName(event)
        if (name === "")
            return ""
        const prefix = modifierPrefix(event)
        return prefix === "" ? name : prefix + "+" + name
    }
}
