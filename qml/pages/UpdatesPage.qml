pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Updates — own sidebar category in ADMIN, no sub-actions (#117) ───────────
// The update check of UpdateController (a QML_SINGLETON, shared with the
// banner of Main.qml): the version of this app, the channel (the Test app
// chooses Experimental or Preprod; the prod app follows Stable), the check at
// start (on by default, decision of 2026-10-20), "Check now", the update of
// this copy, and the versions of the channel, newest first, each with its
// notes and its release page. The update (decisions of 2026-10-20): the setup
// and the AppImage install the newest version ("Install", then "Install and
// restart" or "Restart now"); the portable ZIP, the .deb and the .tar.gz show
// the steps to update by hand.

Item {
    id: page

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        // The column, and its 20 px above and below.
        contentHeight: pageColumn.implicitHeight + 40
        clip: true

        ColumnLayout {
            id: pageColumn
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                title: qsTr("Updates")

                StatusBadge {
                    visible: UpdateController.updateAvailable
                    text: qsTr("Version %1 available").arg(UpdateController.latestVersion)
                    variant: "success"
                }
            }

            // ── This app ─────────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: appCol.implicitHeight + 50
                title: qsTr("This app")

                ColumnLayout {
                    id: appCol
                    anchors.fill: parent
                    spacing: 12

                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("%1 — version %2").arg(Application.displayName).arg(UpdateController.currentVersion)
                        font.pixelSize: 16
                        font.bold: true
                        color: Theme.text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Text { text: qsTr("Channel"); font.pixelSize: 14; color: Theme.subtext0 }
                        SelectBox {
                            id: channelBox
                            visible: UpdateController.testApp
                            Layout.preferredWidth: 300
                            model: UpdateController.channels
                            textRole: "label"
                            valueRole: "id"
                            currentIndex: indexOfValue(UpdateController.channel)
                            onActivated: UpdateController.channel = currentValue
                        }
                        Text {
                            visible: !UpdateController.testApp
                            text: qsTr("Stable (the releases)")
                            font.pixelSize: 14
                            color: Theme.text
                        }
                        Item { Layout.fillWidth: true }
                    }

                    // The text is part of the CheckBox, so a click on it also
                    // toggles the box and saves the setting (toggled()). The
                    // Basic style shows the text in palette.windowText.
                    CheckBox {
                        Layout.fillWidth: true
                        text: qsTr("Check for a new version when the app starts")
                        font.pixelSize: 14
                        palette.windowText: Theme.text
                        leftPadding: 0
                        checked: UpdateController.checkAtStart
                        onToggled: UpdateController.checkAtStart = checked
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        PillButton {
                            text: UpdateController.checking ? qsTr("Checking…") : qsTr("Check now")
                            variant: "primary"
                            Layout.preferredHeight: 32
                            enabled: !UpdateController.checking
                            onClicked: UpdateController.check()
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            // Plain: an error text can carry a text of the server.
                            textFormat: Text.PlainText
                            text: UpdateController.statusText
                            font.pixelSize: 13
                            color: UpdateController.statusIsError ? Theme.red : Theme.subtext0
                        }
                    }

                    // ── The update of this copy ──────────────────────────────
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: UpdateController.updateAvailable || UpdateController.installState !== "idle"

                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.surface0 }

                        // The setup and the AppImage update themselves.
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            visible: UpdateController.installsItself

                            PillButton {
                                visible: UpdateController.updateAvailable
                                    && (UpdateController.installState === "idle"
                                        || UpdateController.installState === "failed")
                                text: qsTr("Install version %1").arg(UpdateController.latestVersion)
                                variant: "primary"
                                Layout.preferredHeight: 32
                                onClicked: UpdateController.install()
                            }
                            PillButton {
                                visible: UpdateController.installState === "ready"
                                text: qsTr("Install and restart")
                                variant: "primary"
                                Layout.preferredHeight: 32
                                onClicked: UpdateController.restartNow()
                            }
                            PillButton {
                                visible: UpdateController.installState === "installed"
                                text: qsTr("Restart now")
                                variant: "primary"
                                Layout.preferredHeight: 32
                                onClicked: UpdateController.restartNow()
                            }
                            GhostButton {
                                visible: UpdateController.installState === "downloading"
                                text: qsTr("Cancel")
                                onClicked: UpdateController.cancelInstall()
                            }
                            // The download: a bar from 0 to 1.
                            Rectangle {
                                visible: UpdateController.installState === "downloading"
                                Layout.preferredWidth: 200
                                Layout.preferredHeight: 6
                                radius: 3
                                color: Theme.surface0

                                Rectangle {
                                    width: parent.width * UpdateController.installProgress
                                    height: parent.height
                                    radius: 3
                                    color: Theme.blue
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                                text: UpdateController.installText
                                font.pixelSize: 13
                                color: UpdateController.installState === "failed" ? Theme.red : Theme.subtext0
                            }
                        }

                        // The other copies update by hand.
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            visible: !UpdateController.installsItself && UpdateController.manualSteps.length > 0

                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                                text: UpdateController.manualSteps
                                font.pixelSize: 13
                                color: Theme.text
                            }
                            GhostButton {
                                visible: UpdateController.releases.length > 0
                                text: qsTr("Release page")
                                onClicked: UpdateController.openPage(UpdateController.releases[0].page)
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("The check asks GitHub (api.github.com) for the list of releases. GitHub sees "
                            + "the internet address of this computer and the version of this app; the app "
                            + "sends nothing else, and your data never leaves this computer. \"Install\" "
                            + "downloads the new version from GitHub and checks its SHA-256 first.")
                        font.pixelSize: 12
                        color: Theme.overlay0
                    }
                }
            }

            // ── Versions of the channel ──────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: versionsCol.implicitHeight + 50
                title: qsTr("Versions")

                ColumnLayout {
                    id: versionsCol
                    anchors.fill: parent
                    spacing: 10

                    EmptyState {
                        visible: UpdateController.releases.length === 0
                        message: UpdateController.listRead ? qsTr("No version in this channel yet.")
                            : UpdateController.checking ? qsTr("Reading the list of versions…")
                            : qsTr("Check for updates to see the versions.")
                    }

                    Repeater {
                        model: UpdateController.releases

                        delegate: ColumnLayout {
                            id: versionRow
                            required property var modelData
                            property bool notesOpen: false

                            Layout.fillWidth: true
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Text {
                                    text: versionRow.modelData.version
                                    font.pixelSize: 15
                                    font.bold: true
                                    color: Theme.text
                                }
                                StatusBadge {
                                    visible: versionRow.modelData.relation !== ""
                                    pillHeight: 20
                                    text: versionRow.modelData.relation === "newer" ? qsTr("newer")
                                        : versionRow.modelData.relation === "current" ? qsTr("this version") : qsTr("older")
                                    variant: versionRow.modelData.relation === "newer" ? "success"
                                        : versionRow.modelData.relation === "current" ? "warning" : "neutral"
                                }
                                Text {
                                    text: versionRow.modelData.date
                                    font.pixelSize: 13
                                    color: Theme.overlay0
                                }
                                Item { Layout.fillWidth: true }
                                GhostButton {
                                    visible: versionRow.modelData.notes.length > 0
                                    text: versionRow.notesOpen ? qsTr("Hide the notes") : qsTr("Notes")
                                    onClicked: versionRow.notesOpen = !versionRow.notesOpen
                                }
                                GhostButton {
                                    text: qsTr("Release page")
                                    onClicked: UpdateController.openPage(versionRow.modelData.page)
                                }
                            }

                            Text {
                                visible: versionRow.notesOpen
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                textFormat: Text.MarkdownText
                                text: versionRow.modelData.notes
                                font.pixelSize: 13
                                color: Theme.subtext0
                                onLinkActivated: link => UpdateController.openPage(link)
                            }

                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.surface0 }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
