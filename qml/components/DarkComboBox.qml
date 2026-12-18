import QtQuick
import QtQuick.Controls

// Compact dark combo box used by the smart-playlist editor.
// `initialValue` is the externally controlled selection; `value` is the read-only
// current selection. Keeping them separate means user selections never break the
// caller's binding (important when the editor reloads another playlist).
ComboBox {
    id: root
    property var values: []
    property var labels: []
    property string initialValue: ""
    readonly property string value: currentIndex >= 0 && currentIndex < values.length
                                        ? String(values[currentIndex]) : ""

    implicitHeight: 32
    implicitWidth: 140
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontS

    model: root.labels
    currentIndex: Math.max(0, root.values.indexOf(root.initialValue))
    onInitialValueChanged: root.currentIndex = Math.max(0, root.values.indexOf(root.initialValue))
    onValuesChanged: root.currentIndex = Math.max(0, root.values.indexOf(root.initialValue))

    palette.text: Theme.textPrimary
    palette.buttonText: Theme.textPrimary
    palette.base: Theme.bg3
    palette.window: Theme.bg2
    palette.highlight: Theme.accentSoft

    background: Rectangle {
        radius: Theme.radiusS
        color: Theme.bg3
        border.width: root.activeFocus ? 2 : 1
        border.color: root.activeFocus ? Theme.accent : Theme.stroke
    }
    contentItem: Text {
        leftPadding: 10
        rightPadding: 22
        text: root.displayText
        color: Theme.textPrimary
        font: root.font
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
    indicator: Icon {
        x: root.width - width - 8
        y: (root.height - height) / 2
        name: "back"
        size: 11
        rotation: -90
        color: Theme.textTertiary
    }
    delegate: ItemDelegate {
        id: delegateRoot
        required property var modelData
        required property int index
        width: root.width
        height: 30
        contentItem: Text {
            text: modelData
            color: delegateRoot.hovered ? Theme.textPrimary : Theme.textSecondary
            font: root.font
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            leftPadding: 10
        }
        background: Rectangle {
            radius: Theme.radiusS
            color: delegateRoot.hovered ? Theme.bg4 : "transparent"
        }
    }
}
