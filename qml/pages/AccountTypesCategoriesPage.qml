pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Account Types & Categories — Accounts → "Account types & categories" ──
// Manages the two classification lists accounts pick from (see
// models/Account.h), and the list of the asset categories (ETF, Stocks,
// Crypto, Metals, …) that the assets of the Investments page pick from:
//   - Account types (CCP, Livret A, Assurance Vie, …) — name + color
//     (the outline of the tabs of the savings accounts).
//   - Account categories (Day-to-day, Savings, Investments, Urgent savings, …)
//     — name + color (used for badges on AccountsManagePage.qml /
//     TransactionsManagementPage.qml).
// Moved out of AccountsManagePage.qml so that page only deals with accounts
// themselves, not the lists they're classified by — same separation as
// CategoriesManagePage.qml (transaction categories) vs. this page (account
// types/categories); unrelated lists despite the similar CRUD shape.
// Backed by AccountController (QML_SINGLETON) — same instance
// AccountsManagePage.qml reads the lists from when populating its pickers.
//
// Built from the shared qml/components/ (PageHeader, PillButton,
// GhostButton, FormDialog, FormRow, ColorPickerRow, ConfirmDialog,
// EmptyState). The chip
// edit/remove glyphs here used to be bare Text+TapHandler with no hover
// feedback at all (unlike every other Edit/Remove button in the app);
// GhostButton gives them the same hover affordance as everywhere else.

