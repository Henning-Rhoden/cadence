import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Tag editor for one or more tracks. Loading and writing run in the background (Player.tags),
// so large batches never freeze the window. Null/undefined field values mean "mixed" across the
// selection and are left unchanged on save unless the user edits them.
Popup {
    id: root
    modal: true
    focus: true
    onOpened: UiState.modalCount += 1
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
    anchors.centerIn: Overlay.overlay
    width: Math.min(560, Overlay.overlay ? Overlay.overlay.width - 48 : 560)
    height: Math.min(640, Overlay.overlay ? Overlay.overlay.height - 48 : 640)
    padding: 24
    // Escape must not drop a running batch; the controller would keep writing in the background.
    closePolicy: root.saving || root.loading ? Popup.NoAutoClose
                                             : Popup.CloseOnEscape

    property var paths: []
    property int trackCount: 0
    property bool loading: false
    property bool saving: false
    property bool loadFailed: false
    property string statusText: ""
    property bool statusError: false
    property bool coverRemove: false
    property string coverPath: ""
    property int loadSerial: 0

    // Working copies. undefined = mixed / leave alone.
    property var fTitle
    property var fArtist
    property var fAlbum
    property var fAlbumArtist
    property var fGenre
    property var fYear
    property var fTrack
    property var fDisc
    property var fComment

    function applyFields(data) {
        root.fTitle = data.title
        root.fArtist = data.artist
        root.fAlbum = data.album
        root.fAlbumArtist = data.albumArtist
        root.fGenre = data.genre
        root.fYear = data.year
        root.fTrack = data.track
        root.fDisc = data.disc
        root.fComment = data.comment
        root.syncFields()
    }

    function syncFields() {
        titleField.text = root.fieldDisplay(root.fTitle)
        artistField.text = root.fieldDisplay(root.fArtist)
        albumField.text = root.fieldDisplay(root.fAlbum)
        albumArtistField.text = root.fieldDisplay(root.fAlbumArtist)
        genreField.text = root.fieldDisplay(root.fGenre)
        commentField.text = root.fieldDisplay(root.fComment)
        yearField.text = root.fieldDisplay(root.fYear)
        trackField.text = root.fieldDisplay(root.fTrack)
        discField.text = root.fieldDisplay(root.fDisc)
    }

    function applyOnline(release, coverFile) {
        if (!release)
            return
        if (release.title)
            root.fAlbum = release.title
        if (release.artist)
            root.fAlbumArtist = release.artist
        if (release.date && release.date.length >= 4)
            root.fYear = parseInt(release.date.substring(0, 4))
        if (coverFile) {
            root.coverPath = coverFile
            root.coverRemove = false
        }
        root.syncFields()
    }

    function openFor(pathList) {
        root.paths = pathList || []
        root.trackCount = root.paths.length
        root.statusText = ""
        root.statusError = false
        root.loadFailed = false
        root.coverRemove = false
        root.coverPath = ""
        root.loading = true
        root.fTitle = root.fArtist = root.fAlbum = root.fAlbumArtist = root.fGenre = undefined
        root.fYear = root.fTrack = root.fDisc = undefined
        root.fComment = undefined
        root.syncFields()
        root.loadSerial += 1
        root.open()
        Player.tags.loadFields(root.paths, root.loadSerial)
    }

    function fileUrl(path) {
        if (!path)
            return ""
        // encodeURIComponent escapes #, ?, % and spaces but also the slashes; restore those.
        return "file://" + encodeURIComponent(String(path)).replace(/%2F/g, "/")
    }

    function fieldDisplay(v) {
        return (v === undefined || v === null) ? "" : String(v)
    }
    function fieldPlaceholder(v) {
        return (v === undefined || v === null) ? qsTr("Verschiedene Werte") : ""
    }

    function save() {
        if (root.loading || root.saving || root.paths.length === 0)
            return
        const fields = {}
        // Only send keys the user can see; null means mixed and must stay untouched.
        function putText(key, editorText, wasMixed) {
            if (wasMixed && editorText.length === 0)
                return // still mixed, leave out
            fields[key] = editorText
        }
        putText("title", titleField.text, root.fTitle === null || root.fTitle === undefined)
        putText("artist", artistField.text, root.fArtist === null || root.fArtist === undefined)
        putText("album", albumField.text, root.fAlbum === null || root.fAlbum === undefined)
        putText("albumArtist", albumArtistField.text,
                root.fAlbumArtist === null || root.fAlbumArtist === undefined)
        putText("genre", genreField.text, root.fGenre === null || root.fGenre === undefined)
        putText("comment", commentField.text, root.fComment === null || root.fComment === undefined)

        function putNum(key, editorText, wasMixed) {
            if (wasMixed && editorText.length === 0)
                return
            if (editorText.length === 0) {
                fields[key] = 0
                return
            }
            const n = parseInt(editorText, 10)
            if (!isNaN(n))
                fields[key] = n
        }
        putNum("year", yearField.text, root.fYear === null || root.fYear === undefined)
        putNum("track", trackField.text, root.fTrack === null || root.fTrack === undefined)
        putNum("disc", discField.text, root.fDisc === null || root.fDisc === undefined)

        root.saving = true
        root.statusError = false
        root.statusText = qsTr("Speichere …")
        Player.tags.saveFields(root.paths, fields, root.coverPath, root.coverRemove)
    }

    Connections {
        target: Player.tags
        function onFieldsLoaded(data) {
            if (!root.visible || data.requestId !== root.loadSerial)
                return // closed, or the result of an older load request
            root.loading = false
            if (data.count === undefined || data.count < 1) {
                // Another tag job is still running (or the file could not be read).
                root.loadFailed = true
                root.statusError = true
                root.statusText = qsTr("Eine Tag-Aktion läuft bereits – bitte kurz warten.")
                return
            }
            root.applyFields(data)
            // Start typing in the title field once the fields are editable.
            titleField.field.forceActiveFocus()
        }
        function onSaveProgress(done, total) {
            if (!root.saving)
                return
            root.statusText = qsTr("Speichere … %1/%2").arg(done).arg(total)
        }
        function onSaveFinished(ok, written, error) {
            if (!root.saving)
                return
            root.saving = false
            if (ok) {
                root.close()
                return
            }
            root.statusError = true
            root.statusText = error.length > 0 ? error : qsTr("Speichern fehlgeschlagen.")
        }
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

    contentItem: Item {
        id: content

        RowLayout {
            id: header
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: Theme.spacingM
            Text {
                text: root.trackCount > 1
                      ? qsTr("Tags bearbeiten (%1 Titel)").arg(root.trackCount)
                      : qsTr("Tags bearbeiten")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL
                font.family: Theme.fontFamily
                font.bold: true
                Layout.fillWidth: true
            }
            Text {
                visible: root.loading
                text: qsTr("Lade …")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            IconButton {
                icon: "close"; iconSize: 16; buttonSize: 32
                tooltip: qsTr("Schließen")
                enabled: !root.saving
                onClicked: root.close()
            }
        }

        Flickable {
            id: flick
            anchors.top: header.bottom
            anchors.topMargin: Theme.spacingM
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: footer.top
            anchors.bottomMargin: Theme.spacingM
            contentHeight: form.implicitHeight
            clip: true
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            contentItem: Rectangle {
                implicitWidth: 6
                radius: 3
                color: Theme.strokeStrong
            }
        }
        ColumnLayout {
            id: form
            width: flick.width
            spacing: Theme.spacingS
            enabled: !root.loading && !root.saving

                TagField {
                    id: titleField
                    onTextEdited: (text) => root.fTitle = text
                    label: qsTr("Titel")
                                        placeholder: root.fieldPlaceholder(root.fTitle)
                }
                TagField {
                    id: artistField
                    onTextEdited: (text) => root.fArtist = text
                    label: qsTr("Interpret")
                                        placeholder: root.fieldPlaceholder(root.fArtist)
                }
                TagField {
                    id: albumField
                    onTextEdited: (text) => root.fAlbum = text
                    label: qsTr("Album")
                                        placeholder: root.fieldPlaceholder(root.fAlbum)
                }
                TagField {
                    id: albumArtistField
                    onTextEdited: (text) => root.fAlbumArtist = text
                    label: qsTr("Albuminterpret")
                                        placeholder: root.fieldPlaceholder(root.fAlbumArtist)
                }
                TagField {
                    id: genreField
                    onTextEdited: (text) => root.fGenre = text
                    label: qsTr("Genre")
                                        placeholder: root.fieldPlaceholder(root.fGenre)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacingS
                    TagField {
                        id: yearField
                        onTextEdited: (text) => root.fYear = text
                        Layout.fillWidth: true
                        label: qsTr("Jahr")
                                                placeholder: root.fieldPlaceholder(root.fYear)
                    }
                    TagField {
                        id: trackField
                        onTextEdited: (text) => root.fTrack = text
                        Layout.fillWidth: true
                        label: qsTr("Titel-Nr.")
                                                placeholder: root.fieldPlaceholder(root.fTrack)
                    }
                    TagField {
                        id: discField
                        onTextEdited: (text) => root.fDisc = text
                        Layout.fillWidth: true
                        label: qsTr("Disc")
                                                placeholder: root.fieldPlaceholder(root.fDisc)
                    }
                }

                TagField {
                    id: commentField
                    onTextEdited: (text) => root.fComment = text
                    label: qsTr("Kommentar")
                                        placeholder: root.fieldPlaceholder(root.fComment)
                }

                // Cover
                Text {
                    text: qsTr("Cover")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacingS
                    RoundedImage {
                        Layout.preferredWidth: 64
                        Layout.preferredHeight: 64
                        radius: Theme.radiusS
                        source: root.coverPath.length > 0
                                ? root.fileUrl(root.coverPath)
                                : (root.paths.length === 1
                                   ? "image://cover/" + encodeURIComponent(root.paths[0])
                                   : "")
                        sourceSize: Qt.size(128, 128)
                        opacity: root.coverRemove ? 0.3 : 1
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        RowLayout {
                            AppButton {
                                text: qsTr("Ersetzen…")
                                tone: 3
                                buttonHeight: 30
                                onClicked: coverDialog.open()
                            }
                            AppButton {
                                text: qsTr("Online suchen…")
                                tone: 3
                                buttonHeight: 30
                                onClicked: {
                                    onlineDialog.searchArtist = root.fieldDisplay(root.fArtist)
                                    onlineDialog.searchAlbum = root.fieldDisplay(root.fAlbum)
                                    onlineDialog.open()
                                }
                            }
                            AppButton {
                                text: qsTr("Entfernen")
                                tone: 3
                                buttonHeight: 30
                                onClicked: {
                                    root.coverRemove = true
                                    root.coverPath = ""
                                }
                            }
                            AppButton {
                                text: qsTr("Behalten")
                                tone: 1
                                buttonHeight: 30
                                visible: root.coverRemove || root.coverPath.length > 0
                                onClicked: {
                                    root.coverRemove = false
                                    root.coverPath = ""
                                }
                            }
                        }
                        Text {
                            text: root.coverRemove ? qsTr("Cover wird entfernt")
                                  : (root.coverPath.length > 0 ? qsTr("Neues Cover gewählt")
                                                               : qsTr("Aktuelles Cover beibehalten"))
                            color: Theme.textTertiary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                        }
                    }
                }
            }
    }

        ColumnLayout {
            id: footer
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: Theme.spacingS
        Text {
            visible: root.statusText.length > 0
            text: root.statusText
            color: root.statusError ? Theme.danger : Theme.textSecondary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            AppButton {
                text: qsTr("Abbrechen")
                tone: 1
                enabled: !root.saving
                onClicked: root.close()
            }
            AppButton {
                text: qsTr("Speichern")
                tone: 0
                enabled: !root.loading && !root.saving && !root.loadFailed
                        && root.paths.length > 0
                onClicked: root.save()
            }
        }
        }
    }

    FileDialog {
        id: coverDialog
        title: qsTr("Cover wählen")
        nameFilters: [ qsTr("Bilder (*.jpg *.jpeg *.png *.webp)"), qsTr("Alle Dateien (*)") ]
        onAccepted: {
            root.coverPath = selectedFile.toLocalFile()
            root.coverRemove = false
        }
    }

    OnlineMetadataDialog {
        id: onlineDialog
        tagEditor: root
    }

    // Reusable labelled text field (inline component, declared in the root object scope).
    component TagField: ColumnLayout {
        id: tagField
        signal textEdited(string text)
        property alias label: lab.text
        property alias text: input.text
        property alias placeholder: input.placeholderText
        property alias field: input
        spacing: 4
        Text {
            id: lab
            color: Theme.textSecondary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }
        TextField {
            id: input
            Layout.fillWidth: true
            onTextEdited: tagField.textEdited(input.text)
            color: Theme.textPrimary
            font.pixelSize: Theme.fontM
            font.family: Theme.fontFamily
            placeholderTextColor: Theme.textTertiary
            background: Rectangle {
                radius: Theme.radiusS
                color: Theme.bg2
                border.width: input.activeFocus ? 2 : 1
                border.color: input.activeFocus ? Theme.accent : Theme.stroke
            }
        }
    }
}
