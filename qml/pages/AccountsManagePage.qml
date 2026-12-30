pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Accounts Management — Accounts → "Manage Accounts" ─────────────
// Add/edit/remove accounts, and their valuations. The lists of the account
// types and categories are on the page "Account types & categories"
// (AccountTypesCategoriesPage.qml): this page only picks from them.
// Backed by AccountController (QML_SINGLETON,
// src/controllers/dataentry/AccountController.h).
//
// No iban/bic/account-number fields anywhere on this page — the app does
// not keep them (product decision).
//
// Built from the shared qml/components/ (PageHeader, GhostButton,
// FormDialog, FormRow, ConfirmDialog, EmptyState, StatusBadge).

Item {
    id: page

    signal closeRequested()

    // Bumped after every checkpoint add/remove so the "Balance checkpoints"
    // row's model binding below re-evaluates — AccountController.
    // balanceCheckpoints() is a Q_INVOKABLE (reads straight from Database
    // every call, see its doc comment), not a NOTIFYable property, so QML
    // won't know to re-run that binding on its own.
    property int checkpointsTick: 0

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
                title: qsTr("Manage Accounts")
                onBackClicked: page.closeRequested()

                StatusBadge {
                    visible: AccountController.statusText.length > 0
                    text: AccountController.statusText
                    variant: AccountController.statusLevel
                }
                PillButton {
                    text: qsTr("＋  Add account")
                    variant: "primary"
                    onClicked: accountDialog.openForNew()
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Manage the accounts themselves here. Account types and categories are managed "
                    + "from Accounts → \"Account types & categories\". No IBAN, BIC, or account number is "
                    + "stored on an account.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            // ── Accounts ──────────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: accsCol.implicitHeight + 50
                title: qsTr("Accounts (%1)").arg(AccountController.accounts.length)

                ColumnLayout {
                    id: accsCol
                    anchors.fill: parent
                    spacing: 14

                    EmptyState {
                        visible: AccountController.accounts.length === 0
                        message: qsTr("No accounts yet — add one above.")
                    }

                    Repeater {
                        model: AccountController.accounts
                        delegate: ColumnLayout {
                            id: accRow
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 8

                            // Header row: name, kind, type, category badge, actions. The
                            // name and the badges are in a Flow (v0.3.3): in a narrow window
                            // the badges go to a second line, and the buttons stay in the card.
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Flow {
                                    id: accHeaderFlow
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 10

                                    Text {
                                        // A long name ends with "…" instead of going past the card.
                                        width: Math.min(implicitWidth, accHeaderFlow.width)
                                        elide: Text.ElideRight
                                        text: accRow.modelData.name
                                        font.pixelSize: 16
                                        font.bold: true
                                        color: Theme.text
                                    }
                                    // The fixed kind of the account: it decides how
                                    // the app handles it (models/Account.h).
                                    AccountKindBadge {
                                        kind: accRow.modelData.kind
                                        pillHeight: 20
                                    }
                                    Text {
                                        text: accRow.modelData.type
                                        font.pixelSize: 13
                                        color: Theme.overlay0
                                    }
                                    Rectangle {
                                        visible: accRow.modelData.category.length > 0
                                        width: catBadgeText.implicitWidth + 16
                                        height: 20
                                        radius: 10
                                        color: Theme.chipBg
                                        border.color: Theme.adapt(AccountController.accountCategoryColor(accRow.modelData.category)) || Theme.overlay0
                                        Text {
                                            id: catBadgeText
                                            anchors.centerIn: parent
                                            text: accRow.modelData.category
                                            font.pixelSize: 12
                                            color: Theme.adapt(AccountController.accountCategoryColor(accRow.modelData.category)) || Theme.overlay0
                                        }
                                    }
                                    // #206: an account outside the net worth (the
                                    // account of a child).
                                    StatusBadge {
                                        visible: !accRow.modelData.inNetWorth
                                        variant: "warning"
                                        pillHeight: 20
                                        text: qsTr("outside net worth")
                                    }
                                }

                                GhostButton {
                                    text: qsTr("✎ Edit")
                                    textColor: Theme.blue
                                    onClicked: accountDialog.openForEdit(accRow.index)
                                }
                                GhostButton {
                                    text: "×"
                                    variant: "danger"
                                    fontSize: 17
                                    bold: true
                                    horizontalPadding: 6
                                    onClicked: deleteAccountDialog.openFor(accRow.index, accRow.modelData.name)
                                }
                            }

                            // Details row: currency/notes
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 4
                                spacing: 20
                                Text { text: accRow.modelData.currency; font.pixelSize: 12; color: Theme.overlay0 }
                                Text {
                                    visible: accRow.modelData.notes.length > 0
                                    Layout.fillWidth: true
                                    text: accRow.modelData.notes
                                    font.pixelSize: 12
                                    font.italic: true
                                    color: Theme.surface1
                                    elide: Text.ElideRight
                                }
                            }

                            // The valuations: "the balance of this account was X on
                            // this date" (#208).
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 4
                                spacing: 8

                                Text {
                                    text: qsTr("Valuations:")
                                    font.pixelSize: 12
                                    color: Theme.overlay0
                                }

                                Flow {
                                    Layout.fillWidth: true
                                    // Without it the layout keeps the Flow as wide as all its
                                    // chips on one line, and the button goes past the card.
                                    Layout.minimumWidth: 0
                                    spacing: 6

                                    Repeater {
                                        // Reads checkpointsTick so that the list is read again after a
                                        // change: balanceCheckpoints() has no notify signal.
                                        model: page.checkpointsTick >= 0
                                            ? AccountController.balanceCheckpoints(accRow.index) : []
                                        delegate: Rectangle {
                                            id: checkpointChip
                                            required property var modelData
                                            required property int index
                                            width: checkpointChipRow.implicitWidth + 16
                                            height: 22
                                            radius: 11
                                            color: Theme.mantle
                                            border.color: Theme.surface0

                                            RowLayout {
                                                id: checkpointChipRow
                                                anchors.centerIn: parent
                                                spacing: 6
                                                Text {
                                                    text: checkpointChip.modelData.dateText + " · " + checkpointChip.modelData.balanceText
                                                        + (checkpointChip.modelData.note.length > 0 ? " (" + checkpointChip.modelData.note + ")" : "")
                                                    font.pixelSize: 11
                                                    color: Theme.subtext0
                                                }
                                                GhostButton {
                                                    text: "×"
                                                    variant: "danger"
                                                    bold: true
                                                    horizontalPadding: 4
                                                    Layout.preferredHeight: 18
                                                    onClicked: {
                                                        AccountController.removeBalanceCheckpoint(accRow.index, checkpointChip.index)
                                                        page.checkpointsTick++
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                GhostButton {
                                    text: qsTr("＋ Add valuation")
                                    textColor: Theme.yellow
                                    onClicked: addCheckpointDialog.openFor(accRow.index)
                                }
                            }

                            Rectangle { Layout.fillWidth: true; Layout.topMargin: 4; Layout.preferredHeight: 1; color: Theme.surface0 }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ── Add / edit account dialog (qml/components/AccountFormDialog.qml) ──────
    AccountFormDialog { id: accountDialog }

    // ── Delete account confirmation ───────────────────────────────────────────
    ConfirmDialog {
        id: deleteAccountDialog
        dialogTitle: qsTr("Delete account?")
        confirmText: qsTr("Delete")
        preferredWidth: 360

        property int accountIndex: -1

        function openFor(idx, name) {
            accountIndex = idx
            message = qsTr("This will remove “%1” and "
                + "all of its saved operations. This cannot be undone.").arg(name)
            open()
        }

        onConfirmed: AccountController.removeAccount(deleteAccountDialog.accountIndex)
    }

    // ── Add balance checkpoint dialog ─────────────────────────────────────────
    // The date is plain "yyyy-MM-dd" text, checked in
    // AccountController::addBalanceCheckpoint().
    FormDialog {
        id: addCheckpointDialog
        dialogTitle: qsTr("Add a valuation")
        saveText: qsTr("Add")
        preferredWidth: 420

        property int accountIndex: -1
        property bool investment: false

        function openFor(idx) {
            accountIndex = idx
            investment = idx >= 0 && idx < AccountController.accounts.length && AccountController.accounts[idx].isInvestment
            checkpointDateRow.text = ""
            checkpointBalanceRow.text = ""
            checkpointNoteRow.text = ""
            open()
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: addCheckpointDialog.investment
                ? qsTr("Enter the value of the account on a date, from the statement of your bank. Between two "
                  + "valuations, the value is the last valuation plus the deposits and withdrawals after it. "
                  + "The change that is not a deposit is the gain or loss of the period.")
                : qsTr("Enter the balance of the account at the end of a day, as your bank shows it. The part that "
                  + "no operation explains counts as a gain.")
            font.pixelSize: 13
            color: Theme.overlay0
        }
        FormRow { id: checkpointDateRow; label: qsTr("Date"); labelWidth: 70; placeholderText: "yyyy-MM-dd" }
        FormRow {
            id: checkpointBalanceRow
            label: addCheckpointDialog.investment ? qsTr("Value") : qsTr("Balance")
            labelWidth: 70
            placeholderText: qsTr("e.g. 1250.00")
        }
        FormRow { id: checkpointNoteRow; label: qsTr("Note"); labelWidth: 70; placeholderText: qsTr("optional") }

        onSaveClicked: {
            var dateText = checkpointDateRow.text.trim()
            var balance = parseFloat(checkpointBalanceRow.text.trim().replace(",", "."))
            if (dateText.length === 0 || isNaN(balance))
                return
            var ok = AccountController.addBalanceCheckpoint(addCheckpointDialog.accountIndex, dateText, balance, checkpointNoteRow.text.trim())
            if (ok) {
                page.checkpointsTick++
                close()
            }
        }
    }
}
