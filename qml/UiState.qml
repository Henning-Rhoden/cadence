pragma Singleton
import QtQuick

// Cross-component UI state that only affects presentation (not playback).
QtObject {
    property Item focusedList: null
    readonly property bool listFocused: focusedList !== null

    /// Opens the folder that contains `path` in the desktop file manager.
    /// The URL is built in C++ with QUrl::fromLocalFile, so #, ? and % in folder names work.
    function revealInFolder(path) {
        Player.revealInFolder(String(path || ""))
    }
}
