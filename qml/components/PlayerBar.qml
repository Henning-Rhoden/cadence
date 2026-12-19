import QtQuick
import QtQuick.Layouts
import Cadence

// Persistent transport deck: track identity, waveform, transport and output controls.
Rectangle {
    id: root
    implicitHeight: Theme.playerBarHeight
    property bool narrow: width < 1050
    signal coverClicked()
    signal queueRequested()
    signal lyricsRequested()

    color: Theme.playerBar

    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Theme.stroke }
            GradientStop { position: 0.5; color: Theme.accentLine }
            GradientStop { position: 1.0; color: Theme.stroke }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spacingL
        anchors.rightMargin: Theme.spacingL
        spacing: Theme.spacingM

        // ------------------------------------------------ track info
        RowLayout {
            Layout.preferredWidth: root.narrow ? 220 : 292
            Layout.maximumWidth: root.narrow ? 220 : 292
            spacing: 13

            Rectangle {
                Layout.preferredWidth: 56
                Layout.preferredHeight: 56
                radius: Theme.radiusM
                color: Theme.bg3
                border.width: 1
                border.color: coverHover.hovered ? Theme.strokeStrong : Theme.stroke
                scale: coverHover.hovered ? 1.025 : 1.0
                Behavior on scale { NumberAnimation { duration: Theme.durBase; easing.type: Theme.easeOut } }
                RoundedImage {
                    anchors.fill: parent
                    anchors.margins: 1
                    radius: Theme.radiusM - 1
                    source: Player.coverSource
                    sourceSize: Qt.size(160, 160)
                }
                Icon {
                    anchors.centerIn: parent
                    name: "cover"
                    size: 20
                    color: Theme.textTertiary
                    visible: !Player.hasTrack
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Zur Wiedergabe")
                Accessible.onPressAction: root.coverClicked()
                HoverHandler { id: coverHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.coverClicked() }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    Layout.fillWidth: true
                    text: Player.hasTrack ? Player.title : qsTr("Nichts ausgewählt")
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontM
                    font.weight: Font.Medium
                    font.family: Theme.fontFamily
                }
                Text {
                    Layout.fillWidth: true
                    text: Player.hasTrack ? (Player.artist || qsTr("Unbekannter Künstler"))
                                          : qsTr("Bibliothek öffnen und Titel wählen")
                    color: Theme.textSecondary
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
                Text {
                    visible: !root.narrow && Player.hasTrack && Player.album.length > 0
                    Layout.fillWidth: true
                    text: Player.album
                    color: Theme.textTertiary
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 40
            color: Theme.stroke
            opacity: 0.7
        }

        // ------------------------------------------------ transport + waveform
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 3

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 1
                IconButton {
                    icon: "shuffle"; iconSize: 16; buttonSize: 34; active: Player.shuffle
                    tooltip: qsTr("Zufall")
                    onClicked: Player.shuffle = !Player.shuffle
                }
                IconButton {
                    icon: "prev"; iconSize: 18; buttonSize: 36; iconColor: Theme.textPrimary
                    tooltip: qsTr("Zurück"); onClicked: Player.previous()
                }
                PlayButton {
                    buttonSize: root.narrow ? 42 : 46
                    iconSize: 18
                    playing: Player.playing
                    onClicked: Player.togglePlay()
                }
                IconButton {
                    icon: "next"; iconSize: 18; buttonSize: 36; iconColor: Theme.textPrimary
                    tooltip: qsTr("Weiter"); onClicked: Player.next()
                }
                IconButton {
                    icon: Player.repeatMode === 2 ? "repeat-one" : "repeat"
                    iconSize: 16; buttonSize: 34
                    active: Player.repeatMode !== 0
                    tooltip: [qsTr("Wiederholen: aus"), qsTr("Alle wiederholen"), qsTr("Titel wiederholen")][Player.repeatMode]
                    onClicked: Player.cycleRepeat()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.preferredWidth: 40
                    horizontalAlignment: Text.AlignRight
                    text: Player.formatTime(Player.positionMs)
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                    font.features: { "tnum": 1 }
                }
                WaveformItem {
                    id: wave
                    Accessible.role: Accessible.Slider
                    Accessible.name: qsTr("Wellenform, klicken oder ziehen zum Spulen")
                    Accessible.onIncreaseAction: if (Player.hasTrack) Player.seekFraction(Math.min(1, Player.progress + 0.05))
                    Accessible.onDecreaseAction: if (Player.hasTrack) Player.seekFraction(Math.max(0, Player.progress - 0.05))
                    activeFocusOnTab: Player.hasTrack
                    Keys.onLeftPressed: (e) => { if (Player.hasTrack) Player.seekMs(Player.positionMs - 5000); e.accepted = true }
                    Keys.onRightPressed: (e) => { if (Player.hasTrack) Player.seekMs(Player.positionMs + 5000); e.accepted = true }
                    Keys.onPressed: (e) => {
                        if (!Player.hasTrack) return
                        if (e.key === Qt.Key_Home) { Player.seekMs(0); e.accepted = true }
                        else if (e.key === Qt.Key_End) { Player.seekFraction(1); e.accepted = true }
                    }
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    source: Player.path
                    progress: Player.progress
                    playedColor: Theme.accent
                    restColor: Theme.bg4
                    hoverColor: Theme.accentHover
                    onSeekRequested: (f) => Player.seekFraction(f)
                    opacity: Player.hasTrack ? 1 : 0.3
                    NumberAnimation on reveal {
                        id: revealAnim
                        from: 0; to: 1; duration: 900
                        easing.type: Easing.OutCubic
                        running: false
                    }
                    onReadyChanged: { if (ready) revealAnim.restart(); else reveal = 0 }

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -2
                        radius: 4
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.accent
                        visible: wave.activeFocus
                        z: 4
                    }
                    Rectangle {
                        id: waveTip
                        visible: wave.hoverFraction >= 0 && Player.hasTrack
                        enabled: false
                        x: Math.max(0, Math.min(wave.width - width,
                                               wave.hoverFraction * wave.width - width / 2))
                        y: -height - 4
                        width: waveTipText.implicitWidth + 12
                        height: 19
                        radius: 6
                        color: Theme.bg4
                        border.width: 1
                        border.color: Theme.strokeStrong
                        z: 5
                        Text {
                            id: waveTipText
                            anchors.centerIn: parent
                            text: Player.formatTime(Player.durationMs * wave.hoverFraction)
                            color: Theme.textPrimary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                            font.features: { "tnum": 1 }
                        }
                    }
                }
                Text {
                    Layout.preferredWidth: 40
                    text: Player.formatTime(Player.durationMs)
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    font.family: Theme.fontFamily
                    font.features: { "tnum": 1 }
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 40
            color: Theme.stroke
            opacity: 0.7
        }

        // ------------------------------------------------ queue / volume / device
        RowLayout {
            Layout.preferredWidth: root.narrow ? 252 : 300
            Layout.maximumWidth: root.narrow ? 252 : 300
            spacing: 2

            IconButton {
                icon: "disc"
                iconSize: 17
                buttonSize: 34
                active: Player.lyrics.hasLyrics
                tooltip: qsTr("Lyrics")
                onClicked: root.lyricsRequested()
            }
            Item {
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                IconButton {
                    anchors.fill: parent
                    icon: "queue"
                    iconSize: 18
                    tooltip: qsTr("Warteschlange")
                    onClicked: root.queueRequested()
                }
                Rectangle {
                    visible: Player.queue.count > 0
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.rightMargin: 1
                    anchors.topMargin: 0
                    width: Math.max(15, countText.implicitWidth + 8)
                    height: 15
                    radius: 7.5
                    color: Theme.accent
                    Text {
                        id: countText
                        anchors.centerIn: parent
                        text: Player.queue.count
                        color: Theme.textOnAccent
                        font.pixelSize: 8
                        font.weight: Font.Bold
                        font.family: Theme.fontFamily
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 20
                Layout.leftMargin: 4
                Layout.rightMargin: 4
                color: Theme.stroke
                opacity: 0.7
            }
            LevelMeter {
                visible: !root.narrow
                level: Player.level
                Layout.rightMargin: 2
            }
            IconButton {
                icon: Player.muted || Player.volume === 0 ? "mute" : Player.volume < 0.5 ? "volume-low" : "volume"
                iconSize: 17; buttonSize: 34
                iconColor: Player.muted ? Theme.danger : Theme.textSecondary
                tooltip: Player.muted ? qsTr("Ton an") : qsTr("Stumm")
                onClicked: Player.toggleMute()
            }
            Item {
                Layout.fillWidth: true
                Layout.minimumWidth: root.narrow ? 54 : 72
                Layout.preferredHeight: 20
                AppSlider {
                    id: volumeSlider
                    anchors.fill: parent
                    value: Player.muted ? 0 : Player.volume
                    accessibleName: qsTr("Lautstärke")
                    onMoved: (v) => Player.volume = v
                    onCommitted: (v) => Player.volume = v
                }
                Rectangle {
                    visible: volumeSlider.hot
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.top
                    anchors.bottomMargin: 2
                    width: volumePercent.implicitWidth + 14
                    height: 20
                    radius: 6
                    color: Theme.bg4
                    border.width: 1
                    border.color: Theme.strokeStrong
                    z: 3
                    Text {
                        id: volumePercent
                        anchors.centerIn: parent
                        text: Math.round((Player.muted ? 0 : Player.volume) * 100) + " %"
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontXS
                        font.family: Theme.fontFamily
                        font.features: { "tnum": 1 }
                    }
                }
            }
            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 20
                Layout.leftMargin: 4
                Layout.rightMargin: 4
                color: Theme.stroke
                opacity: 0.7
            }
            IconButton {
                icon: "sort"; iconSize: 16; buttonSize: 34
                active: Player.eqEnabled
                tooltip: qsTr("Equalizer")
                onClicked: eqDialog.openDialog()
                EqualizerDialog { id: eqDialog }
            }
            IconButton {
                icon: "speaker"; iconSize: 16; buttonSize: 34
                active: Player.deviceIndex > 0
                tooltip: qsTr("Ausgabegerät")
                onClicked: { Player.refreshDevices(); devices.open() }
                DevicePopup { id: devices; x: parent.width - width; y: -height - 10 }
            }
        }
    }
}
