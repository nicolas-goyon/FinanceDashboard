pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Home → Account Details ───────────────────────────────────────────────────
// One account, chosen at the top, to look at and not to manage. The kind of the
// account (Data::AccountKind) decides its dashboard:
//   current      CurrentAccountDetails     income, spending, categories
//   savings      SavingsAccountDetails     value, money paid in, gains
//   investment   InvestmentAccountDetails  lines held, gains, performance
// The figures of the sections (Cash Flow, Savings, Investments) and these ones
// come from the same rules (src/calc/).
Item {
    id: page

    signal closeRequested()

    // The account shown (accounts.id). An account that is gone gives its place
    // to the first one.
    property int accountId: -1
    readonly property int accountIndex: {
        const index = AccountController.accounts.findIndex((account) => account.id === page.accountId)
        return index >= 0 ? index : (AccountController.accounts.length > 0 ? 0 : -1)
    }
    readonly property var account: page.accountIndex >= 0 ? AccountController.accounts[page.accountIndex] : null
    readonly property int shownId: page.account !== null ? page.account.id : -1
    readonly property string kind: page.account !== null ? page.account.kind : ""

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
                showBack: true
                title: page.account !== null ? page.account.name : qsTr("Account Details")
                onBackClicked: page.closeRequested()

                SelectBox {
                    objectName: "accountPicker"
                    visible: page.account !== null
                    width: 240
                    model: AccountController.accounts
                    textRole: "name"
                    currentIndex: page.accountIndex
                    onActivated: (index) => page.accountId = AccountController.accounts[index].id
                }
            }

            RowLayout {
                visible: page.account !== null
                Layout.fillWidth: true
                Layout.topMargin: -8
                spacing: 10
                AccountKindBadge { kind: page.kind }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: page.account === null ? ""
                        : [page.account.type, page.account.category, page.account.inNetWorth ? "" : qsTr("not in your net worth")]
                            .filter((part) => part.length > 0).join(" · ")
                    font.pixelSize: 13
                    color: Theme.overlay0
                }
            }

            EmptyState {
                visible: page.account === null
                Layout.fillWidth: true
                message: qsTr("No accounts yet — add one from Accounts → Manage Accounts.")
            }

            Loader {
                objectName: "accountDashboard"
                Layout.fillWidth: true
                active: page.account !== null
                visible: active
                sourceComponent: page.kind === "investment" ? investmentDetails
                    : page.kind === "savings" ? savingsDetails : currentDetails
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    Component {
        id: currentDetails
        CurrentAccountDetails { accountId: page.shownId }
    }
    Component {
        id: savingsDetails
        SavingsAccountDetails { accountId: page.shownId }
    }
    Component {
        id: investmentDetails
        InvestmentAccountDetails { accountId: page.shownId }
    }
}
