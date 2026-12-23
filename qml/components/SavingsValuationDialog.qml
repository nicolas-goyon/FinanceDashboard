import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── SavingsValuationDialog ───────────────────────────────────────────────────
// The form of one valuation of a savings account: the balance at the end of a
// day, read on a statement or on the site of the bank. openNew() adds one,
// openFor(row) changes a row of SavingsAccountController.valuations.
FormDialog {
    id: root

    required property SavingsAccountController account

    dialogTitle: root.valuationId < 0 ? qsTr("Add a valuation") : qsTr("Change the valuation")
    saveText: root.valuationId < 0 ? qsTr("Add") : qsTr("Save")
    preferredWidth: 440

    property int valuationId: -1
    property string message: ""

    function openNew() {
        valuationId = -1
        message = ""
        dateRow.text = account.todayIso()
        valueRow.text = ""
        noteRow.text = ""
        open()
    }
    function openFor(row) {
        valuationId = row.id
        message = ""
        dateRow.text = row.dateIso
        valueRow.text = row.valueField
        noteRow.text = row.note
        open()
    }

    onOpened: valueRow.field.forceActiveFocus()

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The balance of the account at the end of a day, as your bank shows it. The operations after "
            + "that day add to it.")
        font.pixelSize: 13
        color: Theme.overlay0
    }
    DateField { id: dateRow; label: qsTr("Date"); labelWidth: 80 }
    FormRow { id: valueRow; label: qsTr("Balance"); labelWidth: 80; placeholderText: qsTr("e.g. 8400.00") }
    FormRow { id: noteRow; label: qsTr("Note"); labelWidth: 80; placeholderText: qsTr("optional") }
    Text {
        visible: root.message.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.message
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        if (root.account.saveValuation(root.valuationId, dateRow.text, valueRow.text, noteRow.text))
            close()
        else
            message = root.account.error
    }
}
