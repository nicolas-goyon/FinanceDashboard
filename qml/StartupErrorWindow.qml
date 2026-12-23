pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── StartupErrorWindow ───────────────────────────────────────────────────────
// Shown by main.cpp instead of Main.qml when a fatal start-up step failed
// (src/startup/StartupChecks). Rendering only: lists
// every start-up step as met / not met with its detail and, for failures, the
// fix hint. `steps` is set by main.cpp via setInitialProperties() as a list of
// { name, ok, fatal, detail, hint } maps (StartupChecks::toVariantList()).
// The colours of components/Theme.qml, in the theme of the Settings page
// (Appearance).
ApplicationWindow {
    id: root

    required property var steps

    visible: true
    width: 720
    height: 480
    // The title ends with the name of the app (#130): on Windows and Linux, Qt
    // adds the name (QGuiApplication::applicationDisplayName, set by main.cpp)
    // at the end of a window title that does not end with it.
    title: qsTr("Can't start — %1").arg(Application.displayName)
    color: Theme.crust

    // Light or dark, as chosen on the Settings page (Theme.qml).
    Binding {
        target: Theme
        property: "dark"
        value: Appearance.dark
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        Text {
            Layout.fillWidth: true
            text: qsTr("%1 can't start").arg(Application.displayName)
            color: Theme.red
            font.pixelSize: 22
            font.bold: true
        }
        Text {
            Layout.fillWidth: true
            text: qsTr("One or more requirements below are not met. Fix each requirement marked ✘. Then start the app again.")
            color: Theme.text
            font.pixelSize: 14
            wrapMode: Text.WordWrap
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: root.width - 48
                spacing: 8

                Repeater {
                    model: root.steps

                    delegate: Rectangle {
                        id: row
                        required property var modelData

                        Layout.fillWidth: true
                        implicitHeight: rowContent.implicitHeight + 20
                        color: Theme.base
                        radius: 6
                        border.color: row.modelData.ok ? Theme.surface0 : Theme.red

                        RowLayout {
                            id: rowContent
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 12

                            Text {
                                Layout.alignment: Qt.AlignTop
                                text: row.modelData.ok ? "✔" : "✘"
                                color: row.modelData.ok ? Theme.green : Theme.red
                                font.pixelSize: 18
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: !row.modelData.ok && !row.modelData.fatal
                                          ? qsTr("%1  (warning)").arg(row.modelData.name)
                                          : row.modelData.name
                                    color: Theme.text
                                    font.pixelSize: 15
                                    font.bold: true
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: row.modelData.detail
                                    color: Theme.overlay0
                                    font.pixelSize: 13
                                    wrapMode: Text.WrapAnywhere
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: !row.modelData.ok && row.modelData.hint !== ""
                                    text: qsTr("Fix: %1").arg(row.modelData.hint)
                                    color: Theme.yellow
                                    font.pixelSize: 13
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }
                }
            }
        }

        Button {
            Layout.alignment: Qt.AlignRight
            text: qsTr("Quit")
            onClicked: Qt.quit()
        }
    }

    // The errors can be selected and copied.
    TextSelectionLayer {}
}
