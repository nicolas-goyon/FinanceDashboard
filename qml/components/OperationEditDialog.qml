import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── OperationEditDialog ──────────────────────────────────────────────────────
// The form that changes one operation of an investment line: its date, buy or
// sell, units, unit price and fees (a price update: its date and its price).
// openFor(row) takes a row of InvestmentsController.accountOperations() or of
// AssetDetailController.operations. Save calls updateOperation(), which has
// the checks of a new operation (a sell of more units than held is refused).
// Used by the History tab and by the page of a line.
FormDialog {
    id: root

    required property InvestmentsController investments
    // The operation was saved.
    signal saved()

    dialogTitle: qsTr("Change the operation")
    saveText: qsTr("Save")
    preferredWidth: 440

    property string message: ""
    property int operationId: -1
    property bool isPrice: false

    function openFor(row, assetName) {
        message = ""
        operationId = row.id
        isPrice = row.kind === "price"
        assetText.text = assetName
        kindBox.currentIndex = row.kind === "sell" ? 1 : 0
        dateRow.text = row.dateIso
        unitsRow.text = row.unitsField
        priceRow.text = row.priceField
        feesRow.text = row.feesField
        open()
    }

    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 90; text: qsTr("Asset"); font.pixelSize: 15; color: Theme.overlay0 }
        Text { id: assetText; Layout.fillWidth: true; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 15; font.bold: true; color: Theme.text }
    }
    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 90; text: qsTr("Operation"); font.pixelSize: 15; color: Theme.overlay0 }
        SelectBox {
            id: kindBox
            visible: !root.isPrice
            Layout.fillWidth: true
            model: [qsTr("Buy"), qsTr("Sell")]
        }
        Text { visible: root.isPrice; Layout.fillWidth: true; text: qsTr("Price update"); font.pixelSize: 15; color: Theme.text }
    }
    DateField { id: dateRow; label: qsTr("Date"); labelWidth: 90 }
    FormRow { id: unitsRow; visible: !root.isPrice; label: qsTr("Units"); labelWidth: 90; placeholderText: qsTr("e.g. 12.3456") }
    FormRow { id: priceRow; label: qsTr("Unit price"); labelWidth: 90; placeholderText: qsTr("e.g. 98.50") }
    FormRow { id: feesRow; visible: !root.isPrice; label: qsTr("Fees"); labelWidth: 90; placeholderText: qsTr("optional") }
    Text {
        visible: root.message.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.message
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        var kind = root.isPrice ? "price" : (kindBox.currentIndex === 1 ? "sell" : "buy")
        if (root.investments.updateOperation(root.operationId, kind, dateRow.text,
                                             unitsRow.text, priceRow.text, feesRow.text)) {
            close()
            root.saved()
        } else {
            message = root.investments.error
        }
    }
}
