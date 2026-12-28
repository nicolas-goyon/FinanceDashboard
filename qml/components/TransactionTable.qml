pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── TransactionTable ─────────────────────────────────────────────────────────
// The saved operations of one or more accounts, newest first: filters (month,
// income / expenses / no category, a text), and "✎ Edit" on each row to fix it
// (name, amounts, category, internal transfer, rhythm of a regular operation).
// A row of a regular operation has a "↻" after its name. Used by "All operations"
// (AccountTransactionsPage) and by the tab of a current account (CashFlowPage).
//
//   accountIndexes: indexes in AccountController.accounts
//   month, monthLabel: "yyyy-MM" and its name; with a month, the table shows
//     this month first, and a chip shows every month
//   chartShown: the income and the expenses of each month, above the table. The
//     chart follows the filters, and leaves the internal transfers out
//   edited(): a row was saved
//
// AccountController.transactionsForAccount() reads the database at each call,
// it is not a property: reload() reads it again after an edit.
ChartCard {
    id: root

    property var accountIndexes: []
    property string month: ""
    property string monthLabel: ""

    property bool chartShown: false

    signal edited()

    // The amounts of accounts in different currencies cannot be added.
    readonly property var currencies: Array.from(new Set(root.accountIndexes
        .filter((index) => index < AccountController.accounts.length)
        .map((index) => AccountController.accounts[index].currency === "USD" ? "$" : "€")))
    readonly property var totals: HistoryTotals.compute(root.chartShown && root.currencies.length === 1
        ? root.rows.filter((row) => root.isIncomeOrSpending(row)).map((row) => ({
            dateIso: root.bookingIso(row), first: row.credit, second: row.debit
        })) : [])

    readonly property bool severalAccounts: root.accountIndexes.length > 1
    // The month only, or every month.
    property bool monthOnly: true
    // "all", "income", "expense", "regular", "uncategorized", "roundUp" or "notRoundUp".
    property string kindFilter: "all"

    property var allRows: []
    readonly property var monthRows: root.month.length > 0 && root.monthOnly
        ? root.allRows.filter((row) => root.bookingIso(row).startsWith(root.month)) : root.allRows
    readonly property int roundUpCount: root.monthRows.filter((row) => row.roundUp).length
    readonly property int uncategorizedCount: root.monthRows.filter((row) => root.isUncategorized(row)).length
    readonly property var rows: {
        const text = searchField.text.trim().toLowerCase()
        return root.monthRows.filter((row) =>
            (root.kindFilter === "all"
                || (root.kindFilter === "income" && row.credit > 0 && root.isIncomeOrSpending(row))
                || (root.kindFilter === "expense" && row.debit > 0 && root.isIncomeOrSpending(row))
                || (root.kindFilter === "roundUp" && row.roundUp)
                || (root.kindFilter === "notRoundUp" && !row.roundUp)
                || (root.kindFilter === "regular" && row.regularMonths > 0)
                || (root.kindFilter === "uncategorized" && root.isUncategorized(row)))
            && (text.length === 0 || root.searchText(row).includes(text)))
    }
    // A long history: the rows shown, and a button for the others.
    readonly property int rowStep: 100
    property int rowLimit: rowStep

    // The day that counts for the month, as in CashFlowCalc (Data::bookingDate()).
    function bookingIso(row) {
        return row.confirmationDateIso.length > 0 ? row.confirmationDateIso : row.operationDateIso
    }
    // As Data::isIncomeOrSpending().
    function isIncomeOrSpending(row) {
        return !row.internalTransfer && !row.startingBalance
    }
    function isUncategorized(row) {
        return row.category.length === 0 && root.isIncomeOrSpending(row)
    }
    function searchText(row) {
        const amount = Number(row.debit > 0 ? row.debit : row.credit).toFixed(2)
        return [row.name, row.description, row.category, row.subcategory, amount, amount.replace(".", ",")]
            .join("\n").toLowerCase()
    }

    function reload() {
        const list = []
        regular.reload()
        const periods = regular.periodsByRow()
        for (const index of root.accountIndexes) {
            const account = AccountController.accounts[index]
            for (const row of AccountController.transactionsForAccount(index)) {
                row.accountName = account ? account.name : ""
                row.canBeRegular = account !== undefined && account.kind === "current" && !row.roundUp
                row.regularMonths = periods[row.id] || 0
                list.push(row)
            }
        }
        // One account: the order of the database. More: by day.
        if (root.severalAccounts)
            list.sort((a, b) => root.bookingIso(b).localeCompare(root.bookingIso(a)))
        root.allRows = list
    }

    RegularOperationsController { id: regular }

    Component.onCompleted: root.reload()
    onAccountIndexesChanged: root.reload()
    // Another month or filter: back to the first rows.
    onMonthChanged: root.rowLimit = root.rowStep
    onKindFilterChanged: root.rowLimit = root.rowStep

    implicitHeight: txCol.implicitHeight + 50
    title: qsTr("Operations (%1)").arg(root.rows.length)

    ColumnLayout {
        id: txCol
        anchors.fill: parent
        spacing: 0

        Flow {
            id: filters
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.bottomMargin: 10
            spacing: 14

            ChipGroup {
                objectName: "transactionMonthChips"
                visible: root.month.length > 0
                model: [
                    { value: true, label: root.monthLabel },
                    { value: false, label: qsTr("Every month") }
                ]
                current: root.monthOnly
                onPicked: (value) => root.monthOnly = value
            }
            ChipGroup {
                objectName: "transactionKindChips"
                model: [
                    { value: "all", label: qsTr("All") },
                    { value: "income", label: qsTr("Income") },
                    { value: "expense", label: qsTr("Expenses") },
                    { value: "regular", label: qsTr("Regular") },
                    { value: "uncategorized", label: qsTr("No category (%1)").arg(root.uncategorizedCount) }
                ].concat(root.roundUpCount > 0 || root.kindFilter === "roundUp" ? [
                    { value: "roundUp", label: qsTr("Round-ups (%1)").arg(root.roundUpCount) },
                    { value: "notRoundUp", label: qsTr("Without the round-ups") }
                ] : [])
                current: root.kindFilter
                onPicked: (value) => root.kindFilter = value
            }
            InputField {
                id: searchField
                objectName: "transactionSearch"
                width: Math.min(260, filters.width)
                height: 28
                placeholderText: qsTr("Search a name, an amount…")
            }
        }

        // The income and the expenses of the rows below, month by month.
        InfoLabel {
            visible: !totalsChart.empty
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.bottomMargin: 6
            text: root.totals.yearly ? qsTr("Income and expenses of each year") : qsTr("Income and expenses of each month")
            info: qsTr("The operations in the table below: the chart follows the filters and the search.")
            method: qsTr("sum of the credits, and sum of the debits, without the internal transfers.")
        }
        HistoryBarChart {
            id: totalsChart
            objectName: "transactionChart"
            visible: !totalsChart.empty
            Layout.fillWidth: true
            Layout.preferredHeight: 220
            Layout.bottomMargin: 14
            labels: HistoryTotals.names(root.totals, false)
            titles: HistoryTotals.names(root.totals, true)
            firstLabel: qsTr("Income")
            firstValues: root.totals.first
            firstColor: Theme.green
            secondLabel: qsTr("Expenses")
            secondValues: root.totals.second
            secondColor: Theme.red
            suffix: " " + (root.currencies[0] ?? "€")
        }
        Text {
            visible: root.chartShown && root.currencies.length > 1
            Layout.fillWidth: true
            Layout.bottomMargin: 10
            wrapMode: Text.WordWrap
            text: qsTr("The accounts are in different currencies. Choose one account to see the chart of its months.")
            font.pixelSize: 12
            color: Theme.overlay0
        }

        // The columns need more width than the card has at the default window
        // size (1280 px), so the header and the rows scroll horizontally (#61).
        // The rows fill the card when it is wider than the columns.
        // TableScrollView: a vertical wheel over the table scrolls the page.
        TableScrollView {
            id: txScroll
            Layout.fillWidth: true
            // The layout gives the width, and the table scrolls in it. The
            // default preferred width is the implicit width, which comes from the
            // table width: that is a binding loop.
            Layout.preferredWidth: 0
            Layout.preferredHeight: txTable.implicitHeight
                + (txScroll.ScrollBar.horizontal.visible ? txScroll.ScrollBar.horizontal.height : 0)
            ScrollBar.vertical.policy: ScrollBar.AlwaysOff
            // Always shown when the table is wider than the card: with AsNeeded, the
            // Basic style shows the bar only while the pointer is on it, and nothing
            // tells that the table scrolls.
            ScrollBar.horizontal.policy: txTable.columnsWidth > txScroll.availableWidth
                ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            contentWidth: txTable.width
            contentHeight: txTable.implicitHeight

            ColumnLayout {
                id: txTable
                // The width of the card, or the width of the columns when it is more:
                // the 9 columns (90 + 240 + 44 + 90 + 90 + 100 + 130 + 130 + 84 = 998),
                // 9 spacings of 8 between the 10 items of a row (with the spacer), and
                // the 10 + 10 margins of the row. Keep it equal to the widths below.
                // The ACCOUNT column adds its 110 and one spacing.
                readonly property real columnsWidth: 998 + 9 * 8 + 20 + (root.severalAccounts ? 118 : 0)
                // Delayed: the width changes the implicit height of this layout, that
                // height changes the layout of the card, and that layout gives
                // availableWidth. Without the delay, that is a binding loop.
                Binding on width { value: Math.max(txScroll.availableWidth, txTable.columnsWidth); delayed: true }
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    color: Theme.mantle
                    radius: 4
                    RowLayout {
                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                        spacing: 8
                        Text { Layout.preferredWidth: 90;  text: qsTr("DATE");        font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                        Text { visible: root.severalAccounts; Layout.preferredWidth: 110; text: qsTr("ACCOUNT"); font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                        Text { Layout.preferredWidth: 240; text: qsTr("NAME");        font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                        // Narrow column — rows only show a view-icon here (see
                        // descriptionPopup below); the fillWidth spacer after it takes up
                        // the space the old fillWidth DESCRIPTION text column used to, so
                        // DEBIT/CREDIT/… stay pinned to the right — same pattern as
                        // ImportSnapshotPage.qml's transaction table.
                        Text { Layout.preferredWidth: 44;  text: qsTr("DESC.");       font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                        Item { Layout.fillWidth: true }
                        Text { Layout.preferredWidth: 90;  text: qsTr("DEBIT");       font.pixelSize: 13; font.bold: true; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
                        Text { Layout.preferredWidth: 90;  text: qsTr("CREDIT");      font.pixelSize: 13; font.bold: true; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
                        Text { Layout.preferredWidth: 100; text: qsTr("BALANCE");     font.pixelSize: 13; font.bold: true; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
                        Text { Layout.preferredWidth: 130; text: qsTr("CATEGORY");    font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                        Text { Layout.preferredWidth: 130; text: qsTr("SUBCATEGORY"); font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                        Text { Layout.preferredWidth: 84;  text: "";            font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                    }
                }

                EmptyState {
                    visible: root.rows.length === 0
                    Layout.topMargin: 10
                    message: root.allRows.length === 0
                        ? qsTr("No operation yet: import a statement to add some.")
                        : root.monthRows.length === 0
                            ? qsTr("No operation this month.")
                            : qsTr("No operation for these filters.")
                }

                Repeater {
                    model: root.rows.slice(0, root.rowLimit)
                    delegate: TableRow {
                        id: txRow
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        rowIndex: index

                        RowLayout {
                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                            spacing: 8
                            Text { Layout.preferredWidth: 90; text: txRow.modelData.operationDate; font.pixelSize: 14; color: Theme.overlay0 }
                            Text { visible: root.severalAccounts; Layout.preferredWidth: 110; text: txRow.modelData.accountName; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 14; color: Theme.overlay0 }
                            RowLayout {
                                Layout.preferredWidth: 240
                                Layout.maximumWidth: 240
                                spacing: 6
                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.maximumWidth: Math.ceil(implicitWidth)
                                    text: txRow.modelData.name.length > 0 ? txRow.modelData.name : "—"
                                    textFormat: Text.PlainText
                                    font.pixelSize: 15
                                    color: Theme.text
                                    elide: Text.ElideRight
                                }
                                Text {
                                    objectName: "transactionRegularMark"
                                    visible: txRow.modelData.regularMonths > 0
                                    text: "↻"
                                    font.pixelSize: 15
                                    color: Theme.blue
                                    HoverHandler { id: regularHover }
                                    ToolTip.visible: regularHover.hovered
                                    ToolTip.text: qsTr("Regular operation: %1").arg(regular.rhythms
                                        .filter((rhythm) => rhythm.value === txRow.modelData.regularMonths)
                                        .map((rhythm) => rhythm.label).join(""))
                                }
                                Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
                            }
                            GhostButton {
                                Layout.preferredWidth: 44
                                text: "🔍"
                                onClicked: {
                                    descriptionPopup.descriptionText = txRow.modelData.description
                                    descriptionPopup.open()
                                }
                            }
                            Item { Layout.fillWidth: true }
                            Text { Layout.preferredWidth: 90;  text: txRow.modelData.debitText;  font.pixelSize: 15; color: Theme.red; horizontalAlignment: Text.AlignRight }
                            Text { Layout.preferredWidth: 90;  text: txRow.modelData.creditText; font.pixelSize: 15; color: Theme.green; horizontalAlignment: Text.AlignRight }
                            Text { Layout.preferredWidth: 100; text: txRow.modelData.balanceText; font.pixelSize: 14; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }

                            // Category/subcategory badges — same "colored pill" language
                            // as the account-category badge on AccountsManagePage.qml,
                            // colors resolved via CategoryController (see that
                            // singleton's categoryColor()/subcategoryColor() convenience
                            // lookups).
                            // #207: an internal transfer has no spending category.
                            StatusBadge {
                                Layout.preferredWidth: 130
                                visible: !root.isIncomeOrSpending(txRow.modelData)
                                pillHeight: 20
                                variant: "success"
                                text: txRow.modelData.startingBalance ? qsTr("Starting balance")
                                    : txRow.modelData.roundUp ? qsTr("⇄ Round-up") : qsTr("⇄ Internal transfer")
                            }
                            Rectangle {
                                Layout.preferredWidth: 130
                                visible: root.isIncomeOrSpending(txRow.modelData) && txRow.modelData.category.length > 0
                                Layout.preferredHeight: 20
                                radius: 10
                                color: Theme.chipBg
                                border.color: Theme.adapt(CategoryController.categoryColor(txRow.modelData.category)) || Theme.overlay0
                                Text {
                                    anchors.centerIn: parent
                                    text: txRow.modelData.category
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: Theme.adapt(CategoryController.categoryColor(txRow.modelData.category)) || Theme.overlay0
                                    elide: Text.ElideRight
                                    width: Math.min(implicitWidth, 118)
                                }
                            }
                            Text { Layout.preferredWidth: 130; visible: root.isIncomeOrSpending(txRow.modelData) && txRow.modelData.category.length === 0; text: "—"; font.pixelSize: 14; color: Theme.overlay0 }

                            Rectangle {
                                Layout.preferredWidth: 130
                                visible: txRow.modelData.subcategory.length > 0
                                Layout.preferredHeight: 20
                                radius: 10
                                color: Theme.chipBg
                                border.color: Theme.adapt(CategoryController.subcategoryColor(txRow.modelData.category, txRow.modelData.subcategory)) || Theme.overlay0
                                Text {
                                    anchors.centerIn: parent
                                    text: txRow.modelData.subcategory
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: Theme.adapt(CategoryController.subcategoryColor(txRow.modelData.category, txRow.modelData.subcategory)) || Theme.overlay0
                                    elide: Text.ElideRight
                                    width: Math.min(implicitWidth, 118)
                                }
                            }
                            Text { Layout.preferredWidth: 130; visible: txRow.modelData.subcategory.length === 0; text: "—"; font.pixelSize: 14; color: Theme.overlay0 }

                            GhostButton {
                                Layout.preferredWidth: 84
                                text: qsTr("✎ Edit")
                                textColor: Theme.blue
                                onClicked: editDialog.openFor(txRow.modelData)
                            }
                        }
                    }
                }
            }
        }

        PillButton {
            visible: root.rows.length > root.rowLimit
            Layout.topMargin: 8
            text: qsTr("Show %1 more").arg(Math.min(root.rowStep, root.rows.length - root.rowLimit))
            variant: "neutral"
            fontSize: 13
            onClicked: root.rowLimit += root.rowStep
        }
    }

    // ── Full-description popup ──────────────────────────────────────────────────
    // Opened by the 🔍 icon in the transaction table — same shared-instance
    // pattern as ImportSnapshotPage.qml's descriptionPopup. Text is selectable
    // (TextEdit.selectByMouse) so the raw bank description can be copy-pasted.
    Popup {
        id: descriptionPopup
        parent: Overlay.overlay // centred on the window (see FormDialog.qml)
        anchors.centerIn: parent
        width: Math.min(480, parent.width - 48)
        height: Math.min(280, parent.height - 48)
        padding: 16
        modal: true

        property string descriptionText: ""

        background: Rectangle {
            color: Theme.elevatedBg
            border.color: Theme.surface0
            radius: Theme.radiusDialog
        }
        Overlay.modal: Rectangle { color: Theme.scrim }

        contentItem: ColumnLayout {
            spacing: 10

            Text { text: qsTr("Full description"); font.pixelSize: 18; font.bold: true; color: Theme.text }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                TextEdit {
                    width: descriptionPopup.width - 32
                    text: descriptionPopup.descriptionText
                    readOnly: true
                    selectByMouse: true
                    persistentSelection: true
                    wrapMode: TextEdit.WordWrap
                    font.pixelSize: 15
                    color: Theme.text
                    selectionColor: Theme.blue
                    selectedTextColor: Theme.crust
                }
            }

            RowLayout {
                Layout.topMargin: 6
                Item { Layout.fillWidth: true }
                PillButton { text: qsTr("Close"); variant: "neutral"; onClicked: descriptionPopup.close() }
            }
        }
    }

    // ── Edit transaction dialog ───────────────────────────────────────────────
    // Backs the "✎ Edit" action above — writes through
    // AccountController.updateTransaction() (by the row's real DB id, not
    // its position in `rows`). The balance is not a field: it follows the
    // amount and the date, for this row and the later ones, up to the next
    // balance checkpoint (Database::updateTransaction(), #256).
    //
    // Plain ComboBoxes (not ColorComboBox) for category/subcategory,
    // deliberately — same reasoning as AccountsManagePage.qml's account
    // edit dialog: ColorComboBox.currentIndex is a *declarative* binding to
    // `currentName` that permanently breaks the first time the user picks
    // an item (see ColorComboBox.qml's own doc comment), which is fine only
    // when the ComboBox lives inside a Repeater delegate that gets
    // recreated on every model change. This dialog's Popup.contentItem is
    // NOT recreated between opens (one shared instance, reused for every
    // row's "✎ Edit" click), so it needs the imperative-currentIndex
    // pattern instead — set once in openFor(), read back in onSaveClicked.
    FormDialog {
        id: editDialog
        dialogTitle: qsTr("Edit transaction")
        saveText: qsTr("Save")
        preferredWidth: 460

        property int transactionId: -1
        property bool wasTransfer: false
        // Why the last Save was refused.
        property string message: ""
        // The box follows a subcategory that is an internal transfer: on when
        // the user picks one, off when the user leaves it. The user can
        // change it.
        property bool linkedSubcategory: false
        function followSubcategory() {
            const linked = editSubcategoryBox.currentIndex >= 0
                && CategoryController.isTransferSubcategory(editCategoryBox.currentText, editSubcategoryBox.currentText)
            if (linked !== linkedSubcategory)
                editTransferBox.checked = linked
            linkedSubcategory = linked
        }
        property int wasRegularMonths: 0
        // "Not regular", then the rhythms of the controller.
        readonly property var rhythms: [{ value: 0, label: qsTr("Not regular") }].concat(regular.rhythms)

        function categoryNames() {
            return CategoryController.categories.map(function(c) { return c.name })
        }
        function subcategoriesFor(categoryName) {
            var cat = CategoryController.categories.find(function(c) { return c.name === categoryName })
            return cat ? cat.subcategories : []
        }
        function subcategoryNames(categoryName) {
            return subcategoriesFor(categoryName).map(function(s) { return s.name })
        }

        function openFor(row) {
            transactionId = row.id
            message = ""
            editConfirmationDateRow.text = row.confirmationDateIso
            editOperationDateRow.text = row.operationDateIso
            editNameRow.text = row.name
            editDescriptionRow.text = row.description
            editDebitRow.text = row.debit > 0 ? String(row.debit) : ""
            editCreditRow.text = row.credit > 0 ? String(row.credit) : ""

            editCategoryBox.model = categoryNames()
            var ci = categoryNames().indexOf(row.category)
            editCategoryBox.currentIndex = ci

            editSubcategoryBox.model = subcategoryNames(row.category)
            var si = subcategoryNames(row.category).indexOf(row.subcategory)
            editSubcategoryBox.currentIndex = si
            editTransferBox.checked = row.internalTransfer
            editDialog.wasTransfer = row.internalTransfer
            linkedSubcategory = CategoryController.isTransferSubcategory(row.category, row.subcategory)
            editRhythmRow.visible = row.canBeRegular
            editDialog.wasRegularMonths = row.regularMonths
            editRhythmBox.currentIndex = editDialog.rhythms.findIndex((rhythm) => rhythm.value === row.regularMonths)

            open()
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("A change of the amount or of the date also changes the balance of the next operations, "
                + "up to the next balance checkpoint.")
            font.pixelSize: 12
            color: Theme.overlay0
        }
        DateField { id: editConfirmationDateRow; label: qsTr("Confirm. date"); labelWidth: 110 }
        DateField { id: editOperationDateRow; label: qsTr("Operation date"); labelWidth: 110 }
        FormRow { id: editNameRow; label: qsTr("Name"); labelWidth: 110 }
        FormRow { id: editDescriptionRow; label: qsTr("Description"); labelWidth: 110 }
        FormRow { id: editDebitRow; label: qsTr("Debit"); labelWidth: 110; placeholderText: "0.00" }
        FormRow { id: editCreditRow; label: qsTr("Credit"); labelWidth: 110; placeholderText: "0.00" }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 110; text: qsTr("Category"); font.pixelSize: 15; color: Theme.overlay0 }
            // "＋ New category…" adds a category and selects it (#237).
            AddOptionComboBox {
                id: editCategoryBox
                Layout.fillWidth: true
                onActivated: {
                    editSubcategoryBox.model = editDialog.subcategoryNames(editCategoryBox.currentText)
                    editSubcategoryBox.currentIndex = -1
                    editDialog.followSubcategory()
                }
                addText: qsTr("＋ New category…")
                onAddRequested: newEditOptionDialog.openForCategory()
            }
        }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 110; text: qsTr("Subcategory"); font.pixelSize: 15; color: Theme.overlay0 }
            // A category with no subcategory yet: the list has only
            // "＋ New subcategory…".
            AddOptionComboBox {
                id: editSubcategoryBox
                Layout.fillWidth: true
                enabled: editCategoryBox.currentIndex >= 0
                onActivated: editDialog.followSubcategory()
                addText: qsTr("＋ New subcategory…")
                onAddRequested: newEditOptionDialog.openForSubcategory(
                    editDialog.categoryNames().indexOf(editCategoryBox.currentText))
            }
        }
        // A subscription, a rent, a salary: the app then finds its other payments.
        RowLayout {
            id: editRhythmRow
            spacing: 10
            Text { Layout.preferredWidth: 110; text: qsTr("Rhythm"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: editRhythmBox
                objectName: "transactionRhythm"
                Layout.fillWidth: true
                model: editDialog.rhythms
                textRole: "label"
            }
        }
        Text {
            visible: editDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: editDialog.message
            textFormat: Text.PlainText
            font.pixelSize: 13
            color: Theme.red
        }
        // The rest of the form is saved, but not the rhythm.
        Text {
            visible: regular.statusLevel === "danger" && regular.statusText.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: regular.statusText
            font.pixelSize: 13
            color: Theme.red
        }
        // #207: a move between two accounts of the net worth. Off also
        // cancels the other side of the transfer.
        CheckBox {
            id: editTransferBox
            text: qsTr("Internal transfer (not income, not spending)")
            palette.windowText: Theme.text
        }

        // The dialog of "＋ New category…" and "＋ New subcategory…" (#237).
        // It adds the category (or the subcategory of the selected category)
        // and selects it. A name that is already there (CategoryController
        // refuses it, case-insensitive) selects that category or subcategory.
        NewOptionDialog {
            id: newEditOptionDialog
            withColor: true

            property int categoryIndex: -1   // -1: a new category

            function indexOfName(names, name) {
                var wanted = name.toLowerCase()
                for (var i = 0; i < names.length; ++i)
                    if (names[i].toLowerCase() === wanted)
                        return i
                return -1
            }

            function openForCategory() {
                categoryIndex = -1
                openWith(qsTr("New category"), qsTr("e.g. Health"), Theme.blue)
            }
            function openForSubcategory(catIndex) {
                if (catIndex < 0)
                    return
                categoryIndex = catIndex
                openWith(qsTr("New subcategory of “%1”").arg(CategoryController.categories[catIndex].name),
                         qsTr("e.g. Pharmacy"), CategoryController.suggestSubcategoryColor(catIndex))
            }

            onOptionAccepted: (name, color) => {
                if (categoryIndex < 0) {
                    CategoryController.addCategory(name, color)
                    var names = editDialog.categoryNames()
                    editCategoryBox.model = names
                    var ci = indexOfName(names, name)
                    editCategoryBox.currentIndex = ci
                    editSubcategoryBox.model = ci >= 0 ? editDialog.subcategoryNames(names[ci]) : []
                    editSubcategoryBox.currentIndex = -1
                } else {
                    var categoryName = CategoryController.categories[categoryIndex].name
                    CategoryController.addSubcategory(categoryIndex, name, color)
                    var subNames = editDialog.subcategoryNames(categoryName)
                    editSubcategoryBox.model = subNames
                    editSubcategoryBox.currentIndex = indexOfName(subNames, name)
                }
                editDialog.followSubcategory()
            }
        }

        onSaveClicked: {
            var category = editCategoryBox.currentIndex >= 0 ? editCategoryBox.currentText : ""
            var subcategory = editSubcategoryBox.currentIndex >= 0 ? editSubcategoryBox.currentText : ""
            var ok = AccountController.updateTransaction(
                editDialog.transactionId,
                editConfirmationDateRow.text.trim(),
                editOperationDateRow.text.trim(),
                editNameRow.text.trim(),
                editDescriptionRow.text.trim(),
                editDebitRow.text, editCreditRow.text,
                category, subcategory)
            editDialog.message = ok ? "" : AccountController.statusText
            if (ok && editTransferBox.checked !== editDialog.wasTransfer)
                ok = AccountController.setInternalTransfer(editDialog.transactionId, editTransferBox.checked)
            const months = editDialog.rhythms[editRhythmBox.currentIndex].value
            if (ok && editRhythmRow.visible && months !== editDialog.wasRegularMonths)
                ok = regular.setRhythmOfRow(editDialog.transactionId, months)
            if (ok) {
                close()
                root.reload()
                root.edited()
            }
        }
    }
}