Item {
    id: page

    signal closeRequested()

    readonly property color defaultNewColor: Theme.blue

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
                title: qsTr("Account Types & Categories")
                onBackClicked: page.closeRequested()

                // A rename to a name that exists is refused with a message (#34).
                StatusBadge {
                    visible: AccountController.statusText.length > 0
                    text: AccountController.statusText
                    variant: AccountController.statusLevel
                }
                PillButton {
                    text: qsTr("＋  Add type")
                    variant: "primary"
                    onClicked: typeDialog.openFor(-1, "")
                }
                PillButton {
                    text: qsTr("＋  Add category")
                    variant: "primary"
                    onClicked: categoryDialog.openFor(-1, "", page.defaultNewColor)
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Types are the actual banking/financial products an account can be (CCP, Livret A, "
                    + "Assurance Vie, …). Categories are the usage bucket (Day-to-day, Savings, Investments, "
                    + "Urgent savings, …) and drive the badge color shown on account rows. Both are picked "
                    + "per-account on Manage Accounts.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            // ── Account types ─────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: typesCol.implicitHeight + 50
                title: qsTr("Account types (%1)").arg(AccountController.accountTypes.length)

                ColumnLayout {
                    id: typesCol
                    anchors.fill: parent
                    spacing: 10

                    EmptyState {
                        visible: AccountController.accountTypes.length === 0
                        message: qsTr("No account types yet — add one above.")
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0 // else the layout keeps it as wide as one line
                        spacing: 10

                        Repeater {
                            model: AccountController.accountTypes
                            delegate: Rectangle {
                                id: typeChip
                                required property var modelData
                                required property int index
                                width: typeChipRow.implicitWidth + 20
                                height: 32
                                radius: 16
                                color: Theme.mantle
                                border.color: Theme.surface0

                                RowLayout {
                                    id: typeChipRow
                                    anchors.centerIn: parent
                                    spacing: 6
                                    Rectangle {
                                        Layout.preferredWidth: 14; Layout.preferredHeight: 14; radius: 7
                                        color: Theme.adapt(typeChip.modelData.color)
                                        border.color: Theme.surface0
                                    }
                                    Text { text: typeChip.modelData.name; font.pixelSize: 14; color: Theme.text }
                                    GhostButton {
                                        text: "✎"
                                        textColor: Theme.blue
                                        horizontalPadding: 5
                                        onClicked: typeDialog.openFor(typeChip.index, typeChip.modelData.name)
                                    }
                                    GhostButton {
                                        text: "×"
                                        variant: "danger"
                                        fontSize: 15
                                        bold: true
                                        horizontalPadding: 5
                                        onClicked: deleteTypeDialog.openFor(typeChip.index, typeChip.modelData.name)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── Account categories ───────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: catsCol.implicitHeight + 50
                title: qsTr("Account categories (%1)").arg(AccountController.accountCategories.length)

                ColumnLayout {
                    id: catsCol
                    anchors.fill: parent
                    spacing: 10

                    EmptyState {
                        visible: AccountController.accountCategories.length === 0
                        message: qsTr("No account categories yet — add one above.")
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0 // else the layout keeps it as wide as one line
                        spacing: 10

                        Repeater {
                            model: AccountController.accountCategories
                            delegate: Rectangle {
                                id: catChip
                                required property var modelData
                                required property int index
                                width: chipRow.implicitWidth + 20
                                height: 32
                                radius: 16
                                color: Theme.mantle
                                border.color: Theme.surface0

                                RowLayout {
                                    id: chipRow
                                    anchors.centerIn: parent
                                    spacing: 6
                                    Rectangle {
                                        Layout.preferredWidth: 14; Layout.preferredHeight: 14; radius: 7
                                        color: Theme.adapt(catChip.modelData.color)
                                        border.color: Theme.surface0
                                    }
                                    Text { text: catChip.modelData.name; font.pixelSize: 14; color: Theme.text }
                                    GhostButton {
                                        text: "✎"
                                        textColor: Theme.blue
                                        horizontalPadding: 5
                                        onClicked: categoryDialog.openFor(catChip.index, catChip.modelData.name, catChip.modelData.color)
                                    }
                                    GhostButton {
                                        text: "×"
                                        variant: "danger"
                                        fontSize: 15
                                        bold: true
                                        horizontalPadding: 5
                                        onClicked: deleteCategoryDialog.openFor(catChip.index, catChip.modelData.name)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── Asset categories (the assets of the Investments page) ─────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: assetCatsCol.implicitHeight + 50
                title: qsTr("Asset categories (%1)").arg(AccountController.assetCategories.length)

                ColumnLayout {
                    id: assetCatsCol
                    anchors.fill: parent
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("The category of each asset of an investment account (Investments page).")
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }
                        PillButton {
                            text: qsTr("＋  Add")
                            variant: "neutral"
                            onClicked: assetCategoryDialog.openFor(-1, "")
                        }
                    }

                    EmptyState {
                        visible: AccountController.assetCategories.length === 0
                        message: qsTr("No asset categories yet.")
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 10

                        Repeater {
                            model: AccountController.assetCategories
                            delegate: Rectangle {
                                id: assetCatChip
                                required property var modelData
                                required property int index
                                width: assetCatChipRow.implicitWidth + 20
                                height: 32
                                radius: 16
                                color: Theme.mantle
                                border.color: Theme.surface0

                                RowLayout {
                                    id: assetCatChipRow
                                    anchors.centerIn: parent
                                    spacing: 6
                                    Text { text: assetCatChip.modelData.name; font.pixelSize: 14; color: Theme.text }
                                    GhostButton {
                                        text: "✎"
                                        textColor: Theme.blue
                                        horizontalPadding: 5
                                        onClicked: assetCategoryDialog.openFor(assetCatChip.index, assetCatChip.modelData.name)
                                    }
                                    GhostButton {
                                        text: "×"
                                        variant: "danger"
                                        fontSize: 15
                                        bold: true
                                        horizontalPadding: 5
                                        onClicked: deleteAssetCategoryDialog.openFor(assetCatChip.index, assetCatChip.modelData.name)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ── Add / edit asset category dialog ─────────────────────────────────────
    FormDialog {
        id: assetCategoryDialog
        dialogTitle: assetCategoryDialog.editIndex < 0 ? qsTr("New asset category") : qsTr("Edit asset category")
        saveText: assetCategoryDialog.editIndex < 0 ? qsTr("Add") : qsTr("Save")
        width: 360

        property int editIndex: -1

        function openFor(idx, name) { editIndex = idx; assetCatNameRow.text = name; open() }

        FormRow { id: assetCatNameRow; label: qsTr("Name"); labelWidth: 50; placeholderText: qsTr("e.g. Bonds") }

        onSaveClicked: {
            var trimmed = assetCatNameRow.text.trim()
            if (trimmed.length === 0)
                return
            if (editIndex < 0) {
                AccountController.addAssetCategory(trimmed)
            } else {
                AccountController.renameAssetCategory(editIndex, trimmed)
            }
            close()
        }
    }

    // ── Delete asset category confirmation ───────────────────────────────────
    ConfirmDialog {
        id: deleteAssetCategoryDialog
        dialogTitle: qsTr("Delete asset category?")
        confirmText: qsTr("Delete")

        property int categoryIndex: -1

        function openFor(idx, name) {
            categoryIndex = idx
            message = qsTr("This removes “%1” from the list. The assets of this category then have no "
                + "category. This cannot be undone.").arg(name)
            open()
        }

        onConfirmed: AccountController.removeAssetCategory(deleteAssetCategoryDialog.categoryIndex)
    }

    // ── Add / edit type dialog ────────────────────────────────────────────────
    FormDialog {
        id: typeDialog
        dialogTitle: typeDialog.editIndex < 0 ? qsTr("New account type") : qsTr("Edit account type")
        saveText: typeDialog.editIndex < 0 ? qsTr("Add") : qsTr("Save")
        preferredWidth: 360

        property int editIndex: -1

        function openFor(idx, name) {
            editIndex = idx
            typeNameRow.text = name
            if (idx >= 0)
                typeColorRow.selectedColor = AccountController.accountTypes[idx].color
            open()
        }

        FormRow { id: typeNameRow; label: qsTr("Name"); labelWidth: 50; placeholderText: qsTr("e.g. PEA") }

        // A new type gets a colour from its name.
        ColumnLayout {
            visible: typeDialog.editIndex >= 0
            spacing: 8
            Text { text: qsTr("Color"); font.pixelSize: 15; color: Theme.overlay0 }
            ColorPickerRow { id: typeColorRow; dialogTitle: qsTr("Choose the color of the type") }
        }

        onSaveClicked: {
            var trimmed = typeNameRow.text.trim()
            if (trimmed.length === 0)
                return
            if (editIndex < 0) {
                AccountController.addAccountType(trimmed)
            } else {
                AccountController.renameAccountType(editIndex, trimmed)
                AccountController.setAccountTypeColor(editIndex, typeColorRow.selectedColor)
            }
            close()
        }
    }

    // ── Delete type confirmation ──────────────────────────────────────────────
    ConfirmDialog {
        id: deleteTypeDialog
        dialogTitle: qsTr("Delete account type?")
        confirmText: qsTr("Delete")

        property int typeIndex: -1

        function openFor(idx, name) {
            typeIndex = idx
            message = qsTr("This removes “%1” from the list. Accounts already using "
                + "it keep the name as plain text. This cannot be undone.").arg(name)
            open()
        }

        onConfirmed: AccountController.removeAccountType(deleteTypeDialog.typeIndex)
    }

    // ── Add / edit category dialog ──────────────────────────────────────────
    FormDialog {
        id: categoryDialog
        dialogTitle: categoryDialog.editIndex < 0 ? qsTr("New account category") : qsTr("Edit account category")
        saveText: categoryDialog.editIndex < 0 ? qsTr("Add") : qsTr("Save")

        property int editIndex: -1

        function openFor(idx, name, color) {
            editIndex = idx
            catNameRow.text = name
            colorRow.selectedColor = color
            open()
        }

        FormRow { id: catNameRow; label: qsTr("Name"); labelWidth: 50; placeholderText: qsTr("e.g. Urgent savings") }

        ColumnLayout {
            spacing: 8
            Text { text: qsTr("Color"); font.pixelSize: 15; color: Theme.overlay0 }
            ColorPickerRow { id: colorRow; dialogTitle: qsTr("Choose category color") }
        }

        onSaveClicked: {
            var trimmed = catNameRow.text.trim()
            if (trimmed.length === 0)
                return
            if (editIndex < 0) {
                AccountController.addAccountCategory(trimmed, colorRow.selectedColor)
            } else {
                AccountController.renameAccountCategory(editIndex, trimmed)
                AccountController.setAccountCategoryColor(editIndex, colorRow.selectedColor)
            }
            close()
        }
    }

    // ── Delete category confirmation ────────────────────────────────────────
    ConfirmDialog {
        id: deleteCategoryDialog
        dialogTitle: qsTr("Delete account category?")
        confirmText: qsTr("Delete")

        property int categoryIndex: -1

        function openFor(idx, name) {
            categoryIndex = idx
            message = qsTr("This removes “%1” from the list. Accounts already using it "
                + "keep the name as plain text. This cannot be undone.").arg(name)
            open()
        }

        onConfirmed: AccountController.removeAccountCategory(deleteCategoryDialog.categoryIndex)
    }
}
