pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── AccountFormDialog ────────────────────────────────────────────────────────
// The form of an account: name, kind, type, category, currency, notes, net
// worth (#206). The kind is a fixed list (Data::AccountKind): it decides how
// the app handles the account. The type and the category are labels. openForNew() adds an account (accountAdded(index) then), and
// openForEdit(index) changes one. Used by the accounts page and by the import
// review ("＋ New account" when no account fits the statement).
FormDialog {
    id: accountDialog
    dialogTitle: accountDialog.editIndex < 0 ? qsTr("New account") : qsTr("Edit account")
    saveText: accountDialog.editIndex < 0 ? qsTr("Add") : qsTr("Save")
    preferredWidth: 440

    property int editIndex: -1

    // A new account was added: its index in AccountController.accounts (the
    // import review selects it).
    signal accountAdded(int index)
    // The stored values of the edited account. A value that is not in its
    // list (a removed type or category, an unknown currency) gives the
    // ComboBox index -1: the box shows the value, and Save keeps it (#63).
    property string keptType: ""
    property string keptCategory: ""
    property string keptCurrency: ""

    function keptText(value) {
        return value.length > 0 ? qsTr("%1 (kept)").arg(value) : qsTr("(none)")
    }

    // The fixed kinds of account (Data::AccountKind in models/Account.h).
    readonly property var kindOptions: [
        { kind: "current", label: qsTr("Current account"),
          help: qsTr("Imported transactions, with categories.") },
        { kind: "investment", label: qsTr("Investment"),
          help: qsTr("Assets, buys and sells, valuations. No statement import.") },
        { kind: "savings", label: qsTr("Savings"),
          help: qsTr("A savings account (Livret A, LDDS…): shown on the Savings page.") },
    ]
    readonly property string selectedKind:
        accKindBox.currentIndex >= 0 && accKindBox.currentIndex < kindOptions.length
            ? kindOptions[accKindBox.currentIndex].kind : "current"
    // Why the edited account cannot take the selected kind (it has assets,
    // or transactions); empty when it can. Save is off while it is set.
    readonly property string kindBlocker:
        editIndex >= 0 ? AccountController.kindChangeBlocker(editIndex, selectedKind) : ""

    function kindIndex(kind) {
        for (var i = 0; i < kindOptions.length; ++i)
            if (kindOptions[i].kind === kind)
                return i
        return 0
    }

    readonly property var currencyOptions: [
        { code: "EUR", label: "EUR €" },
        { code: "USD", label: "USD $" },
    ]

    function categoryNames() {
        return AccountController.accountCategories.map(function(c) { return c.name })
    }
    function typeNames() {
        return AccountController.accountTypes.map(function(t) { return t.name })
    }
    // Index of `name` in `items` ({name, …} objects), case-insensitive as the
    // duplicate check of AccountController; -1 if it is not there.
    function indexOfName(items, name) {
        var wanted = name.toLowerCase()
        for (var i = 0; i < items.length; ++i)
            if (items[i].name.toLowerCase() === wanted)
                return i
        return -1
    }
    function currencyIndexForCode(code) {
        for (var i = 0; i < currencyOptions.length; ++i)
            if (currencyOptions[i].code === code)
                return i
        return -1
    }

    // The names that fit a kind when no account of this kind exists yet (the
    // default lists, in English and in French).
    readonly property var defaultTypes: ({
        current: ["CCP"],
        savings: ["Livret A", "LDDS", "LEP"],
        investment: ["PEA", "CTO", "Assurance Vie"]
    })
    readonly property var defaultCategories: ({
        current: ["Day-to-day", "Courant", "Quotidien"],
        savings: ["Savings", "Épargne"],
        investment: ["Investments", "Investissements"]
    })

    // The index in `items` of the name that the accounts of `kind` use most
    // (`role`: "type" or "category"); else of the first of `defaults` that is
    // in the list; else -1.
    function suggestedIndex(items, kind, role, defaults) {
        var counts = {}
        var accounts = AccountController.accounts
        for (var i = 0; i < accounts.length; ++i) {
            var value = accounts[i][role]
            if (accounts[i].kind === kind && value && value.length > 0)
                counts[value] = (counts[value] || 0) + 1
        }
        var best = -1
        var bestCount = 0
        for (var name in counts) {
            var index = indexOfName(items, name)
            if (index >= 0 && counts[name] > bestCount) {
                best = index
                bestCount = counts[name]
            }
        }
        if (best >= 0)
            return best
        for (var j = 0; j < defaults.length; ++j) {
            var found = indexOfName(items, defaults[j])
            if (found >= 0)
                return found
        }
        return -1
    }

    // A new account: the type and the category that fit the kind (the user
    // can change them). Called again when the user changes the kind.
    function suggestFor(kind) {
        accTypeBox.currentIndex = suggestedIndex(AccountController.accountTypes, kind, "type",
                                                 defaultTypes[kind] || [])
        accCategoryBox.currentIndex = suggestedIndex(AccountController.accountCategories, kind, "category",
                                                     defaultCategories[kind] || [])
    }

    // `name`: a name to start from (optional).
    // `kind`: the kind to show first ("current", "savings", "investment"), for
    // the "New account" buttons of Cash Flow, Savings and Investments.
    function openForNew(name, kind) {
        editIndex = -1
        keptType = ""
        keptCategory = ""
        keptCurrency = ""
        accNameRow.text = name !== undefined ? name : ""
        accKindBox.currentIndex = kind !== undefined ? kindIndex(kind) : 0
        accountDialog.suggestFor(accountDialog.selectedKind)
        accCurrencyBox.currentIndex = 0
        accNotesRow.text = ""
        inNetWorthBox.checked = true
        open()
    }

    function openForEdit(idx) {
        var acc = AccountController.accounts[idx]
        editIndex = idx
        keptType = acc.type
        keptCategory = acc.category
        keptCurrency = acc.currency
        accNameRow.text = acc.name
        accKindBox.currentIndex = kindIndex(acc.kind)
        // -1 when the type of the account is not in the list (no type, or
        // a removed one): Save then keeps it, instead of the first type.
        accTypeBox.currentIndex = typeNames().indexOf(acc.type)
        var ci = categoryNames().indexOf(acc.category)
        accCategoryBox.currentIndex = ci
        accCurrencyBox.currentIndex = currencyIndexForCode(acc.currency)
        accNotesRow.text = acc.notes
        inNetWorthBox.checked = acc.inNetWorth
        open()
    }

    FormRow { id: accNameRow; label: qsTr("Name"); labelWidth: 70; placeholderText: qsTr("e.g. Livret Jeune") }
    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 70; text: qsTr("Kind"); font.pixelSize: 15; color: Theme.overlay0 }
        // A fixed list: no "＋ New…" row (see ARCHITECTURE.MD § Drop-down lists).
        SelectBox {
            id: accKindBox
            Layout.fillWidth: true
            model: accountDialog.kindOptions
            textRole: "label"
            // A new account: the type and the category follow the kind.
            onActivated: {
                if (accountDialog.editIndex < 0)
                    accountDialog.suggestFor(accountDialog.selectedKind)
            }
        }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: accountDialog.kindOptions[accKindBox.currentIndex >= 0 ? accKindBox.currentIndex : 0].help
        font.pixelSize: 12
        color: Theme.overlay0
    }
    Text {
        visible: accountDialog.kindBlocker.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: accountDialog.kindBlocker
        font.pixelSize: 13
        color: Theme.yellow
    }
    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 70; text: qsTr("Type"); font.pixelSize: 15; color: Theme.overlay0 }
        // "＋ New type…" adds a type and selects it (#237).
        AddOptionComboBox {
            id: accTypeBox
            Layout.fillWidth: true
            model: AccountController.accountTypes
            textRole: "name"
            displayText: currentIndex >= 0 ? currentText : accountDialog.keptText(accountDialog.keptType)
            addText: qsTr("＋ New type…")
            onAddRequested: newTypeDialog.openWith(qsTr("New account type"), qsTr("e.g. Livret A"))
        }
    }
    // After "Reset Database" the list of types is empty (#62).
    Text {
        visible: AccountController.accountTypes.length === 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("There is no account type. Add one with \"＋ New type…\" in the list, or save the "
            + "account without a type.")
        font.pixelSize: 13
        color: Theme.yellow
    }
    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 70; text: qsTr("Category"); font.pixelSize: 15; color: Theme.overlay0 }
        // "＋ New category…" adds an account category and selects it (#237).
        AddOptionComboBox {
            id: accCategoryBox
            Layout.fillWidth: true
            model: AccountController.accountCategories
            textRole: "name"
            displayText: currentIndex >= 0 ? currentText : accountDialog.keptText(accountDialog.keptCategory)
            addText: qsTr("＋ New category…")
            onAddRequested: newCategoryDialog.openWith(qsTr("New account category"),
                                                       qsTr("e.g. Urgent savings"), Theme.blue)
        }
    }
    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 70; text: qsTr("Currency"); font.pixelSize: 15; color: Theme.overlay0 }
        SelectBox {
            id: accCurrencyBox
            Layout.preferredWidth: 140
            model: accountDialog.currencyOptions
            textRole: "label"
            displayText: currentIndex >= 0 ? currentText : accountDialog.keptText(accountDialog.keptCurrency)
        }
    }
    FormRow { id: accNotesRow; label: qsTr("Notes"); labelWidth: 70; placeholderText: qsTr("optional") }
    // #206: a move between two accounts of the net worth is neither
    // income nor spending.
    CheckBox {
        id: inNetWorthBox
        checked: true
        text: qsTr("Part of my net worth")
        palette.windowText: Theme.text
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("Turn it off for an account that you only follow (a joint account, the account of a "
            + "child): the money that goes to it then counts as spending.")
        font.pixelSize: 12
        color: Theme.overlay0
    }

    // The dialogs of the "＋ New…" rows (#237). A name that is already in the
    // list (AccountController refuses it, case-insensitive) selects that item.
    NewOptionDialog {
        id: newTypeDialog
        onOptionAccepted: (name) => {
            AccountController.addAccountType(name)
            accTypeBox.currentIndex = accountDialog.indexOfName(AccountController.accountTypes, name)
        }
    }
    NewOptionDialog {
        id: newCategoryDialog
        withColor: true
        onOptionAccepted: (name, color) => {
            AccountController.addAccountCategory(name, color)
            accCategoryBox.currentIndex = accountDialog.indexOfName(AccountController.accountCategories, name)
        }
    }

    saveEnabled: accountDialog.kindBlocker.length === 0

    onSaveClicked: {
        var trimmed = accNameRow.text.trim()
        if (trimmed.length === 0 || accountDialog.kindBlocker.length > 0)
            return
        // An index outside the list is not read: before #62, openForNew()
        // set index 0 on the empty list of types, and Save read types[0]
        // (TypeError). With no selection, a new account gets no type or
        // category, and an edited account keeps its own.
        var categories = AccountController.accountCategories
        var types = AccountController.accountTypes
        var ci = accCategoryBox.currentIndex
        var ti = accTypeBox.currentIndex
        var current = editIndex >= 0 ? AccountController.accounts[editIndex] : null
        var category = ci >= 0 && ci < categories.length ? categories[ci].name
                                                         : (current ? current.category : "")
        var type = ti >= 0 && ti < types.length ? types[ti].name : (current ? current.type : "")
        var cu = accCurrencyBox.currentIndex
        var currency = cu >= 0 && cu < accountDialog.currencyOptions.length
            ? accountDialog.currencyOptions[cu].code : (current ? current.currency : "EUR")
        if (editIndex < 0) {
            var before = AccountController.accounts.length
            AccountController.addAccount(trimmed, type, category, currency, accNotesRow.text.trim(),
                                         accountDialog.selectedKind)
            if (AccountController.accounts.length > before) {
                var added = AccountController.accounts.length - 1
                AccountController.setInNetWorth(added, inNetWorthBox.checked)
                accountDialog.accountAdded(added)
            }
        } else {
            AccountController.updateAccount(editIndex, trimmed, type, category, currency, accNotesRow.text.trim(),
                                            accountDialog.selectedKind)
            AccountController.setInNetWorth(editIndex, inNetWorthBox.checked)
        }
        close()
    }
}
