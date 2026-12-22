pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Settings ──────────────────────────────────────────────────────────────────
// The preferences of this computer. Language: the Language singleton
// (src/controllers/ui/Language.h) keeps the choice in QSettings and
// translates the app at once (QQmlEngine::retranslate()). Theme: the
// Appearance singleton (src/controllers/ui/Appearance.h) keeps the choice in
// QSettings; Main.qml binds Theme.dark to it, so the colours change at once.
Item {
    id: page

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                title: qsTr("Settings")
            }

            ChartCard {
                Layout.fillWidth: true
                implicitHeight: languageCol.implicitHeight + 50
                title: qsTr("Language")

                ColumnLayout {
                    id: languageCol
                    anchors.fill: parent
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("The language of the app. \"System language\" follows the language of this "
                                       + "computer (French or English).")
                            font.pixelSize: 14
                            color: Theme.overlay0
                        }

                        SelectBox {
                            id: languageBox
                            Layout.preferredWidth: 220
                            model: Language.choices
                            textRole: "name"
                            valueRole: "code"
                            // Bound to the singleton: it stays right after a change.
                            // `count` is read so that the binding runs again once
                            // the model is there: before, indexOfValue() ran on an
                            // empty box, gave -1, and the box showed no value.
                            currentIndex: count > 0 ? indexOfValue(Language.language) : -1
                            onActivated: Language.language = currentValue
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("The names of your categories are data: they do not change with the language. "
                                   + "A new database, or \"Reset categories to the defaults\", gets the default "
                                   + "categories in the language of the app.")
                        font.pixelSize: 13
                        color: Theme.overlay0
                    }
                }
            }

            ChartCard {
                Layout.fillWidth: true
                implicitHeight: themeCol.implicitHeight + 50
                title: qsTr("Theme")

                ColumnLayout {
                    id: themeCol
                    anchors.fill: parent
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("The colours of the app: dark or light. \"System theme\" follows the setting "
                                       + "of this computer.")
                            font.pixelSize: 14
                            color: Theme.overlay0
                        }

                        SelectBox {
                            id: themeBox
                            Layout.preferredWidth: 220
                            model: Appearance.choices
                            textRole: "name"
                            valueRole: "code"
                            // Bound to the singleton: it stays right after a change.
                            // `count` is read so that the binding runs again once
                            // the model is there: before, indexOfValue() ran on an
                            // empty box, gave -1, and the box showed no value.
                            currentIndex: count > 0 ? indexOfValue(Appearance.theme) : -1
                            onActivated: Appearance.theme = currentValue
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
