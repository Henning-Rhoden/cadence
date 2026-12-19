import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    width: Math.min(820, Overlay.overlay ? Overlay.overlay.width - 48 : 820)
    height: Math.min(contentColumn.implicitHeight,
                     Overlay.overlay ? Overlay.overlay.height - 24 : 856)
    padding: 0
    modal: true
    onOpened: UiState.modalCount += 1
    onClosed: UiState.modalCount = Math.max(0, UiState.modalCount - 1)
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
        id: contentColumn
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

            Image {
                Layout.preferredWidth: 58
                Layout.preferredHeight: 58
                source: Player.appIconSource
                sourceSize: Qt.size(116, 116)
                smooth: true
                mipmap: true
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
        Flickable {
            id: bodyFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: bodyRow.implicitHeight + Theme.spacingL * 2
            contentWidth: width
            contentHeight: bodyRow.implicitHeight + Theme.spacingL * 2
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.strokeStrong }
            }

            RowLayout {
                id: bodyRow
                x: Theme.spacingL
                y: Theme.spacingL
                width: bodyFlick.width - Theme.spacingL * 2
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
                    Pill { text: "QtKeychain" }
                    Pill { text: "Qt Network" }
                    Pill { text: "D-Bus" }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 10

                Text {
                    text: qsTr("WAS CADENCE KANN")
                    color: Theme.textTertiary
                    font.pixelSize: 10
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
                        model: Player.features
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
                              + "Cover, Lyrics, Internetradio, Podcasts mit Covern und "
                              + "ListenBrainz-Scrobbling dazu – "
                              + "fehlgeschlagene Scrobbles werden offline gespeichert und später nachgesendet – "
                              + "nur wenn du sie öffnest. Tags schreibt Cadence atomar über eine temporäre "
                              + "Datei, damit ein Absturz keine Musikdatei beschädigt. Warteschlange und Position "
                              + "werden beim Beenden "
                              + "gesichert und beim Start wiederhergestellt. Ohne System-Schlüsselbund "
                              + "liegt der ListenBrainz-Token nur für den Besitzer lesbar in den "
                              + "Einstellungen. Kein Tracking, keine Cloud, "
                              + "kein Konto nötig – deine Bibliothek bleibt lokal.")
                    wrapMode: Text.WordWrap
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontXS
                    lineHeight: 1.35
                    font.family: Theme.fontFamily
                }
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
                text: qsTr("%1 öffnet diesen Dialog").arg(Keymap.displaySequence("about"))
                color: Theme.textTertiary
                font.pixelSize: Theme.fontXS
                font.family: Theme.fontFamily
            }
            AppButton { text: qsTr("Schließen"); tone: 0; onClicked: root.close() }
        }
    }
}
