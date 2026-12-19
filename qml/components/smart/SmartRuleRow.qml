import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One row of the flattened rule tree: either a group header (AND/OR, add/remove) or a
// condition row (field, operator, value). All edits go through the editor's model helpers.
Item {
    id: ruleRow
    required property var modelData
    required property var editor // SmartPlaylistEditor popup

    width: ListView.view.width
    height: modelData.kind === "group" ? 42 : 46

    // ---------------------------------------------------- group header
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8 + Math.min(ruleRow.modelData.depth, 3) * 20
        anchors.rightMargin: 8
        spacing: 8
        visible: ruleRow.modelData.kind === "group"

        Rectangle {
            id: andToggle
            property bool acceptsSpaceKey: true
            function activate() { ruleRow.editor.toggleGroup(ruleRow.modelData.path) }
            implicitHeight: 28
            implicitWidth: andLabel.implicitWidth + 20
            radius: 14
            color: ruleRow.modelData.matchAll ? Theme.accentSoft : Theme.bg3
            border.width: andToggle.activeFocus ? 2 : 1
            border.color: andToggle.activeFocus || ruleRow.modelData.matchAll ? Theme.accent : Theme.stroke
            activeFocusOnTab: true
            Keys.onSpacePressed: (e) => { andToggle.activate(); e.accepted = true }
            Keys.onReturnPressed: (e) => { andToggle.activate(); e.accepted = true }
            Keys.onEnterPressed: (e) => { andToggle.activate(); e.accepted = true }
            Text {
                id: andLabel
                anchors.centerIn: parent
                text: ruleRow.modelData.matchAll ? qsTr("UND") : qsTr("ODER")
                color: ruleRow.modelData.matchAll ? Theme.accent : Theme.textSecondary
                font.pixelSize: Theme.fontXS
                font.bold: true
                font.family: Theme.fontFamily
            }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Verknüpfung umschalten")
            Accessible.onPressAction: andToggle.activate()
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: andToggle.activate() }
        }
        Text {
            text: qsTr("Gruppe")
            color: Theme.textSecondary
            font.pixelSize: Theme.fontS
            font.family: Theme.fontFamily
        }
        Item { Layout.fillWidth: true }
        IconButton {
            icon: "plus"
            iconSize: 12
            buttonSize: 26
            tooltip: qsTr("Bedingung hinzufügen")
            onClicked: ruleRow.editor.addCondition(ruleRow.modelData.path)
        }
        IconButton {
            icon: "folder"
            iconSize: 12
            buttonSize: 26
            tooltip: qsTr("Untergruppe hinzufügen")
            onClicked: ruleRow.editor.addGroup(ruleRow.modelData.path)
        }
        IconButton {
            visible: ruleRow.modelData.depth > 0
            icon: "close"
            iconSize: 11
            buttonSize: 24
            iconColor: Theme.danger
            tooltip: qsTr("Gruppe entfernen")
            onClicked: ruleRow.editor.removeNode(ruleRow.modelData.path)
        }
    }

    // ---------------------------------------------------- condition row
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8 + Math.min(ruleRow.modelData.depth, 3) * 20
        anchors.rightMargin: 8
        spacing: 6
        visible: ruleRow.modelData.kind === "cond"

        DarkComboBox {
            Layout.preferredWidth: 150
            values: ruleRow.editor.fieldKeys
            labels: ruleRow.editor.fieldLabels
            initialValue: {
                const c = ruleRow.editor.nodeAt(ruleRow.modelData.path)
                return c && c.field ? c.field : "title"
            }
            onActivated: (index) => ruleRow.editor.setField(ruleRow.modelData.path,
                                                            ruleRow.editor.fieldKeys[index])
        }

        DarkComboBox {
            Layout.preferredWidth: 146
            values: ruleRow.editor.opsFor(ruleRow.editor.nodeAt(ruleRow.modelData.path)
                                          ? ruleRow.editor.nodeAt(ruleRow.modelData.path).field : "title")
            labels: ruleRow.editor.opLabels(ruleRow.editor.nodeAt(ruleRow.modelData.path)
                                            ? ruleRow.editor.nodeAt(ruleRow.modelData.path).field : "title")
            initialValue: {
                const c = ruleRow.editor.nodeAt(ruleRow.modelData.path)
                return c && c.op ? c.op : "contains"
            }
            onActivated: (index) => ruleRow.editor.setOp(ruleRow.modelData.path, values[index])
        }

        TextField {
            readonly property var cond: ruleRow.editor.nodeAt(ruleRow.modelData.path)
            readonly property bool durationField: cond && cond.field === "duration_ms"
            Layout.fillWidth: true
            visible: !cond || (cond.op !== "is_empty" && cond.op !== "is_not_empty")
            placeholderText: durationField ? qsTr("Minuten")
                             : (cond && cond.op === "in_last_days" ? qsTr("Tage") : qsTr("Wert"))
            text: durationField ? ruleRow.editor.formatDurationInput(cond.value)
                                : (cond ? (cond.value === undefined ? "" : cond.value) : "")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontS
            leftPadding: 8
            onTextEdited: {
                const parsed = durationField ? ruleRow.editor.parseDurationInput(text) : text
                if (parsed !== undefined)
                    ruleRow.editor.setValue(ruleRow.modelData.path, "value", parsed)
            }
            background: Rectangle {
                radius: Theme.radiusS
                color: Theme.bg3
                border.width: 1
                border.color: parent.activeFocus ? Theme.accent : Theme.stroke
            }
        }
        TextField {
            readonly property var cond: ruleRow.editor.nodeAt(ruleRow.modelData.path)
            readonly property bool durationField: cond && cond.field === "duration_ms"
            Layout.preferredWidth: 88
            visible: cond && cond.op === "between"
            placeholderText: durationField ? qsTr("bis, Min.") : qsTr("bis")
            text: durationField ? ruleRow.editor.formatDurationInput(cond && cond.value2)
                                : (cond && cond.value2 !== undefined ? cond.value2 : "")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontS
            leftPadding: 8
            onTextEdited: {
                const parsed = durationField ? ruleRow.editor.parseDurationInput(text) : text
                if (parsed !== undefined)
                    ruleRow.editor.setValue(ruleRow.modelData.path, "value2", parsed)
            }
            background: Rectangle {
                radius: Theme.radiusS
                color: Theme.bg3
                border.width: 1
                border.color: parent.activeFocus ? Theme.accent : Theme.stroke
            }
        }
        IconButton {
            icon: "close"
            iconSize: 11
            buttonSize: 24
            iconColor: Theme.danger
            tooltip: qsTr("Bedingung entfernen")
            onClicked: ruleRow.editor.removeNode(ruleRow.modelData.path)
        }
    }
}
