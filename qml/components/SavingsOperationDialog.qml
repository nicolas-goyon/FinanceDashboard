import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── SavingsOperationDialog ───────────────────────────────────────────────────
// The form of one operation of a savings account: deposit, withdrawal,
// interest or starting balance, its day, amount and name. openNew(kind) adds one,
// openFor(row) changes a row of SavingsAccountController.operations. Save
// calls saveOperation(), which checks the values.
FormDialog {
    id: root

    required property SavingsAccountController account

    dialogTitle: root.operationId < 0 ? qsTr("Add an operation") : qsTr("Change the operation")
    saveText: root.operationId < 0 ? qsTr("Add") : qsTr("Save")
    preferredWidth: 460

    property int operationId: -1
    property string message: ""
    readonly property var kinds: ["deposit", "withdrawal", "interest", "starting"]
    readonly property string kind: kinds[kindBox.currentIndex]

    function openNew(kind) {
        operationId = -1
        message = ""
        kindBox.currentIndex = Math.max(0, kinds.indexOf(kind))
        dateRow.text = account.todayIso()
        amountRow.text = ""
        nameRow.text = ""
        open()
    }
    function openFor(row) {
        operationId = row.id
        message = ""
        kindBox.currentIndex = Math.max(0, kinds.indexOf(row.kind))
        dateRow.text = row.dateIso
        amountRow.text = row.amountField
        nameRow.text = row.name
        open()
    }

    onOpened: amountRow.field.forceActiveFocus()

    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 100; text: qsTr("Operation"); font.pixelSize: 15; color: Theme.overlay0 }
        SelectBox {
            id: kindBox
            objectName: "savingsOperationKind"
            Layout.fillWidth: true
            model: [qsTr("Deposit"), qsTr("Withdrawal"), qsTr("Interest"), qsTr("Starting balance")]
        }
    }
    DateField { id: dateRow; label: qsTr("Date"); labelWidth: 100 }
    FormRow { id: amountRow; label: qsTr("Amount"); labelWidth: 100; placeholderText: qsTr("e.g. 150.00") }
    FormRow { id: nameRow; label: qsTr("Name"); labelWidth: 100; placeholderText: qsTr("optional") }
    Text {
        visible: root.kind === "starting"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The money that was already in the account when you started to use the app. It counts as money "
            + "paid in, but not as a deposit of this year.")
        font.pixelSize: 12
        color: Theme.overlay0
    }
    // ISO dates compare as texts.
    Text {
        visible: root.account.lastValuationIso.length > 0 && dateRow.text.trim().length === 10
                 && dateRow.text.trim() <= root.account.lastValuationIso
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("Today's balance does not change: it starts from the valuation of %1, which already counts "
            + "this operation.").arg(root.account.lastValuationText)
        font.pixelSize: 12
        color: Theme.yellow
    }
    Text {
        visible: root.message.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.message
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        if (root.account.saveOperation(root.operationId, root.kind, dateRow.text, amountRow.text, nameRow.text))
            close()
        else
            message = root.account.error
    }
}
