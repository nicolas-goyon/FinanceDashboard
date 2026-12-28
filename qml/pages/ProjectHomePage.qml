pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Projects → a project → Home ──────────────────────────────────────────────
// Each purchase and each sale, where the project is, its dates, and the accounts
// that pay for it.
ColumnLayout {
    id: page

    required property ProjectController project
    readonly property var accounts: page.project.accounts

    readonly property var events: page.project.events

    spacing: 18

    GridLayout {
        Layout.fillWidth: true
        columns: Math.max(1, Math.min(page.project.eventOrder.length, Math.floor((width + columnSpacing) / (270 + columnSpacing))))
        columnSpacing: 18
        rowSpacing: 18
        Repeater {
            model: page.project.eventOrder
            delegate: ProjectEventCard {
                required property int modelData
                objectName: "projectEvent_" + modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                project: page.project
                step: modelData
                event: page.events[modelData] ?? ({})
            }
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: width >= 900 ? 2 : 1
        columnSpacing: 24
        rowSpacing: 18

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 18

            SectionCard {
                Layout.fillWidth: true
                title: qsTr("Where the project is")

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 8
                    radius: 4
                    color: Theme.surface0
                    Rectangle {
                        width: parent.width * page.project.progress.share
                        height: parent.height
                        radius: 4
                        color: Theme.groupSavings
                    }
                }
                Text {
                    objectName: "projectProgress"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: page.project.progress.text
                    font.pixelSize: 15
                    color: Theme.text
                }
                Repeater {
                    model: page.project.alerts
                    delegate: NoteBox {
                        required property var modelData
                        text: modelData.text
                        tone: modelData.tone
                    }
                }
            }
            ProjectCalendar {
                Layout.fillWidth: true
                steps: page.project.calendar
            }
        }

        SectionCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            title: qsTr("Accounts used")
            trailing: qsTr("%1 available").arg(page.project.availableText)
            hint: qsTr("Check the accounts that pay for the project. \"To keep\" stays on the account. An account that is not checked is never used: it is your safety net. The return and the payments are in Calculations.")

            EmptyState {
                visible: page.project.accountIds.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No account yet. Add one in Accounts.")
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Repeater {
                    model: page.project.accountIds
                    delegate: Item {
                        id: row
                        required property int modelData
                        readonly property var account: page.accounts[modelData] ?? ({})
                        Layout.fillWidth: true
                        implicitHeight: rowLayout.implicitHeight + 14
                        RowLayout {
                            id: rowLayout
                            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                            spacing: 10
                            CheckBox {
                                id: box
                                objectName: "projectAccount_" + row.modelData
                                padding: 0
                                Accessible.name: row.account.name || ""
                                checked: row.account.used || false
                                onToggled: {
                                    page.project.setAccountUsed(row.modelData, checked)
                                    checked = Qt.binding(() => row.account.used || false)
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Text {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    text: row.account.name || ""
                                    font.pixelSize: 14
                                    font.bold: row.account.used || false
                                    color: row.account.used ? Theme.text : Theme.subtext0
                                }
                                Text {
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    textFormat: Text.PlainText
                                    text: row.account.alsoIn ? qsTr("%1, also used by %2").arg(row.account.balance).arg(row.account.alsoIn)
                                                             : row.account.balance || ""
                                    font.pixelSize: 13
                                    color: Theme.overlay0
                                }
                                TapHandler { onTapped: { box.toggle(); box.toggled() } }
                            }
                            ColumnLayout {
                                visible: row.account.used || false
                                spacing: 1
                                Text { text: qsTr("To keep"); font.pixelSize: 12; color: Theme.overlay0 }
                                ProjectField {
                                    objectName: "projectKeep_" + row.modelData
                                    Layout.preferredWidth: 100
                                    implicitHeight: 30
                                    horizontalAlignment: Text.AlignRight
                                    value: row.account.keep || ""
                                    onCommitted: (text) => page.project.setAccountField(row.modelData, "keep", text)
                                }
                            }
                            Text {
                                Layout.preferredWidth: 90
                                horizontalAlignment: Text.AlignRight
                                text: row.account.used ? row.account.free : qsTr("not used")
                                font.pixelSize: 14
                                font.bold: row.account.used || false
                                color: row.account.used ? Theme.text : Theme.overlay0
                            }
                        }
                        Rectangle {
                            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                            height: 1
                            color: Theme.surface0
                        }
                    }
                }
            }
        }
    }
}
