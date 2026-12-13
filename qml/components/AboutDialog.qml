import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    width: 820
    padding: 0
    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function openDialog() { open() }

    Overlay.modal: Rectangle { color: Theme.scrim }

    background: Rectangle {
        radius: Theme.radiusXL
        color: Theme.bg1
        border.width: 1
        border.color: Theme.strokeStrong
    }

    contentItem: ColumnLayout {
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 3
            radius: 1.5
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Theme.accent }
                GradientStop { position: 1; color: Theme.accentAlt }
            }
        }

        // ------------------------------------------------------------ header
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.spacingL
            spacing: 16

            Rectangle {
                implicitWidth: 58; implicitHeight: 58; radius: 19
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Theme.accent }
                    GradientStop { position: 1; color: Theme.accentAlt }
                }
                Row {
                    anchors.centerIn: parent
                    spacing: 3.5
                    Repeater {
                        model: [15, 27, 20, 11]
                        Rectangle {
                            required property int modelData
                            width: 4
                            height: modelData
                            radius: 2
                            color: Theme.textOnAccent
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                }
            }

            ColumnLayout {
                spacing: 3
                RowLayout {
                    spacing: 10
                    Text {
                        text: "Cadence"
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontXXL
                        font.weight: Font.Bold
                        font.letterSpacing: -0.6
                        font.family: Theme.fontFamily
                    }
                    Pill { text: "v" + Player.version; strong: true }
                }
                Text {
                    text: qsTr("Ein ruhiger, schneller Musikplayer für den Desktop.")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontS
                    font.family: Theme.fontFamily
                }
            }
            Item { Layout.fillWidth: true }
            IconButton {
                icon: "close"; iconSize: 15; buttonSize: 34
                tooltip: qsTr("Schließen")
                onClicked: root.close()
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.stroke }

        // ------------------------------------------------------------ body
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.spacingL
            spacing: Theme.spacingL

            ColumnLayout {
                Layout.preferredWidth: 230
                Layout.minimumWidth: 230
                Layout.maximumWidth: 230
                Layout.alignment: Qt.AlignTop
                spacing: Theme.spacingM

                // author
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 96
                    radius: Theme.radiusL
                    color: Theme.bgGlass
                    border.width: 1
                    border.color: Theme.stroke

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 12
                        Rectangle {
                            implicitWidth: 44; implicitHeight: 44; radius: 22
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0; color: Theme.accentAlt }
                                GradientStop { position: 1; color: Theme.coverGlow }
                            }
                            Text {
                                anchors.centerIn: parent
                                text: "HR"
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontL
                                font.weight: Font.Bold
                                font.family: Theme.fontFamily
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text {
                                text: qsTr("Henning Rhoden")
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontM
                                font.weight: Font.DemiBold
                                font.family: Theme.fontFamily
                            }
                            Text {
                                text: qsTr("(Henne)")
                                color: Theme.textTertiary
                                font.pixelSize: Theme.fontXS
                                font.family: Theme.fontFamily
                            }
                            Text {
                                text: qsTr("Design & Entwicklung")
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontXS
                                wrapMode: Text.WordWrap
                                font.family: Theme.fontFamily
                            }
                        }
                    }
                }

                // licence
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 108
                    radius: Theme.radiusL
                    color: Theme.bgGlass
                    border.width: 1
                    border.color: Theme.stroke

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 5
                        RowLayout {
                            spacing: 8
                            Icon { name: "check"; size: 13; color: Theme.success }
                            Text {
                                text: qsTr("Freie Software")
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontS
                                font.weight: Font.DemiBold
                                font.family: Theme.fontFamily
                            }
                        }
                        Text {
                            text: qsTr("GNU General Public License v3.0")
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontXS
                            font.family: Theme.fontFamily
                        }
                        Item { Layout.fillHeight: true }
                        Rectangle {
                            implicitHeight: 30
                            implicitWidth: licenceText.implicitWidth + 24
                            radius: 15
                            color: licenceHover.hovered ? Theme.bg3 : "transparent"
                            border.width: 1
                            border.color: Theme.strokeStrong
                            Text {
                                id: licenceText
                                anchors.centerIn: parent
                                text: qsTr("Lizenz ansehen")
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontXS
                                font.family: Theme.fontFamily
                            }
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Lizenz ansehen")
                            Accessible.onPressAction: Qt.openUrlExternally("https://www.gnu.org/licenses/gpl-3.0.html")
                            HoverHandler { id: licenceHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: Qt.openUrlExternally("https://www.gnu.org/licenses/gpl-3.0.html") }
                        }
                    }
                }

                // tech
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Pill { text: "C++23" }
                    Pill { text: "Qt 6.8" }
                    Pill { text: "FFmpeg" }
                    Pill { text: "SQLite" }
                    Pill { text: "TagLib" }
                    Pill { text: "Qt Network" }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 10

                Text {
                    text: qsTr("WAS CADENCE KANN")
                    color: Theme.textTertiary
                    font.pixelSize: 9
                    font.letterSpacing: 1.6
                    font.weight: Font.DemiBold
                    font.family: Theme.fontFamily
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 18
                    rowSpacing: 9
                    Repeater {
                        model: [
                            qsTr("Gapless-Engine ohne Lücken"),
                            qsTr("FLAC, MP3, WAV, AAC, OGG/Opus, AIFF, WMA, APE, DSD"),
                            qsTr("Schnelle Volltextsuche (FTS5)"),
                            qsTr("Album- & Künstler-Drilldown"),
                            qsTr("Root-Filter und Mehrfachauswahl"),
                            qsTr("Batch-Tags mit Fortschritt"),
                            qsTr("Playlists anlegen & per Drag ordnen"),
                            qsTr("M3U und CUE als Playlist importieren"),
                            qsTr("Warteschlange per Drag umsortieren"),
                            qsTr("Cover aus Tags oder cover.jpg"),
                            qsTr("Online-Metadaten & Cover (MusicBrainz)"),
                            qsTr("Lyrics lokal oder über LRCLIB"),
                            qsTr("Internetradio über Radio-Browser"),
                            qsTr("Podcasts per iTunes-Suche und RSS"),
                            qsTr("ListenBrainz-Scrobbling (optional)"),
                            qsTr("MPRIS & Media-Tasten"),
                            qsTr("Geräte-Hotplug mit Recovery"),
                            qsTr("Tastatur-Navigation & Shortcut-Übersicht"),
                            qsTr("Als Nächstes rechts im Blick"),
                            qsTr("Crossfade mit Equal-Power"),
                            qsTr("10-Band-Equalizer & ReplayGain"),
                            qsTr("Smart Playlists mit Regel-Editor"),
                            qsTr("Queue überlebt den Neustart"),
                            qsTr("Rekursiver Ordner-Watcher"),
                            qsTr("Sleep-Timer, Tray & Benachrichtigungen"),
                            qsTr("Dunkel, Hell und Kontrast"),
                            qsTr("Große Bibliotheken bleiben flüssig"),
                            qsTr("Lokal, ohne Konto & Cloud")
                        ]
                        delegate: RowLayout {
                            required property string modelData
                            Layout.fillWidth: true
                            spacing: 8
                            Icon { name: "check"; size: 11; color: Theme.accent }
                            Text {
                                Layout.fillWidth: true
                                text: modelData
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontXS
                                wrapMode: Text.WordWrap
                                font.family: Theme.fontFamily
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    Layout.preferredHeight: 1
                    color: Theme.stroke
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Cadence ist ein unabhängiges Open-Source-Projekt im Studio-Dark-Look "
                              + "(warmes Schwarzbraun, Pergament, Amber). Gapless-Engine, echte Wellenform, "
                              + "ReplayGain mit Peak-Schutz, 10-Band-Equalizer, Crossfade, Ordner-Cover, "
                              + "Smart Playlists mit verschachtelten Regeln und Sterne-Bewertung. "
                              + "Bibliothek mit Album-/Künstler-Drilldown, Root-Filtern, Mehrfachauswahl und "
                              + "Batch-Tags; Playlists aus M3U und CUE. Optional kommen Online-Metadaten und "
                              + "Cover, Lyrics, Internetradio, Podcasts und ListenBrainz-Scrobbling dazu – "
                              + "nur wenn du sie öffnest. Warteschlange und Position werden beim Beenden "
                              + "gesichert und beim Start wiederhergestellt. Kein Tracking, keine Cloud, "
                              + "kein Konto nötig – deine Bibliothek bleibt lokal.")
                    wrapMode: Text.WordWrap
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    lineHeight: 1.35
                    font.family: Theme.fontFamily
                }
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.stroke }

        // ------------------------------------------------------------ footer
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.spacingM + 6
            spacing: Theme.spacingS
            Text {
                text: "© 2026 Henning Rhoden (Henne)"
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
            Item { Layout.fillWidth: true }
            Text {
                text: qsTr("F1 öffnet diesen Dialog")
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
            AppButton { text: qsTr("Schließen"); tone: 0; onClicked: root.close() }
        }
    }
}
