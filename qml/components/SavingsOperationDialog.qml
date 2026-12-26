import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── SavingsOperationDialog ───────────────────────────────────────────────────
// The form of one operation of a savings account: deposit, withdrawal,
// interest or starting balance, its day, amount, name and category. openNew(kind) adds one,
// openFor(row) changes a row of SavingsAccountController.operations. Save
// calls saveOperation(), which checks the values, then `linker` proposes the
// other side of a new operation.
FormDialog {
    id: root

    required property SavingsAccountController account
    required property TransferLinkDialog linker

    dialogTitle: root.operationId < 0 ? qsTr("Add an operation") : qsTr("Change the operation")
    saveText: root.operationId < 0 ? qsTr("Add") : qsTr("Save")
    preferredWidth: 460

    property int operationId: -1
    property string message: ""
    readonly property var kinds: ["deposit", "withdrawal", "interest", "starting"]
    readonly property string kind: kinds[kindBox.currentIndex]

    // The first entry of both lists: no category.
    function categoryNames() {
        return [qsTr("None")].concat(CategoryController.categories.map(function (c) { return c.name }))
    }
    function subcategoryNames(categoryIndex) {
        const category = categoryIndex > 0 ? CategoryController.categories[categoryIndex - 1] : null
        return [qsTr("None")].concat(category ? category.subcategories.map(function (s) { return s.name }) : [])
    }
    function selectCategory(category, subcategory) {
        categoryBox.model = categoryNames()
        // A category that is not in the list any more stays: it is added.
        if (category.length > 0 && categoryBox.model.indexOf(category, 1) < 0)
            categoryBox.model = categoryBox.model.concat([category])
        categoryBox.currentIndex = category.length > 0 ? categoryBox.model.indexOf(category, 1) : 0
        let names = subcategoryNames(CategoryController.categories.findIndex(function (c) { return c.name === category }) + 1)
        if (subcategory.length > 0 && names.indexOf(subcategory, 1) < 0)
            names = names.concat([subcategory])
        subcategoryBox.model = names
        subcategoryBox.currentIndex = subcategory.length > 0 ? names.indexOf(subcategory, 1) : 0
    }

    // The box follows a subcategory that is an internal transfer: on when the
    // user picks one, off when the user leaves it. The user can change it.
    property bool linkedSubcategory: false
    function followSubcategory() {
        const linked = subcategoryBox.currentIndex > 0
            && CategoryController.isTransferSubcategory(categoryBox.currentText, subcategoryBox.currentText)
        if (linked !== linkedSubcategory)
            transferBox.checked = linked
        linkedSubcategory = linked
    }

    function openNew(kind) {
        operationId = -1
        message = ""
        kindBox.currentIndex = Math.max(0, kinds.indexOf(kind))
        dateRow.text = account.todayIso()
        amountRow.text = ""
        nameRow.text = ""
        selectCategory("", "")
        transferBox.checked = false
        linkedSubcategory = false
        open()
    }
    function openFor(row) {
        operationId = row.id
        message = ""
        kindBox.currentIndex = Math.max(0, kinds.indexOf(row.kind))
        dateRow.text = row.dateIso
        amountRow.text = row.amountField
        nameRow.text = row.name
        selectCategory(row.category, row.subcategory)
        transferBox.checked = row.internalTransfer
        linkedSubcategory = CategoryController.isTransferSubcategory(row.category, row.subcategory)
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
    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 100; text: qsTr("Category"); font.pixelSize: 15; color: Theme.overlay0 }
        SelectBox {
            id: categoryBox
            Layout.fillWidth: true
            onActivated: {
                subcategoryBox.model = root.subcategoryNames(
                    CategoryController.categories.findIndex(function (c) { return c.name === categoryBox.currentText }) + 1)
                subcategoryBox.currentIndex = 0
                root.followSubcategory()
            }
        }
    }
    RowLayout {
        visible: categoryBox.currentIndex > 0
        spacing: 10
        Text { Layout.preferredWidth: 100; text: qsTr("Subcategory"); font.pixelSize: 15; color: Theme.overlay0 }
        SelectBox { id: subcategoryBox; Layout.fillWidth: true; onActivated: root.followSubcategory() }
    }
    CheckBox {
        id: transferBox
        visible: root.kind === "deposit" || root.kind === "withdrawal"
        text: qsTr("Internal transfer (not income, not spending)")
        palette.windowText: Theme.text
    }
    Text {
        visible: transferBox.visible && root.operationId < 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("If the other account has this operation too, the app proposes to link the two after you add it.")
        font.pixelSize: 12
        color: Theme.overlay0
    }
    Text {
        visible: root.kind === "starting"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The money that was already in the account when you started to use the app. It counts as money "
            + "paid in, but not as income or as a deposit of this year, and the app does not look for its other side.")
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
        const kind = root.kind
        const added = root.operationId < 0
        if (added)
            root.linker.begin()
        if (root.account.saveOperation(root.operationId, kind, dateRow.text, amountRow.text, nameRow.text,
                                       categoryBox.currentIndex > 0 ? categoryBox.currentText : "",
                                       subcategoryBox.currentIndex > 0 ? subcategoryBox.currentText : "",
                                       transferBox.visible && transferBox.checked)) {
            close()
            if (added)
                root.linker.propose()
        } else {
            message = root.account.error
        }
    }
}
