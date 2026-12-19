import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Full rule editor for smart playlists: nested AND/OR groups, typed conditions,
// limit and sorting. Duration is edited in minutes (stored as duration_ms).
// The tree is rendered as a flat indented list so structural edits never depend
// on recursive QML components.
Popup {
    id: root
    modal: true
    onOpened: UiState.modalCount += 1
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
    width: Math.min(880, Overlay.overlay ? Overlay.overlay.width - 60 : 880)
    height: Math.min(680, Overlay.overlay ? Overlay.overlay.height - 60 : 680)
    padding: 24
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape
    focus: true

    property int editingId: 0
    property var rules: ({ matchAll: true, children: [] })
    property var flatRows: []
    property string playlistName: ""
    property int limitCount: 0
    property string sortField: "title"
    property bool sortDesc: false
    property string errorText: ""

    readonly property var fieldKeys: [
        "title", "artist", "album", "genre", "format", "path",
        "year", "duration_ms", "bitrate", "sample_rate", "channels",
        "rating", "play_count", "last_played_ms", "added_ms"
    ]
    readonly property var fieldLabels: [
        qsTr("Titel"), qsTr("Künstler"), qsTr("Album"), qsTr("Genre"), qsTr("Format"), qsTr("Pfad"),
        qsTr("Jahr"), qsTr("Dauer (Minuten)"), qsTr("Bitrate"), qsTr("Samplerate"), qsTr("Kanäle"),
        qsTr("Bewertung"), qsTr("Anzahl Wiedergaben"), qsTr("Zuletzt gespielt"), qsTr("Hinzugefügt")
    ]
    readonly property var sortKeys: [
        "title", "artist", "album", "genre", "year", "duration_ms",
        "rating", "play_count", "added_ms", "last_played_ms", "bitrate", "format"
    ]
    readonly property var sortLabels: [
        qsTr("Titel"), qsTr("Künstler"), qsTr("Album"), qsTr("Genre"), qsTr("Jahr"), qsTr("Dauer"),
        qsTr("Bewertung"), qsTr("Wiedergaben"), qsTr("Hinzugefügt"), qsTr("Zuletzt gespielt"),
        qsTr("Bitrate"), qsTr("Format")
    ]

    function isGroupNode(node) {
        return node !== null && node !== undefined && node.children !== undefined
    }

    function nodeAt(path) {
        var node = rules
        for (var i = 0; i < path.length; ++i) {
            if (!node || !node.children || path[i] < 0 || path[i] >= node.children.length)
                return null
            node = node.children[path[i]]
        }
        return node
    }

    function flatten(node, path, depth, out) {
        out.push({ kind: "group", path: path, depth: depth, matchAll: node.matchAll !== false })
        for (var i = 0; i < node.children.length; ++i) {
            var child = node.children[i]
            var childPath = path.concat([i])
            if (isGroupNode(child))
                flatten(child, childPath, depth + 1, out)
            else
                out.push({ kind: "cond", path: childPath, depth: depth + 1 })
        }
        return out
    }

    function rebuild() {
        flatRows = flatten(rules, [], 0, [])
    }

    function fieldType(field) {
        if (field === "title" || field === "artist" || field === "album" || field === "genre"
                || field === "format" || field === "path")
            return "text"
        if (field === "rg_track_gain" || field === "rg_album_gain"
                || field === "rg_track_peak" || field === "rg_album_peak")
            return "real"
        return "int"
    }

    function opsFor(field) {
        if (fieldType(field) === "text")
            return ["contains", "equals", "starts_with", "ends_with", "is_empty", "is_not_empty"]
        if (field === "last_played_ms" || field === "added_ms")
            return ["eq", "ne", "lt", "le", "gt", "ge", "between", "in_last_days"]
        if (fieldType(field) === "real")
            return ["eq", "lt", "gt", "le", "ge"]
        return ["eq", "ne", "lt", "le", "gt", "ge", "between"]
    }

    function opLabels(field) {
        var ops = opsFor(field)
        var labels = []
        for (var i = 0; i < ops.length; ++i) {
            switch (ops[i]) {
            case "contains": labels.push(qsTr("enthält")); break
            case "equals": labels.push(qsTr("ist gleich")); break
            case "starts_with": labels.push(qsTr("beginnt mit")); break
            case "ends_with": labels.push(qsTr("endet mit")); break
            case "is_empty": labels.push(qsTr("ist leer")); break
            case "is_not_empty": labels.push(qsTr("ist nicht leer")); break
            case "eq": labels.push("="); break
            case "ne": labels.push("≠"); break
            case "lt": labels.push("<"); break
            case "le": labels.push("≤"); break
            case "gt": labels.push(">"); break
            case "ge": labels.push("≥"); break
            case "between": labels.push(qsTr("zwischen")); break
            case "in_last_days": labels.push(qsTr("in den letzten Tagen")); break
            default: labels.push(ops[i])
            }
        }
        return labels
    }

    function fieldLabel(field) {
        const i = fieldKeys.indexOf(field)
        return i >= 0 ? fieldLabels[i] : field
    }

    function addCondition(path) {
        const group = nodeAt(path)
        if (!group || !isGroupNode(group))
            return
        group.children.push({ field: "title", op: "contains", value: "" })
        rebuild()
    }

    function addGroup(path) {
        const group = nodeAt(path)
        if (!group || !isGroupNode(group) || path.length >= 3)
            return
        group.children.push({ matchAll: true, children: [] })
        rebuild()
    }

    function removeNode(path) {
        if (path.length === 0)
            return
        const parent = nodeAt(path.slice(0, path.length - 1))
        if (!parent || !parent.children)
            return
        parent.children.splice(path[path.length - 1], 1)
        rebuild()
    }

    function toggleGroup(path) {
        const group = nodeAt(path)
        if (!group || !isGroupNode(group))
            return
        group.matchAll = group.matchAll === false
        rebuild()
    }

    function setField(path, field) {
        const cond = nodeAt(path)
        if (!cond)
            return
        const typeChanged = fieldType(cond.field) !== fieldType(field)
        cond.field = field
        if (typeChanged) {
            cond.value = ""
            delete cond.value2
        }
        const ops = opsFor(field)
        if (ops.indexOf(cond.op) < 0)
            cond.op = ops[0]
        if (cond.op !== "between")
            delete cond.value2
        if (cond.op === "in_last_days" && !cond.value)
            cond.value = "30"
        rebuild()
    }

    function setOp(path, op) {
        const cond = nodeAt(path)
        if (!cond)
            return
        cond.op = op
        if (op !== "between")
            delete cond.value2
        if (op === "in_last_days" && !cond.value)
            cond.value = "30"
        rebuild()
    }

    function setValue(path, key, text) {
        const cond = nodeAt(path)
        if (cond) {
            cond[key] = text
            rebuild()
        }
    }

    function formatDurationInput(raw) {
        if (raw === undefined || raw === null || raw === "")
            return ""
        const ms = Number(raw)
        if (!isFinite(ms))
            return String(raw)
        const minutes = ms / 60000
        if (Math.abs(minutes - Math.round(minutes)) < 1e-4)
            return String(Math.round(minutes))
        return String(Math.round(minutes * 100) / 100)
    }

    function parseDurationInput(text) {
        const t = String(text).trim().replace(",", ".")
        if (t === "")
            return ""
        if (t.indexOf(":") >= 0) {
            const parts = t.split(":")
            if (parts.length < 2 || parts.length > 3 || parts.some(p => !/^\d+$/.test(p.trim())))
                return undefined
            let h = 0, m = 0, s = 0
            if (parts.length === 2) {
                m = parseInt(parts[0], 10)
                s = parseInt(parts[1], 10)
            } else {
                h = parseInt(parts[0], 10)
                m = parseInt(parts[1], 10)
                s = parseInt(parts[2], 10)
            }
            return String(Math.max(0, (h * 3600 + m * 60 + s) * 1000))
        }
        if (!/^\d+(?:\.\d+)?$/.test(t))
            return undefined
        const minutes = parseFloat(t)
        if (!isFinite(minutes))
            return undefined
        return String(Math.max(0, Math.round(minutes * 60000)))
    }

    function openFor(id) {
        editingId = id
        errorText = ""
        if (id > 0) {
            const info = Player.smartPlaylistInfo(id)
            playlistName = info.name || ""
            limitCount = info.limit || 0
            sortField = sortKeys.indexOf(info.sortField) >= 0 ? info.sortField : "title"
            sortDesc = !!info.sortDesc
            try {
                rules = JSON.parse(info.rulesJson || "{}")
            } catch (e) {
                rules = { matchAll: true, children: [] }
            }
        } else {
            playlistName = ""
            limitCount = 0
            sortField = "title"
            sortDesc = false
            rules = { matchAll: true, children: [] }
        }
        if (!rules || !Array.isArray(rules.children)) {
            rules = { matchAll: true, children: [] }
        }
        // Assign the name explicitly: an earlier user edit broke the text binding, so the
        // field would otherwise keep the name of the previously edited playlist.
        nameInput.text = playlistName
        limitInput.text = limitCount > 0 ? String(limitCount) : ""
        rebuild()
        open()
    }

    function save() {
        const name = playlistName.trim()
        if (name.length === 0) {
            errorText = qsTr("Bitte einen Namen angeben.")
            return
        }
        const json = JSON.stringify(rules)
        const limit = Math.max(0, parseInt(limitCount, 10) || 0)
        const ok = editingId > 0
                ? Player.updateSmartPlaylist(editingId, name, json, limit, sortField, sortDesc)
                : Player.createSmartPlaylist(name, json, limit, sortField, sortDesc) > 0
        if (!ok) {
            errorText = qsTr("Speichern fehlgeschlagen.")
            return
        }
        close()
    }

    background: Rectangle {
        radius: Theme.radiusXL
        color: Theme.bg1
        border.width: 1
        border.color: Theme.strokeStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacingM

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: root.editingId > 0 ? qsTr("Smart Playlist bearbeiten") : qsTr("Neue Smart Playlist")
                color: Theme.textPrimary
                font.pixelSize: Theme.fontXL
                font.family: Theme.fontFamily
                font.bold: true
                Layout.fillWidth: true
            }
            IconButton {
                icon: "close"; iconSize: 15; buttonSize: 32
                tooltip: qsTr("Schließen")
                onClicked: root.close()
            }
        }

        TextField {
            id: nameInput
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            placeholderText: qsTr("Name der Smart Playlist")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontM
            leftPadding: 12
            onTextEdited: root.playlistName = text
            background: Rectangle {
                radius: Theme.radiusS
                color: Theme.bg3
                border.width: nameInput.activeFocus ? 2 : 1
                border.color: nameInput.activeFocus ? Theme.accent : Theme.stroke
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.stroke }

        // ------------------------------------------------------------ rule tree
        ListView {
            id: ruleList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.flatRows
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
            }

            delegate: SmartRuleRow {
                editor: root
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.stroke }

        // ------------------------------------------------------------ options
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: qsTr("Limit")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            TextField {
                id: limitInput
                Layout.preferredWidth: 80
                placeholderText: qsTr("∞")
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontS
                horizontalAlignment: TextInput.AlignRight
                inputMethodHints: Qt.ImhDigitsOnly
                onTextEdited: root.limitCount = Math.max(0, parseInt(text, 10) || 0)
                background: Rectangle {
                    radius: Theme.radiusS
                    color: Theme.bg3
                    border.width: 1
                    border.color: parent.activeFocus ? Theme.accent : Theme.stroke
                }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: qsTr("Sortieren")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            DarkComboBox {
                Layout.preferredWidth: 180
                values: root.sortKeys
                labels: root.sortLabels
                initialValue: root.sortField
                onActivated: (index) => root.sortField = root.sortKeys[index]
            }
            Rectangle {
                id: sortDirToggle
                property bool acceptsSpaceKey: true
                function activate() { root.sortDesc = !root.sortDesc }
                implicitHeight: 28
                implicitWidth: descLabel.implicitWidth + 20
                radius: 14
                color: root.sortDesc ? Theme.accentSoft : Theme.bg3
                border.width: sortDirToggle.activeFocus ? 2 : 1
                border.color: sortDirToggle.activeFocus || root.sortDesc ? Theme.accent : Theme.stroke
                activeFocusOnTab: true
                Keys.onSpacePressed: (e) => { sortDirToggle.activate(); e.accepted = true }
                Keys.onReturnPressed: (e) => { sortDirToggle.activate(); e.accepted = true }
                Keys.onEnterPressed: (e) => { sortDirToggle.activate(); e.accepted = true }
                Text {
                    id: descLabel
                    anchors.centerIn: parent
                    text: root.sortDesc ? qsTr("Absteigend") : qsTr("Aufsteigend")
                    color: root.sortDesc ? Theme.accent : Theme.textSecondary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Sortierrichtung umschalten")
                Accessible.onPressAction: sortDirToggle.activate()
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: sortDirToggle.activate() }
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.stroke }

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: root.errorText
                visible: root.errorText.length > 0
                color: Theme.danger
                font.pixelSize: Theme.fontS
                font.family: Theme.fontFamily
            }
            Item { Layout.fillWidth: true }
            AppButton { text: qsTr("Abbrechen"); tone: 1; onClicked: root.close() }
            AppButton { text: qsTr("Speichern"); tone: 0; onClicked: root.save() }
        }
    }
}
