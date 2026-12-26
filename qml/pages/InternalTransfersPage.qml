pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Internal Transfers — Cash Flow → "Internal Transfers" (#207) ─────────
// A move of money between two accounts of the net worth (checking → Livret A)
// is not income and not spending. This page shows the pairs that the app
// finds (TransferMatcher: two operations of a similar amount on two accounts of
// the net worth, 2 days apart or less), and the confirmed transfers. A credit
// alone on a savings account can become its starting balance.
// Backed by TransfersController (src/controllers/dataentry/
// TransfersController.h). A single row is marked by hand on the
// transactions page ("✎ Edit" → "Internal transfer").
Item {
    id: page

    signal closeRequested()

    TransfersController { id: transfers }

    Component.onCompleted: transfers.refresh()

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                // No back arrow: the tabs under the top bar lead to the other pages of the section.
                title: qsTr("Internal Transfers")
                onBackClicked: page.closeRequested()

                StatusBadge {
                    visible: transfers.statusText.length > 0
                    text: transfers.statusText
                    variant: transfers.statusLevel
                }
                PillButton {
                    visible: transfers.exactCount > 0
                    text: qsTr("Link the %1 with the same amount").arg(transfers.exactCount)
                    variant: "primary"
                    onClicked: transfers.confirmAll()
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("A move of money between two accounts of your net worth (for example from the checking "
                    + "account to the Livret A) is not income and not spending. The app suggests two operations "
                    + "of a similar amount on two accounts of your net worth, 2 days apart or less. One of them can "
                    + "be a buy or a sell of an investment account. Confirm or refuse each one. To choose the accounts of your net worth, go to Manage Accounts.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            // ── Round-ups ────────────────────────────────────────────────────
            ChartCard {
                visible: transfers.roundUps.length > 0
                Layout.fillWidth: true
                implicitHeight: roundUpsCol.implicitHeight + 50
                title: qsTr("Round-ups")

                ColumnLayout {
                    id: roundUpsCol
                    anchors.fill: parent
                    spacing: 6

                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("Each payment rounded up to the next euro, with the difference moved to another "
                            + "account. They are internal transfers, kept apart because there are many.")
                        font.pixelSize: 13
                        color: Theme.overlay0
                    }
                    Repeater {
                        model: transfers.roundUps
                        delegate: TableRow {
                            id: roundUpRow
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: roundUpGrid.implicitHeight + 16
                            rowIndex: index

                            GridLayout {
                                id: roundUpGrid
                                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 10; rightMargin: 10 }
                                columns: roundUpRow.width < 520 ? 1 : 2
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        Layout.fillWidth: true
                                        text: roundUpRow.modelData.accountName
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.pixelSize: 14
                                        color: Theme.text
                                    }
                                    Text {
                                        visible: roundUpRow.modelData.savedCount > 0
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: qsTr("%1 round-ups, %2 in all").arg(roundUpRow.modelData.savedCount)
                                            .arg(roundUpRow.modelData.savedText)
                                        font.pixelSize: 12
                                        color: Theme.overlay0
                                    }
                                    Text {
                                        visible: roundUpRow.modelData.foundCount > 0
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: qsTr("%1 other debits (%2 in all) look like round-ups")
                                            .arg(roundUpRow.modelData.foundCount).arg(roundUpRow.modelData.foundText)
                                        font.pixelSize: 12
                                        color: Theme.yellow
                                    }
                                }
                                GhostButton {
                                    objectName: "markRoundUps"
                                    visible: roundUpRow.modelData.foundCount > 0
                                    text: qsTr("Mark them as round-ups")
                                    textColor: Theme.green
                                    onClicked: transfers.markRoundUps(roundUpRow.modelData.accountId)
                                }
                            }
                        }
                    }
                    PillButton {
                        visible: transfers.roundUpPairCount > 0
                        text: qsTr("Link the %1 round-ups").arg(transfers.roundUpPairCount)
                        variant: "primary"
                        onClicked: transfers.linkRoundUps()
                    }
                }
            }

            // ── Suggestions ──────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: suggestionsCol.implicitHeight + 50
                title: qsTr("Suggestions (%1)").arg(transfers.suggestions.length)

                ColumnLayout {
                    id: suggestionsCol
                    anchors.fill: parent
                    spacing: 6

                    EmptyState {
                        visible: transfers.suggestions.length === 0
                        message: qsTr("No transfer to confirm.")
                    }

                    TransferSuggestions {
                        Layout.fillWidth: true
                        controller: transfers
                    }
                }
            }

            // ── Confirmed transfers ──────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: transfersCol.implicitHeight + 50
                title: qsTr("Confirmed transfers (%1)").arg(transfers.transfers.length)

                ColumnLayout {
                    id: transfersCol
                    anchors.fill: parent
                    spacing: 6

                    Text {
                        visible: transfers.transfers.some((transfer) => transfer.canStart)
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("A credit alone on a savings account can be the money that was already there when "
                            + "you started to use the app: choose \"Starting balance\". It then has no other side to find.")
                        font.pixelSize: 13
                        color: Theme.overlay0
                    }
                    EmptyState {
                        visible: transfers.transfers.length === 0
                        message: qsTr("No confirmed transfer yet.")
                    }

                    Repeater {
                        model: transfers.transfers
                        delegate: TableRow {
                            id: transferRow
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            rowIndex: index

                            RowLayout {
                                anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                spacing: 10
                                Text { Layout.preferredWidth: 90; text: transferRow.modelData.dateText; font.pixelSize: 14; color: Theme.overlay0 }
                                Text {
                                    Layout.preferredWidth: 110
                                    text: transferRow.modelData.amountText
                                    font.pixelSize: 15
                                    color: Theme.text
                                    horizontalAlignment: Text.AlignRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: transferRow.modelData.fromAccount + "  →  " + transferRow.modelData.toAccount
                                          + "    " + transferRow.modelData.name
                                    font.pixelSize: 14
                                    color: Theme.text
                                    elide: Text.ElideRight
                                }
                                StatusBadge {
                                    visible: !transferRow.modelData.complete
                                    variant: "warning"
                                    pillHeight: 20
                                    text: qsTr("one side only")
                                }
                                GhostButton {
                                    objectName: "markStartingBalance"
                                    visible: transferRow.modelData.canStart
                                    text: qsTr("Starting balance")
                                    onClicked: transfers.markStartingBalance(transferRow.modelData.transferId)
                                }
                                GhostButton {
                                    text: qsTr("Cancel")
                                    variant: "danger"
                                    onClicked: transfers.cancelTransfer(transferRow.modelData.transferId)
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
