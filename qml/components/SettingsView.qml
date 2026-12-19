import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var scrobbler: Player.scrobbler
    readonly property var appIconLabels: [
        qsTr("Klangwelle"),
        qsTr("Schallplatte"),
        qsTr("Initiale C"),
        qsTr("Klangringe"),
        qsTr("Metronom")
    ]
    signal aboutRequested()
    signal shortcutsRequested()
    property int activeSection: 0

    function sectionList() {
        return [playbackSection, appearanceSection, librarySection,
                desktopSection, scrobblingSection, aboutSection]
    }
    function updateActiveSection() {
        const sections = root.sectionList()
        const probe = settingsFlick.contentY + 28
        var current = 0
        for (var i = 0; i < sections.length; ++i) {
            if (sections[i] && probe >= sections[i].y - 12)
                current = i
        }
        root.activeSection = current
    }
    function jumpTo(section) {
        if (!section)
            return
        const maxY = Math.max(0, settingsFlick.contentHeight - settingsFlick.height)
        settingsFlick.contentY = Math.max(0, Math.min(maxY, section.y - 10))
        Qt.callLater(root.updateActiveSection)
    }
    Component.onCompleted: Qt.callLater(root.updateActiveSection)

    component Section: Rectangle {
        id: section
        property string title: ""
        default property alias content: body.data
        Layout.fillWidth: true
        implicitHeight: body.implicitHeight + 44
        radius: Theme.radiusL
        color: Theme.bg2
        border.width: 1
        border.color: Theme.stroke
        ColumnLayout {
            id: body
            anchors.fill: parent
            anchors.margins: 18
            spacing: 12
            Text {
                text: section.title.toUpperCase()
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.letterSpacing: 1.4
                font.weight: Font.DemiBold
                font.family: Theme.fontFamily
            }
        }
    }

    component Label: Text {
        Layout.preferredWidth: 190
        color: Theme.textSecondary
        font.pixelSize: Theme.fontS
        font.family: Theme.fontFamily
        verticalAlignment: Text.AlignVCenter
    }

    component Hint: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.textTertiary
        font.pixelSize: Theme.fontXS
        font.family: Theme.fontFamily
    }

    component EndLabel: Text {
        color: Theme.textTertiary
        font.pixelSize: Theme.fontXS
        font.family: Theme.fontFamily
        font.features: { "tnum": 1 }
        verticalAlignment: Text.AlignVCenter
    }

    PageTitle {
        id: pageTitle
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: Theme.pagePadding
        anchors.leftMargin: Theme.pagePadding
        anchors.rightMargin: Theme.pagePadding
        eyebrow: qsTr("Cadence")
        title: qsTr("Einstellungen")
        subtitle: qsTr("Wiedergabe, Darstellung, Bibliothek und Integrationen")
    }

    Flow {
        id: sectionNav
        anchors.top: pageTitle.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: Theme.spacingM
        anchors.leftMargin: Theme.pagePadding
        anchors.rightMargin: Theme.pagePadding
        spacing: 6
        AppButton { text: qsTr("Wiedergabe"); tone: root.activeSection === 0 ? 0 : 1; buttonHeight: 30; onClicked: root.jumpTo(playbackSection) }
        AppButton { text: qsTr("Darstellung"); tone: root.activeSection === 1 ? 0 : 1; buttonHeight: 30; onClicked: root.jumpTo(appearanceSection) }
        AppButton { text: qsTr("Bibliothek"); tone: root.activeSection === 2 ? 0 : 1; buttonHeight: 30; onClicked: root.jumpTo(librarySection) }
        AppButton { text: qsTr("Desktop"); tone: root.activeSection === 3 ? 0 : 1; buttonHeight: 30; onClicked: root.jumpTo(desktopSection) }
        AppButton { text: qsTr("Scrobbling"); tone: root.activeSection === 4 ? 0 : 1; buttonHeight: 30; onClicked: root.jumpTo(scrobblingSection) }
        AppButton { text: qsTr("Über"); tone: root.activeSection === 5 ? 0 : 1; buttonHeight: 30; onClicked: root.jumpTo(aboutSection) }
    }

    Flickable {
        id: settingsFlick
        anchors.top: sectionNav.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.topMargin: Theme.spacingM
        anchors.leftMargin: Theme.pagePadding
        anchors.rightMargin: Theme.pagePadding
        anchors.bottomMargin: Theme.pagePadding
        contentHeight: settingsColumn.implicitHeight + 20
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        onContentYChanged: root.updateActiveSection()
        ScrollBar.vertical: ScrollBar {
            id: settingsScroll
            policy: ScrollBar.AsNeeded
            minimumSize: 0.08
            contentItem: Rectangle {
                implicitWidth: 7
                radius: 3.5
                color: settingsScroll.pressed ? Theme.accent : Theme.strokeStrong
            }
        }

        ColumnLayout {
            id: settingsColumn
            width: parent.width
            spacing: Theme.spacingM

            Section {
                id: playbackSection
                title: qsTr("Wiedergabe")
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Ausgabegerät") }
                    DarkComboBox {
                        Layout.preferredWidth: 240
                        values: Player.devices
                        labels: Player.devices
                        initialValue: Player.devices.length > 0 ? Player.devices[Player.deviceIndex] : ""
                        onActivated: Player.deviceIndex = currentIndex
                    }
                    Item { Layout.fillWidth: true }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("ReplayGain") }
                    DarkComboBox {
                        values: ["0", "1", "2"]
                        labels: [qsTr("Aus"), qsTr("Titel"), qsTr("Album")]
                        initialValue: String(Player.replayGainMode)
                        onActivated: Player.replayGainMode = currentIndex
                    }
                    Hint { text: qsTr("Vorverstärkung: %1 dB").arg(Player.replayGainPreamp.toFixed(1)) }
                    RowLayout {
                        spacing: 6
                        EndLabel { text: "-15 dB" }
                        AppSlider {
                            Layout.preferredWidth: 150
                            value: (Player.replayGainPreamp + 15) / 30
                            accessibleName: qsTr("ReplayGain-Vorverstärkung")
                            onMoved: (v) => Player.replayGainPreamp = v * 30 - 15
                            onCommitted: (v) => Player.replayGainPreamp = v * 30 - 15
                        }
                        EndLabel { text: "+15 dB" }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Crossfade") }
                    AppButton {
                        text: Player.crossfadeEnabled ? qsTr("An") : qsTr("Aus")
                        tone: Player.crossfadeEnabled ? 0 : 1
                        onClicked: Player.crossfadeEnabled = !Player.crossfadeEnabled
                    }
                    RowLayout {
                        spacing: 6
                        EndLabel { text: "0.5 s" }
                        AppSlider {
                            Layout.preferredWidth: 130
                            value: (Player.crossfadeSeconds - 0.5) / 5.5
                            enabled: Player.crossfadeEnabled
                            accessibleName: qsTr("Crossfade-Dauer")
                            onMoved: (v) => Player.crossfadeSeconds = 0.5 + v * 5.5
                            onCommitted: (v) => Player.crossfadeSeconds = 0.5 + v * 5.5
                        }
                        EndLabel { text: "6 s" }
                    }
                    Hint {
                        Layout.leftMargin: 8
                        text: qsTr("%1 s").arg(Player.crossfadeSeconds.toFixed(1))
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Equalizer") }
                    AppButton {
                        text: Player.eqEnabled ? qsTr("Aktiv") : qsTr("Öffnen")
                        tone: 1
                        onClicked: equalizer.open()
                    }
                    Hint { text: qsTr("10-Band-Equalizer mit Presets; die Einstellung gilt sofort.") }
                }
            }

            Section {
                id: appearanceSection
                title: qsTr("Darstellung")
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Theme") }
                    AppButton { text: qsTr("Dunkel"); tone: Player.theme === 0 ? 0 : 1; onClicked: Player.theme = 0 }
                    AppButton { text: qsTr("Hell"); tone: Player.theme === 1 ? 0 : 1; onClicked: Player.theme = 1 }
                    AppButton { text: qsTr("Kontrast"); tone: Player.theme === 2 ? 0 : 1; onClicked: Player.theme = 2 }
                    Item { Layout.fillWidth: true }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: qsTr("App-Icon")
                        Layout.alignment: Qt.AlignTop
                    }
                    ColumnLayout {
                        spacing: 6
                        Row {
                            spacing: 8
                            Repeater {
                                model: Player.appIconSources
                                delegate: Item {
                                    id: iconChoice
                                    required property string modelData
                                    required property int index
                                    implicitWidth: 60
                                    implicitHeight: 60
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 17
                                        color: Player.appIcon === iconChoice.index ? Theme.accentWash : Theme.bgGlass
                                        border.width: Player.appIcon === iconChoice.index ? 2 : 1
                                        border.color: Player.appIcon === iconChoice.index ? Theme.accent : Theme.stroke
                                        Behavior on color { ColorAnimation { duration: Theme.durFast } }
                                        Image {
                                            anchors.centerIn: parent
                                            width: 52
                                            height: 52
                                            source: iconChoice.modelData
                                            sourceSize: Qt.size(104, 104)
                                            smooth: true
                                            mipmap: true
                                        }
                                    }
                                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                                    TapHandler { onTapped: Player.appIcon = iconChoice.index }
                                    Accessible.role: Accessible.Button
                                    Accessible.name: root.appIconLabels[iconChoice.index]
                                    Accessible.onPressAction: Player.appIcon = iconChoice.index
                                }
                            }
                        }
                        Hint { text: qsTr("Ändert Fenster- und Tray-Icon sofort.") }
                    }
                    Item { Layout.fillWidth: true }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Schriftgröße") }
                    RowLayout {
                        spacing: 6
                        EndLabel { text: "80 %" }
                        AppSlider {
                            Layout.preferredWidth: 180
                            value: (Player.uiScale - 0.8) / 0.6
                            accessibleName: qsTr("Schriftgröße")
                            onMoved: (v) => Player.uiScale = 0.8 + v * 0.6
                            onCommitted: (v) => Player.uiScale = 0.8 + v * 0.6
                        }
                        EndLabel { text: "140 %" }
                    }
                    Hint {
                        Layout.leftMargin: 8
                        text: Math.round(Player.uiScale * 100) + " %"
                    }
                }
            }

            Section {
                id: librarySection
                title: qsTr("Bibliothek")
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Beim Start abgleichen") }
                    AppButton {
                        text: Player.autoScan ? qsTr("An") : qsTr("Aus")
                        tone: Player.autoScan ? 0 : 1
                        onClicked: Player.autoScan = !Player.autoScan
                    }
                    Hint { text: qsTr("Findet neue und entfernte Dateien beim Programmstart.") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Ordner") }
                    Hint { text: Player.library.roots.length === 0 ? qsTr("Noch keine Musikordner")
                                                                  : Player.library.roots.join("  ·  ") }
                    AppButton {
                        text: qsTr("Jetzt einlesen")
                        icon: "library"
                        tone: 1
                        onClicked: Player.rescanLibrary()
                    }
                }
            }

            Section {
                id: desktopSection
                title: qsTr("Desktop")
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("In den Tray schließen") }
                    AppButton {
                        text: Player.closeToTray ? qsTr("An") : qsTr("Aus")
                        tone: Player.closeToTray ? 0 : 1
                        onClicked: Player.closeToTray = !Player.closeToTray
                    }
                    Hint { text: qsTr("Das Fenster wird beim Schließen nur verborgen; Beenden über das Tray-Menü.") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Benachrichtigungen") }
                    AppButton {
                        text: Player.notificationsEnabled ? qsTr("An") : qsTr("Aus")
                        tone: Player.notificationsEnabled ? 0 : 1
                        onClicked: Player.notificationsEnabled = !Player.notificationsEnabled
                    }
                    Hint { text: qsTr("Trackwechsel als Desktop-Benachrichtigung, wenn verfügbar.") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Sleep-Timer") }
                    Repeater {
                        model: [0, 15, 30, 60, 90]
                        AppButton {
                            required property int modelData
                            text: modelData === 0 ? qsTr("Aus") : qsTr("%1 min").arg(modelData)
                            tone: Player.sleepMinutes === modelData ? 0 : 1
                            onClicked: Player.sleepMinutes = modelData
                        }
                    }
                    Hint {
                        text: Player.sleepMinutes > 0
                              ? qsTr("Noch %1 min").arg(Math.ceil(Player.sleepRemainingSeconds / 60))
                              : qsTr("Stoppt die Wiedergabe nach der gewählten Zeit.")
                    }
                }
            }

            Section {
                id: scrobblingSection
                title: qsTr("Scrobbling (ListenBrainz)")
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Aktiv") }
                    AppButton {
                        text: scrobbler.enabled ? qsTr("An") : qsTr("Aus")
                        tone: scrobbler.enabled ? 0 : 1
                        onClicked: scrobbler.enabled = !scrobbler.enabled
                    }
                    Hint { text: qsTr("API-Token aus den ListenBrainz-Einstellungen eintragen. Der Token liegt im System-Schlüsselbund (QtKeychain); ohne Token bleibt alles offline.") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Token") }
                    TextField {
                        id: tokenField
                        Layout.fillWidth: true
                        height: 34
                        text: scrobbler.token
                        placeholderText: qsTr("ListenBrainz user token")
                        echoMode: TextInput.Password
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontS
                        font.family: Theme.fontFamily
                        selectByMouse: true
                        background: Rectangle {
                            radius: Theme.radiusS
                            color: Theme.bg3
                            border.width: tokenField.activeFocus ? 2 : 1
                            border.color: tokenField.activeFocus ? Theme.accent : Theme.stroke
                        }
                        onTextEdited: scrobbler.token = text
                        onEditingFinished: scrobbler.token = text
                    }
                    Connections {
                        target: scrobbler
                        function onTokenChanged() {
                            if (!tokenField.activeFocus && tokenField.text !== scrobbler.token)
                                tokenField.text = scrobbler.token
                        }
                    }
                    AppButton {
                        text: qsTr("Prüfen")
                        tone: 1
                        onClicked: {
                            scrobbler.token = tokenField.text
                            scrobbler.validateToken()
                        }
                    }
                }
                Hint {
                    visible: scrobbler.token.length > 0 && !scrobbler.secureStorage
                    text: qsTr("Kein System-Schlüsselbund verfügbar: Der Token liegt im Klartext in der Konfigurationsdatei (nur für den Besitzer lesbar).")
                    color: Theme.danger
                }
                Hint { text: scrobbler.status.length > 0 ? scrobbler.status : qsTr("Status: nicht verbunden") }
            }

            Section {
                id: aboutSection
                title: qsTr("Über Cadence")
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Version") }
                    Hint { text: Player.version + "  ·  GPL-3.0  ·  Lokale Wiedergabe" }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Hilfe") }
                    AppButton { text: qsTr("Tastenkürzel"); tone: 1; onClicked: root.shortcutsRequested() }
                    AppButton { text: qsTr("Über Cadence"); tone: 1; onClicked: root.aboutRequested() }
                    Item { Layout.fillWidth: true }
                }
            }
        }
    }

    EqualizerDialog { id: equalizer }
}
