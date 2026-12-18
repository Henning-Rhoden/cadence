pragma Singleton
import QtQuick

// Cross-component UI state that only affects presentation (not playback).
QtObject {
    property Item focusedList: null
    readonly property bool listFocused: focusedList !== null

    /// True while the shortcuts dialog waits for a key press. The global shortcuts are disabled
    /// then, otherwise the window would consume the very key the user wants to assign.
    property bool capturingKeys: false

    /// Number of open modal dialogs; global shortcuts stay off while one is open.
    property int modalCount: 0

    /// Opens the folder that contains `path` in the desktop file manager.
    /// The URL is built in C++ with QUrl::fromLocalFile, so #, ? and % in folder names work.
    function revealInFolder(path) {
        Player.revealInFolder(String(path || ""))
    }
}
