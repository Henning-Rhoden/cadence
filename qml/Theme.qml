pragma Singleton
import QtQuick

// Cadence design tokens – warm, editorial "studio dark" system.
// Near-black browns, parchment text and a restrained amber/copper accent.
QtObject {
    // 0 = studio dark, 1 = parchment light, 2 = high contrast
    readonly property int mode: Player.theme
    readonly property bool light: mode === 1
    readonly property bool contrast: mode === 2

    // ---- surfaces ----
    readonly property color bg0: light ? "#F4EFE7" : (contrast ? "#000000" : "#0A0908")
    readonly property color bg1: light ? "#EDE6DB" : (contrast ? "#080808" : "#11100E")
    readonly property color bg2: light ? "#E6DDD0" : (contrast ? "#111111" : "#171512")
    readonly property color bg3: light ? "#DCD1C1" : (contrast ? "#1E1E1E" : "#201D19")
    readonly property color bg4: light ? "#CFC1AE" : (contrast ? "#2C2C2C" : "#2C2721")
    readonly property color bgGlass: light ? Qt.rgba(0, 0, 0, 0.045) : Qt.rgba(1, 0.96, 0.90, 0.035)
    readonly property color bgDeep: light ? "#F8F3EB" : (contrast ? "#000000" : "#0C0F19")
    readonly property color playerBar: light ? "#EFE8DE" : (contrast ? "#050505" : "#0D0C0A")
    readonly property color cardRaisedTop: light ? "#E0D5C6" : (contrast ? "#191919" : "#24201B")
    readonly property color cardRaisedBottom: light ? "#D6C9B8" : (contrast ? "#101010" : "#171310")
    readonly property color cardTop: light ? "#E8DFD3" : (contrast ? "#151515" : "#1C1814")
    readonly property color cardBottom: light ? "#DED2C2" : (contrast ? "#0D0D0D" : "#12100D")
    readonly property color coverGlow: light ? "#B58A5E" : "#6E4A2E"
    readonly property color accentWash: Qt.rgba(0.906, 0.643, 0.361, light ? 0.16 : 0.10)
    readonly property color accentLine: Qt.rgba(0.906, 0.643, 0.361, 0.55)
    readonly property color scrim: Qt.rgba(0, 0, 0, light ? 0.35 : 0.62)
    readonly property color shadowSoft: Qt.rgba(0, 0, 0, light ? 0.28 : 0.55)
    readonly property color overlaySoft: Qt.rgba(0, 0, 0, light ? 0.18 : 0.35)
    readonly property color overlayMedium: Qt.rgba(0, 0, 0, light ? 0.3 : 0.5)
    readonly property color nowScrimTop: Qt.rgba(light ? 0.96 : 0.039, light ? 0.93 : 0.035,
                                                light ? 0.88 : 0.031, light ? 0.55 : 0.55)
    readonly property color nowScrimBottom: Qt.rgba(light ? 0.96 : 0.039, light ? 0.93 : 0.035,
                                                   light ? 0.88 : 0.031, light ? 0.86 : 0.86)
    readonly property color hairlineLight: Qt.rgba(1, 0.93, 0.84, light ? 0.2 : 0.12)
    readonly property color accentBorder: Qt.rgba(0.906, 0.643, 0.361, 0.32)
    readonly property color onAccentHairline: Qt.rgba(1, 0.94, 0.84, 0.24)
    readonly property color stroke: light ? "#C9BCA9" : (contrast ? "#5A5A5A" : "#2A251F")
    readonly property color strokeStrong: light ? "#A8967F" : (contrast ? "#8C8C8C" : "#463D32")

    // ---- text ----
    readonly property color textPrimary: light ? "#241C13" : (contrast ? "#FFFFFF" : "#F7F1E7")
    readonly property color textSecondary: light ? "#5E5143" : (contrast ? "#E2E2E2" : "#C1B5A4")
    readonly property color textTertiary: light ? "#7A6B5B" : (contrast ? "#BFBFBF" : "#958A7B")
    readonly property color textOnAccent: light ? "#FFF9EF" : "#1B1207"

    // ---- accent (amber / copper) ----
    readonly property color accent: contrast ? "#FFC46B" : "#E7A45C"
    readonly property color accentHover: contrast ? "#FFD694" : "#F2B979"
    readonly property color accentPressed: contrast ? "#E5A84F" : "#D18C45"
    readonly property color accentAlt: "#C97C4F"
    readonly property color accentSoft: Qt.rgba(0.906, 0.643, 0.361, light ? 0.18 : 0.14)
    readonly property color accentGlow: Qt.rgba(0.906, 0.643, 0.361, 0.24)
    readonly property color danger: light ? "#B23A2A" : "#E97F6D"
    readonly property color success: light ? "#2F7A42" : "#8FC79B"

    // ---- geometry ----
    readonly property int radiusS: 8
    readonly property int radiusM: 12
    readonly property int radiusL: 16
    readonly property int radiusXL: 22
    readonly property int spacingXS: 4
    readonly property int spacingS: 8
    readonly property int spacingM: 14
    readonly property int spacingL: 24
    readonly property int spacingXL: 36
    // Sidebar grows with the UI scale so navigation labels and actions keep fitting.
    readonly property int sidebarWidth: Math.round(236 * scale)
    readonly property int sidebarCompactWidth: 76
    readonly property int playerBarHeight: 104
    readonly property int topBarHeight: 54
    readonly property int pagePadding: 34
    readonly property int contentMaxWidth: 1240
    readonly property int rowHeight: 56

    // ---- type ----
    // First installed family from the stack; falls back to the platform UI font.
    readonly property string fontFamily: {
        var wanted = ["Inter", "Noto Sans", "Cantarell", "DejaVu Sans", "Liberation Sans"]
        var families = Qt.fontFamilies()
        for (var i = 0; i < wanted.length; ++i)
            if (families.indexOf(wanted[i]) !== -1) return wanted[i]
        return Qt.application.font.family
    }
    readonly property real scale: Player.uiScale
    readonly property int fontXS: Math.round(11 * scale)
    readonly property int fontS: Math.round(12 * scale)
    readonly property int fontM: Math.round(14 * scale)
    readonly property int fontL: Math.round(16 * scale)
    readonly property int fontXL: Math.round(26 * scale)
    readonly property int fontXXL: Math.round(34 * scale)
    readonly property int fontDisplay: Math.round(48 * scale)

    // ---- motion ----
    readonly property int durFast: 110
    readonly property int durBase: 180
    readonly property int durSlow: 320
    readonly property int easeOut: Easing.OutCubic
    readonly property int easeSpring: Easing.OutBack
}
