pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── Projects → a project → Calculations ──────────────────────────────────────
// The sheet of the project: each purchase and each sale with its loans, how much
// the accounts will have, other prices and dates, then the lines of no event.
ColumnLayout {
    id: page

    required property ProjectController project

    // The page above scrolls to this item.
    signal scrollRequested(Item item)
    signal homeRequested()

    // Read once for each change, not once for each row.
    readonly property var lines: page.project.lines
    readonly property var events: page.project.events
    readonly property var loans: page.project.loans
    readonly property var accounts: page.project.accounts
    readonly property var priceTable: page.project.priceTable
    readonly property var dateTable: page.project.dateTable
    readonly property var savings: page.project.savings
    readonly property bool wide: width >= 900

    spacing: 18

    Flow {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 8
        Repeater {
            model: page.project.eventGroups
            delegate: GhostButton {
                required property var modelData
                required property int index
                readonly property var event: page.events[modelData.step] ?? ({})
                text: modelData.sale ? qsTr("Sale of \"%1\"").arg(event.name || "") : event.name || ""
                textColor: Theme.blue
                onClicked: page.scrollRequested(sheets.itemAt(index))
            }
        }
        GhostButton { text: qsTr("Savings"); textColor: Theme.blue; onClicked: page.scrollRequested(savingsCard) }
        GhostButton { text: qsTr("Assumptions and other calculations"); textColor: Theme.blue; onClicked: page.scrollRequested(otherCard) }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("Write an amount, or a calculation such as 8 % * [Price]. While you write a calculation, the bar at the bottom gives what it can use.")
        font.pixelSize: 13
        color: Theme.overlay0
    }

    // ── What to buy and to sell ──────────────────────────────────────────────
    Repeater {
        id: sheets
        model: page.project.eventGroups
        delegate: ProjectEventSheet {
            required property var modelData
            Layout.fillWidth: true
            project: page.project
            group: modelData
            events: page.events
            lines: page.lines
            loans: page.loans
        }
    }
    PillButton {
        objectName: "projectAddPurchase"
        text: qsTr("＋  Purchase")
        variant: "neutral"
        onClicked: {
            page.forceActiveFocus()
            page.project.addPurchase()
        }
    }

    // ── The savings ──────────────────────────────────────────────────────────
    SectionCard {
        id: savingsCard
        Layout.fillWidth: true
        title: qsTr("How much will I have saved?")

        GridLayout {
            Layout.fillWidth: true
            columns: page.wide ? 2 : 1
            columnSpacing: 28
            rowSpacing: 18

            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1.3
                Layout.alignment: Qt.AlignTop
                spacing: 8
                Repeater {
                    model: page.project.usedAccounts
                    delegate: ColumnLayout {
                        id: account
                        required property int modelData
                        readonly property var info: page.accounts[modelData] ?? ({})
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle {
                                implicitWidth: 10; implicitHeight: 10; radius: 3
                                color: ProjectColors.of(account.info.color || 0)
                            }
                            Text {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                                text: (account.info.name || "") + " · " + (account.info.balance || "")
                                font.pixelSize: 14
                                font.bold: true
                                color: Theme.text
                            }
                            Text {
                                text: account.info.atDate || ""
                                font.pixelSize: 15
                                font.bold: true
                                color: Theme.text
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Repeater {
                                model: [
                                    { name: "keep", label: qsTr("To keep") },
                                    { name: "percent", label: qsTr("Return a year") },
                                    { name: "monthly", label: qsTr("Payment a month") }
                                ]
                                delegate: ColumnLayout {
                                    id: cell
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    spacing: 2
                                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: cell.modelData.label; font.pixelSize: 12; color: Theme.overlay0 }
                                    ProjectField {
                                        objectName: "projectAccount_" + account.modelData + "_" + cell.modelData.name
                                        Layout.fillWidth: true
                                        implicitHeight: 32
                                        value: account.info[cell.modelData.name] || ""
                                        onCommitted: (text) => page.project.setAccountField(account.modelData, cell.modelData.name, text)
                                    }
                                }
                            }
                        }
                        Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; implicitHeight: 1; color: Theme.surface0 }
                    }
                }
                GhostButton {
                    text: qsTr("Choose the accounts")
                    textColor: Theme.blue
                    onClicked: page.homeRequested()
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                spacing: 10
                ProjectSavingsChart {
                    visible: page.project.usedAccounts.length > 0
                    Layout.fillWidth: true
                    project: page.project
                }
                ProjectFigures { visible: page.project.usedAccounts.length > 0; figures: page.savings.results }
                Repeater {
                    model: page.savings.notes
                    delegate: NoteBox {
                        required property var modelData
                        text: modelData.text
                        tone: modelData.tone
                    }
                }
            }
        }
    }

    // ── Another price, another date ──────────────────────────────────────────
    GridLayout {
        visible: priceCard.visible || dateCard.visible
        Layout.fillWidth: true
        columns: page.wide && priceCard.visible && dateCard.visible ? 2 : 1
        columnSpacing: 24
        rowSpacing: 18
        SectionCard {
            id: priceCard
            visible: (page.priceTable.rows || []).length > 0
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            title: page.priceTable.title || ""
            ProjectTable { header: page.priceTable.header || []; rows: page.priceTable.rows || [] }
        }
        SectionCard {
            id: dateCard
            visible: (page.dateTable.rows || []).length > 0
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            title: page.dateTable.title || ""
            ProjectTable {
                objectName: "projectDates"
                header: page.dateTable.header || []
                rows: page.dateTable.rows || []
                clickable: true
                onRowClicked: (row) => page.project.setEventMonths(page.dateTable.step, row.months)
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: page.dateTable.note || ""
                font.pixelSize: 13
                color: Theme.overlay0
            }
        }
    }

    // ── The other lines ──────────────────────────────────────────────────────
    SectionCard {
        id: otherCard
        Layout.fillWidth: true
        title: qsTr("Assumptions and other calculations")
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 18
            Repeater {
                model: page.project.otherGroups
                delegate: ColumnLayout {
                    id: other
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 0
                    Flow {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.bottomMargin: 4
                        spacing: 10
                        Text { text: other.modelData.title; font.pixelSize: 14; font.bold: true; color: Theme.text }
                        Text { text: other.modelData.hint; font.pixelSize: 13; color: Theme.overlay0 }
                    }
                    Repeater {
                        model: other.modelData.ids
                        delegate: ProjectLineRow {
                            required property int modelData
                            project: page.project
                            lineId: modelData
                            line: page.lines[modelData] ?? ({})
                            unitVisible: true
                        }
                    }
                    GhostButton {
                        Layout.topMargin: 6
                        text: qsTr("＋  Line")
                        textColor: Theme.blue
                        onClicked: {
                            page.forceActiveFocus()
                            if (other.modelData.part > 0)
                                page.project.addLineTo(other.modelData.part)
                            else
                                page.project.addLine(other.modelData.section, other.modelData.step)
                        }
                    }
                }
            }
        }
    }
}
