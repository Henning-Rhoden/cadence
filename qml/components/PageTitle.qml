import QtQuick

// Consistent page heading block: eyebrow, title, subtitle.
Column {
    id: root
    property string eyebrow: ""
    property string title: ""
    property string subtitle: ""
    spacing: 3

    Text {
        visible: root.eyebrow.length > 0
        text: root.eyebrow.toUpperCase()
        color: Theme.accent
        font.pixelSize: Theme.fontXS
        font.letterSpacing: 1.6
        font.weight: Font.DemiBold
        font.family: Theme.fontFamily
    }
    Text {
        text: root.title
        color: Theme.textPrimary
        font.pixelSize: Theme.fontXXL
        font.weight: Font.DemiBold
        font.letterSpacing: -0.4
        font.family: Theme.fontFamily
    }
    Text {
        visible: root.subtitle.length > 0
        text: root.subtitle
        color: Theme.textSecondary
        font.pixelSize: Theme.fontS
        font.family: Theme.fontFamily
    }
}
