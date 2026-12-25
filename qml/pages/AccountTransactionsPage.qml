pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── All operations — a tab of Cash Flow ──────────────────────────────────────
// The saved operations of every account, or of the account of the picker
// (savings accounts too), in a TransactionTable: filters, and "✎ Edit" on each
// row. A current account also has its own tab, with its figures (CashFlowPage).
//
// Two ways to open it: the tab (accountIndex -1: every account, no back
// arrow), and "Transactions" on a row of Manage Accounts (accountIndex: this
// account; closeRequested() goes back there, see
// accountTransactionsReturnViewId in Main.qml).

Item {
    id: page

    property bool showBackButton: false

    signal closeRequested()

    // Set by Main.qml before it shows this page: an index in
    // AccountController.accounts, or -1 for every account.
    property int accountIndex: -1

    // The choice of the picker. Its own property: a write to accountIndex
    // would break the binding of Main.qml. The page is made again each time it
    // opens, so it starts from accountIndex again.
    property int selectedAccountIndex: page.accountIndex

    readonly property var account:
        page.selectedAccountIndex >= 0 && page.selectedAccountIndex < AccountController.accounts.length
            ? AccountController.accounts[page.selectedAccountIndex] : null

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: scroll.availableWidth - 40
            spacing: 16

            PageHeader {
                showBack: page.showBackButton
                title: page.account !== null ? qsTr("Operations — %1").arg(page.account.name) : qsTr("All operations")
                onBackClicked: page.closeRequested()

                SelectBox {
                    objectName: "transactionAccountPicker"
                    width: 240
                    visible: AccountController.accounts.length > 0
                    model: [qsTr("Every account")].concat(AccountController.accounts.map((account) => account.name))
                    currentIndex: page.selectedAccountIndex + 1
                    onActivated: page.selectedAccountIndex = currentIndex - 1
                }
            }

            Text {
                visible: AccountController.accounts.length === 0
                text: qsTr("No accounts yet — add one from Accounts → Manage Accounts.")
                font.pixelSize: 15
                color: Theme.red
            }

            TransactionTable {
                visible: AccountController.accounts.length > 0
                Layout.fillWidth: true
                chartShown: true
                accountIndexes: page.selectedAccountIndex >= 0
                    ? [page.selectedAccountIndex] : AccountController.accounts.map((account, index) => index)
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
