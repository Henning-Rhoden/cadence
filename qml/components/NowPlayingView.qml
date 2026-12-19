import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import Cadence

Item {
    id: root
    clip: true
    signal addFolderRequested()
    signal openFilesRequested()
    signal queueRequested()

    readonly property string formatLabel: {
        var p = String(Player.path).split(/[?#]/)[0]
        var slash = p.lastIndexOf("/")
        var i = p.lastIndexOf(".")
        return i > slash ? p.substring(i + 1).toUpperCase() : ""
    }
    readonly property bool showUpNext: width >= 1120

    // Dominant colours of the current cover art; drives the ambient wash and the spectrum ring.
    // The palette is computed off the UI thread; `revision` re-evaluates this binding when ready.
    readonly property var palette: {
        Palette.revision
        return Palette.forPath(Player.path)
    }
    readonly property color paletteA: palette && palette.length > 0 ? palette[0] : Theme.accent
    readonly property color paletteB: palette && palette.length > 1 ? palette[1] : Theme.accentAlt

    // ------------------------------------------------ ambient cover wash
    Image {
        id: bgSrc
        anchors.fill: parent
        source: Player.coverSource
        sourceSize: Qt.size(96, 96)
        fillMode: Image.PreserveAspectCrop
        visible: false
        asynchronous: true
    }
    MultiEffect {
        anchors.fill: parent
        source: bgSrc
        blurEnabled: true
        blur: 1.0
        blurMax: 80
        saturation: 0.55
        brightness: -0.58
        opacity: bgSrc.status === Image.Ready && Player.hasTrack ? 0.42 : 0
        Behavior on opacity { NumberAnimation { duration: 700 } }
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.nowScrimTop }
            GradientStop { position: 0.55; color: Theme.nowScrimBottom }
            GradientStop { position: 1.0; color: Theme.bg0 }
        }
    }
    Rectangle {
        width: 520
        height: 520
        radius: 260
        x: parent.width * 0.5 - width * 0.5
        y: -height * 0.55
        color: root.paletteA
        opacity: Player.hasTrack ? 0.07 : 0.045
        Behavior on color { ColorAnimation { duration: 700 } }
    }
    Rectangle {
        width: 420
        height: 420
        radius: 210
        x: parent.width * 0.5 - width * 0.28
        y: parent.height - height * 0.55
        color: root.paletteB
        opacity: Player.hasTrack ? 0.035 : 0.02
        Behavior on color { ColorAnimation { duration: 700 } }
    }

    // ------------------------------------------------ hero
    RowLayout {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -6
        width: Math.min(parent.width - 88, root.showUpNext ? 1128 : 1000)
        spacing: root.showUpNext ? 34 : 48
        visible: Player.hasTrack

        // Cover
        Item {
            id: coverBox
            Layout.preferredWidth: Math.min(root.height - 150,
                                            root.showUpNext
                                                ? Math.max(286, Math.min(356, root.width - 780))
                                                : root.width * 0.36,
                                            380)
            Layout.preferredHeight: Layout.preferredWidth
            Layout.alignment: Qt.AlignVCenter
            scale: 1.0 + Player.level * 0.012
            Behavior on scale { NumberAnimation { duration: 90 } }

            // Live spectrum crown above the artwork: 28 bars on a half circle, bass in the
            // middle, treble at the ends. Fed by the engine's analyzer, decays to dots when
            // paused. Bars sit outside the cover so the artwork stays untouched.
            Item {
                id: aura
                anchors.fill: parent
                visible: Player.hasTrack
                readonly property real crownRadius: width * 0.56 + 10

                Repeater {
                    model: 28
                    delegate: Rectangle {
                        required property int index
                        readonly property real t: (index + 0.5) / 28          // 0 … 1, left → right
                        readonly property int band: Math.min(31, Math.round(Math.abs(t - 0.5) * 2 * 31))
                        readonly property real amp: Player.spectrum.length > band
                                                    ? Player.spectrum[band] : 0
                        // 147° … 33° arc: stays above the artwork, never spills sideways.
                        readonly property real angle: -Math.PI * 0.82 + t * Math.PI * 0.64
                        width: 2.5
                        height: 3 + amp * 30
                        radius: width / 2
                        color: Qt.rgba(root.paletteA.r + (root.paletteB.r - root.paletteA.r) * Math.abs(t - 0.5) * 2,
                                       root.paletteA.g + (root.paletteB.g - root.paletteA.g) * Math.abs(t - 0.5) * 2,
                                       root.paletteA.b + (root.paletteB.b - root.paletteA.b) * Math.abs(t - 0.5) * 2,
                                       0.45 + amp * 0.45)
                        x: aura.width / 2 + Math.cos(angle) * aura.crownRadius - width / 2
                        y: aura.height / 2 + Math.sin(angle) * aura.crownRadius - height
                        transformOrigin: Item.Bottom
                        rotation: angle * 180 / Math.PI + 90
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: -16
                radius: Theme.radiusXL + 9
                color: root.paletteA
                opacity: 0.08
                Behavior on color { ColorAnimation { duration: 700 } }
            }
            Rectangle {
                id: frame
                anchors.fill: parent
                radius: Theme.radiusXL
                color: Theme.bg2
                border.width: 1
                border.color: Theme.hairlineLight
                RoundedImage {
                    anchors.fill: parent
                    anchors.margins: 1
                    radius: Theme.radiusXL - 1
                    source: Player.coverSource
                    sourceSize: Qt.size(760, 760)
                }
            }
        }

        // Details
        ColumnLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: root.showUpNext ? 436 : 520
            Layout.alignment: Qt.AlignVCenter
            spacing: 0

            RowLayout {
                spacing: 9
                Rectangle {
                    implicitWidth: 6; implicitHeight: 6; radius: 3
                    color: Player.playing ? Theme.accent : Theme.textTertiary
                    SequentialAnimation on opacity {
                        running: Player.playing
                        loops: Animation.Infinite
                        NumberAnimation { from: 1; to: 0.35; duration: 900; easing.type: Easing.InOutQuad }
                        NumberAnimation { from: 0.35; to: 1; duration: 900; easing.type: Easing.InOutQuad }
                    }
                }
                Text {
                    text: Player.playing ? qsTr("JETZT LÄUFT") : qsTr("PAUSIERT")
                    color: Theme.accent
                    font.pixelSize: Theme.fontXS
                    font.letterSpacing: 2.0
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }
                Pill {
                    visible: root.formatLabel.length > 0
                    text: root.formatLabel
                    tone: Theme.textTertiary
                    Layout.leftMargin: 2
                }
            }

            Item { Layout.preferredHeight: 18 }

            Text {
                Layout.fillWidth: true
                text: Player.title
                color: Theme.textPrimary
                font.pixelSize: root.width < 1120 ? Theme.fontXXL + 6 : Theme.fontDisplay
                font.weight: Font.Bold
                font.letterSpacing: -1.0
                font.family: Theme.fontFamily
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            Item { Layout.preferredHeight: 8 }
            Text {
                Layout.fillWidth: true
                text: Player.artist || qsTr("Unbekannter Künstler")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontXL - 4
                font.family: Theme.fontFamily
                elide: Text.ElideRight
            }

            RowLayout {
                visible: Player.album.length > 0
                spacing: 7
                Layout.topMargin: 10
                Icon { name: "disc"; size: 13; color: Theme.textTertiary }
                Text {
                    Layout.fillWidth: true
                    text: Player.album
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontM
                    font.family: Theme.fontFamily
                    elide: Text.ElideRight
                }
            }

            RatingStars {
                visible: Player.hasTrack
                rating: Player.trackRating
                size: 17
                Layout.topMargin: 10
                onRated: (v) => Player.setTrackRating(v)
            }

            Item { Layout.preferredHeight: 26 }

            WaveformItem {
                id: heroWave
                Layout.fillWidth: true
                Layout.preferredHeight: 54
                source: Player.path
                progress: Player.progress
                playedColor: Theme.accent
                restColor: Theme.bg4
                hoverColor: Theme.accentHover
                onSeekRequested: (f) => Player.seekFraction(f)
                NumberAnimation on reveal {
                    id: heroReveal
                    from: 0; to: 1; duration: 900
                    easing.type: Easing.OutCubic
                    running: false
                }
                onReadyChanged: { if (ready) heroReveal.restart(); else reveal = 0 }

                Rectangle {
                    id: heroTip
                    visible: heroWave.hoverFraction >= 0
                    enabled: false
                    x: Math.max(0, Math.min(heroWave.width - width,
                                           heroWave.hoverFraction * heroWave.width - width / 2))
                    y: -height - 6
                    width: heroTipText.implicitWidth + 12
                    height: 20
                    radius: 6
                    color: Theme.bg4
                    border.width: 1
                    border.color: Theme.strokeStrong
                    z: 5
                    Text {
                        id: heroTipText
                        anchors.centerIn: parent
                        text: Player.formatTime(Player.durationMs * heroWave.hoverFraction)
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontXS
                        font.family: Theme.fontFamily
                        font.features: { "tnum": 1 }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 2
                Text {
                    text: Player.formatTime(Player.positionMs)
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                    font.features: { "tnum": 1 }
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: Player.formatTime(Player.durationMs)
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                    font.features: { "tnum": 1 }
                }
            }

            Item { Layout.preferredHeight: 16 }

            RowLayout {
                spacing: 6
                PlayButton {
                    buttonSize: 56
                    iconSize: 20
                    playing: Player.playing
                    onClicked: Player.togglePlay()
                }
                Item { Layout.preferredWidth: 6 }
                IconButton {
                    icon: "prev"; iconSize: 18; buttonSize: 40; iconColor: Theme.textPrimary
                    tooltip: qsTr("Zurück"); onClicked: Player.previous()
                }
                IconButton {
                    icon: "next"; iconSize: 18; buttonSize: 40; iconColor: Theme.textPrimary
                    tooltip: qsTr("Weiter"); onClicked: Player.next()
                }
                Item { Layout.preferredWidth: 6 }
                IconButton {
                    icon: "shuffle"; iconSize: 16; buttonSize: 36
                    active: Player.shuffle
                    tooltip: qsTr("Zufall")
                    onClicked: Player.shuffle = !Player.shuffle
                }
                IconButton {
                    icon: Player.repeatMode === 2 ? "repeat-one" : "repeat"
                    iconSize: 16; buttonSize: 36
                    active: Player.repeatMode !== 0
                    tooltip: [qsTr("Wiederholen: aus"), qsTr("Alle wiederholen"), qsTr("Titel wiederholen")][Player.repeatMode]
                    onClicked: Player.cycleRepeat()
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    implicitHeight: 36
                    implicitWidth: queueRow.implicitWidth + 26
                    radius: 18
                    color: queueHover.hovered ? Theme.bg3 : Theme.bgGlass
                    border.width: 1
                    border.color: Theme.stroke
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                    Row {
                        id: queueRow
                        anchors.centerIn: parent
                        spacing: 8
                        Icon { name: "queue"; size: 14; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                        Text {
                            text: qsTr("Warteschlange")
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontS
                            font.family: Theme.fontFamily
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Rectangle {
                            width: 18; height: 18; radius: 9
                            color: Theme.bg3
                            Text {
                                anchors.centerIn: parent
                                text: Player.queue.count
                                color: Theme.textTertiary
                                font.pixelSize: 10
                                font.family: Theme.fontFamily
                            }
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Warteschlange")
                    Accessible.onPressAction: root.queueRequested()
                    HoverHandler { id: queueHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.queueRequested() }
                }
            }
        }

        // Up next
        Rectangle {
            visible: root.showUpNext
            Layout.preferredWidth: 272
            Layout.maximumWidth: 272
            Layout.alignment: Qt.AlignVCenter
            implicitHeight: upNextColumn.implicitHeight + 30
            radius: Theme.radiusL
            color: Theme.bg2
            border.width: 1
            border.color: Theme.stroke

            ColumnLayout {
                id: upNextColumn
                anchors.fill: parent
                anchors.margins: 15
                spacing: 7

                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 2
                    Text {
                        text: qsTr("ALS NÄCHSTES")
                        color: Theme.textTertiary
                        font.pixelSize: 10
                        font.letterSpacing: 1.5
                        font.weight: Font.DemiBold
                        font.family: Theme.fontFamily
                        Layout.fillWidth: true
                    }
                    Text {
                        text: Player.queue.count
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontXS
                        font.family: Theme.fontFamily
                    }
                }

                Repeater {
                    model: Player.upNext
                    delegate: Rectangle {
                        id: upRow
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredHeight: 54
                        radius: Theme.radiusS
                        color: upHover.hovered ? Theme.bg3 : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.durFast } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 10
                            Rectangle {
                                Layout.preferredWidth: 36
                                Layout.preferredHeight: 36
                                radius: 8
                                color: Theme.bg3
                                RoundedImage {
                                    anchors.fill: parent
                                    radius: 8
                                    source: upRow.modelData.path.length > 0
                                            ? "image://cover/" + encodeURIComponent(upRow.modelData.path)
                                              + "?t=" + Player.coverVersion : ""
                                    sourceSize: Qt.size(76, 76)
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Text {
                                    Layout.fillWidth: true
                                    text: upRow.modelData.title
                                    color: Theme.textPrimary
                                    font.pixelSize: Theme.fontS
                                    font.weight: Font.Medium
                                    font.family: Theme.fontFamily
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: upRow.modelData.artist
                                    color: Theme.textTertiary
                                    font.pixelSize: Theme.fontXS
                                    font.family: Theme.fontFamily
                                    elide: Text.ElideRight
                                }
                            }
                            Text {
                                text: Player.formatTime(upRow.modelData.durationMs)
                                color: Theme.textTertiary
                                font.pixelSize: 10
                                font.family: Theme.fontFamily
                                font.features: { "tnum": 1 }
                            }
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: upRow.modelData.title
                        Accessible.onPressAction: Player.playQueueIndex(upRow.modelData.row)
                        HoverHandler { id: upHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: Player.playQueueIndex(upRow.modelData.row) }
                    }
                }

                Text {
                    visible: Player.upNext.length === 0
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.bottomMargin: 8
                    text: qsTr("Nichts weiter in der Warteschlange")
                    color: Theme.textTertiary
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.stroke
                    Layout.topMargin: 2
                }

                Rectangle {
                    id: queueLink
                    property bool acceptsSpaceKey: true
                    readonly property string label: Player.queue.count > 0
                                                    ? qsTr("Warteschlange öffnen (%1)").arg(Player.queue.count)
                                                    : qsTr("Warteschlange öffnen")
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    radius: 18
                    color: allHover.hovered || activeFocus ? Theme.accentSoft : "transparent"
                    border.width: activeFocus ? 2 : 1
                    border.color: allHover.hovered || activeFocus ? Theme.accent : Theme.stroke
                    activeFocusOnTab: true
                    Keys.onSpacePressed: (e) => { root.queueRequested(); e.accepted = true }
                    Keys.onReturnPressed: (e) => { root.queueRequested(); e.accepted = true }
                    Keys.onEnterPressed: (e) => { root.queueRequested(); e.accepted = true }
                    Behavior on color { ColorAnimation { duration: Theme.durFast } }
                    Row {
                        anchors.centerIn: parent
                        spacing: 7
                        Icon { name: "queue"; size: 13; color: Theme.accent
                               anchors.verticalCenter: parent.verticalCenter }
                        Text {
                            text: queueLink.label
                            color: Theme.accent
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: queueLink.label
                    Accessible.onPressAction: root.queueRequested()
                    HoverHandler { id: allHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.queueRequested() }
                }
            }
        }
    }

    // ------------------------------------------------ empty state
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 80, 520)
        visible: !Player.hasTrack
        spacing: 0

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 84; implicitHeight: 84; radius: 26
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Theme.accent }
                GradientStop { position: 1; color: Theme.accentAlt }
            }
            Row {
                anchors.centerIn: parent
                spacing: 5
                Repeater {
                    model: [22, 42, 31, 17]
                    Rectangle {
                        required property int modelData
                        width: 6
                        height: modelData
                        radius: 3
                        color: Theme.textOnAccent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
        Item { Layout.preferredHeight: 26 }
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Deine Musik. Dein Flow.")
            color: Theme.textPrimary
            font.pixelSize: Theme.fontDisplay - 6
            font.weight: Font.Bold
            font.letterSpacing: -1.0
            font.family: Theme.fontFamily
        }
        Item { Layout.preferredHeight: 8 }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Ein ruhiger Player für deine Sammlung – gapless, schnell und ohne Ablenkung.")
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            font.pixelSize: Theme.fontM
            font.family: Theme.fontFamily
        }
        Item { Layout.preferredHeight: 26 }
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 10
            Rectangle {
                implicitHeight: 44
                implicitWidth: primaryText.implicitWidth + 40
                radius: 22
                color: primaryHover.hovered ? Theme.accentHover : Theme.accent
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Text {
                    id: primaryText
                    anchors.centerIn: parent
                    text: qsTr("Musikordner hinzufügen")
                    color: Theme.textOnAccent
                    font.pixelSize: Theme.fontM
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Musikordner hinzufügen")
                Accessible.onPressAction: root.addFolderRequested()
                HoverHandler { id: primaryHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.addFolderRequested() }
            }
            Rectangle {
                implicitHeight: 44
                implicitWidth: secondaryText.implicitWidth + 36
                radius: 22
                color: secondaryHover.hovered ? Theme.bg3 : "transparent"
                border.width: 1
                border.color: Theme.strokeStrong
                Behavior on color { ColorAnimation { duration: Theme.durFast } }
                Text {
                    id: secondaryText
                    anchors.centerIn: parent
                    text: qsTr("Dateien öffnen")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontM
                    font.family: Theme.fontFamily
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Dateien öffnen")
                Accessible.onPressAction: root.openFilesRequested()
                HoverHandler { id: secondaryHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.openFilesRequested() }
            }
        }
        Item { Layout.preferredHeight: 22 }
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
            Pill { text: qsTr("Gapless"); icon: "check" }
            Pill { text: qsTr("FLAC · MP3 · WAV · Opus"); icon: "check" }
            Pill { visible: Player.mprisAvailable; text: qsTr("MPRIS"); icon: "check" }
        }
    }
}
