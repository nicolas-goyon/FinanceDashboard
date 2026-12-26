pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Categories Management — Cash Flow → "Categories" ───────────
// (category renamed from "Transactions Management", action renamed from
// "Manage Categories", both 2026-07-18)
// Add/rename/recolor/remove categories and their subcategories. Backed by
// CategoryController (QML_SINGLETON, src/controllers/dataentry/
// CategoryController.h) — the same shared instance read by the import
// review table (ImportSnapshotPage.qml), so edits made here show up
// immediately there too.
// DB-backed (categories/subcategories tables — see CategoryController.h): every add/rename/recolor/remove
// here writes through to SQLite immediately, so deletions are permanent
// across restarts — hence the confirmation prompt before removing a
// category. Replaces the old keyword auto-suggestion system, removed per
// product decision — categories/subcategories are now a user-managed list
// picked manually everywhere.
//
// Built from the shared qml/components/ (PageHeader, GhostButton,
// FormDialog, FormRow, ColorPickerRow, ConfirmDialog, EmptyState, TableRow,
// CategoryUpgradeDialog).

Item {
    id: page

    signal closeRequested()

    readonly property color defaultNewColor: Theme.blue

    // The move to the shorter default categories: offered while the database
    // has old default categories.
    property var upgrade: CategoryController.upgradePreview()
    Connections {
        target: CategoryController
        function onCategoriesChanged() { page.upgrade = CategoryController.upgradePreview() }
    }

    CategoryUpgradeDialog { id: upgradeDialog }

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
                title: qsTr("Categories & Subcategories")
                onBackClicked: page.closeRequested()

                StatusBadge {
                    visible: CategoryController.statusText.length > 0
                    text: CategoryController.statusText
                    variant: CategoryController.statusLevel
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
                text: qsTr("Categories and subcategories used everywhere a transaction gets classified "
                    + "(statement import). Colors are just for legends/swatches — no charts read "
                    + "them yet.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            // ── The shorter default categories ───────────────────────────────
            ChartCard {
                visible: page.upgrade.available
                Layout.fillWidth: true
                implicitHeight: upgradeFlow.implicitHeight + 50
                title: qsTr("A shorter list of categories")

                ColumnLayout {
                    id: upgradeFlow
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    spacing: 10
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("The default categories have less detail now: 13 categories, and one subcategory "
                            + "where there were several (doctor, pharmacy and dentist become Care). Your operations "
                            + "and your rules follow. You see what changes before you accept.")
                        font.pixelSize: 14
                        color: Theme.subtext0
                    }
                    PillButton {
                        text: qsTr("Use the new categories…")
                        variant: "primary"
                        onClicked: upgradeDialog.openWith(CategoryController.upgradePreview())
                    }
                }
            }

            // ── Category list ────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: catsCol.implicitHeight + 50
                title: qsTr("Categories (%1)").arg(CategoryController.categories.length)

                ColumnLayout {
                    id: catsCol
                    anchors.fill: parent
                    spacing: 14

                    EmptyState {
                        visible: CategoryController.categories.length === 0
                        message: qsTr("No categories yet — add one above.")
                    }

                    Repeater {
                        model: CategoryController.categories
                        delegate: ColumnLayout {
                            id: catRow
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0 // no gap: one line is always under the cursor

                            // Category header row
                            TableRow {
                                objectName: "categoryRow_" + catRow.index
                                Layout.fillWidth: true
                                Layout.preferredHeight: 34
                                striped: false

                                RowLayout {
                                    anchors { fill: parent; leftMargin: 10; rightMargin: 8 }
                                    spacing: 10

                                    Rectangle {
                                        Layout.preferredWidth: 18; Layout.preferredHeight: 18; radius: 9
                                        color: Theme.adapt(catRow.modelData.color)
                                        border.color: Theme.surface0
                                    }
                                    Text {
                                        text: catRow.modelData.name
                                        font.pixelSize: 16
                                        font.bold: true
                                        color: Theme.text
                                    }
                                    Text {
                                        text: catRow.modelData.subcategories.length === 1
                                            ? qsTr("(1 subcategory)")
                                            : qsTr("(%1 subcategories)").arg(catRow.modelData.subcategories.length)
                                        font.pixelSize: 13
                                        color: Theme.overlay0
                                    }
                                    Item { Layout.fillWidth: true }

                                    GhostButton {
                                        text: qsTr("✎ Edit")
                                        textColor: Theme.blue
                                        onClicked: categoryDialog.openFor(catRow.index, catRow.modelData.name, catRow.modelData.color)
                                    }
                                    GhostButton {
                                        text: qsTr("＋ Subcategory")
                                        textColor: Theme.green
                                        onClicked: subcategoryDialog.openFor(
                                            catRow.index, -1, "",
                                            CategoryController.suggestSubcategoryColor(catRow.index), false)
                                    }
                                    GhostButton {
                                        text: "×"
                                        variant: "danger"
                                        fontSize: 17
                                        bold: true
                                        horizontalPadding: 6
                                        onClicked: deleteCategoryDialog.openFor(catRow.index, catRow.modelData.name)
                                    }
                                }
                            }

                            // Subcategory rows (indented)
                            Repeater {
                                model: catRow.modelData.subcategories
                                delegate: TableRow {
                                    id: subRow
                                    required property var modelData
                                    required property int index
                                    objectName: "subcategoryRow_" + catRow.index + "_" + subRow.index
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 32
                                    striped: false

                                    RowLayout {
                                        // The indent is inside the line: the highlight keeps the full width.
                                        anchors { fill: parent; leftMargin: 38; rightMargin: 8 }
                                        spacing: 10

                                        Rectangle {
                                            Layout.preferredWidth: 14; Layout.preferredHeight: 14; radius: 7
                                            color: Theme.adapt(subRow.modelData.color)
                                            border.color: Theme.surface0
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: subRow.modelData.internalTransfer
                                                ? qsTr("%1  ⇄ internal transfer").arg(subRow.modelData.name)
                                                : subRow.modelData.name
                                            elide: Text.ElideRight
                                            font.pixelSize: 15
                                            color: Theme.subtext0
                                        }
                                        GhostButton {
                                            text: qsTr("✎ Edit")
                                            textColor: Theme.blue
                                            fontSize: 12
                                            onClicked: subcategoryDialog.openFor(catRow.index, subRow.index, subRow.modelData.name, subRow.modelData.color,
                                                                                  subRow.modelData.internalTransfer)
                                        }
                                        GhostButton {
                                            text: "×"
                                            variant: "danger"
                                            fontSize: 15
                                            bold: true
                                            horizontalPadding: 5
                                            onClicked: CategoryController.removeSubcategory(catRow.index, subRow.index)
                                        }
                                    }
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

    // ── Add / edit category dialog ──────────────────────────────────────────
    FormDialog {
        id: categoryDialog
        dialogTitle: categoryDialog.editIndex < 0 ? qsTr("New category") : qsTr("Edit category")
        saveText: categoryDialog.editIndex < 0 ? qsTr("Add") : qsTr("Save")

        property int editIndex: -1

        function openFor(idx, name, color) {
            editIndex = idx
            nameRow.text = name
            colorRow.selectedColor = color
            open()
        }

        FormRow { id: nameRow; label: qsTr("Name"); placeholderText: qsTr("e.g. Health") }

        ColumnLayout {
            spacing: 8
            Text { text: qsTr("Color"); font.pixelSize: 15; color: Theme.overlay0 }
            ColorPickerRow { id: colorRow; dialogTitle: qsTr("Choose category color") }
        }

        onSaveClicked: {
            var trimmed = nameRow.text.trim()
            if (trimmed.length === 0)
                return
            if (editIndex < 0) {
                CategoryController.addCategory(trimmed, colorRow.selectedColor)
            } else {
                CategoryController.renameCategory(editIndex, trimmed)
                CategoryController.setCategoryColor(editIndex, colorRow.selectedColor)
            }
            close()
        }
    }

    // ── Add / edit subcategory dialog ───────────────────────────────────────
    FormDialog {
        id: subcategoryDialog
        dialogTitle: subcategoryDialog.editSubIndex < 0 ? qsTr("New subcategory") : qsTr("Edit subcategory")
        saveText: subcategoryDialog.editSubIndex < 0 ? qsTr("Add") : qsTr("Save")

        property int parentCategoryIndex: -1
        property int editSubIndex: -1

        function openFor(catIndex, subIndex, name, color, internalTransfer) {
            parentCategoryIndex = catIndex
            editSubIndex = subIndex
            subNameRow.text = name
            subColorRow.selectedColor = color
            subTransferBox.checked = internalTransfer
            open()
        }

        FormRow { id: subNameRow; label: qsTr("Name"); placeholderText: qsTr("e.g. Pharmacy") }

        ColumnLayout {
            spacing: 8
            Text { text: qsTr("Color"); font.pixelSize: 15; color: Theme.overlay0 }
            ColorPickerRow { id: subColorRow; dialogTitle: qsTr("Choose subcategory color") }
        }

        CheckBox {
            id: subTransferBox
            text: qsTr("Internal transfer (not income, not spending)")
            palette.windowText: Theme.text
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("For money that goes to another account of yours. The next operations that get this "
                + "subcategory are internal transfers. The saved operations do not change.")
            font.pixelSize: 12
            color: Theme.overlay0
        }

        onSaveClicked: {
            var trimmed = subNameRow.text.trim()
            if (trimmed.length === 0 || parentCategoryIndex < 0)
                return
            if (editSubIndex < 0) {
                CategoryController.addSubcategory(parentCategoryIndex, trimmed, subColorRow.selectedColor, subTransferBox.checked)
            } else {
                CategoryController.renameSubcategory(parentCategoryIndex, editSubIndex, trimmed)
                CategoryController.setSubcategoryColor(parentCategoryIndex, editSubIndex, subColorRow.selectedColor)
                CategoryController.setSubcategoryTransfer(parentCategoryIndex, editSubIndex, subTransferBox.checked)
            }
            close()
        }
    }

    // ── Delete category confirmation ────────────────────────────────────────
    // Deleting a category also drops all of its subcategories, so this asks
    // for an explicit confirmation before calling
    // CategoryController.removeCategory() (per product request — no
    // undo/history for category edits, see file header).
    ConfirmDialog {
        id: deleteCategoryDialog
        dialogTitle: qsTr("Delete category?")
        confirmText: qsTr("Delete")

        property int categoryIndex: -1

        function openFor(idx, name) {
            categoryIndex = idx
            message = qsTr("This will remove “%1” and all of its subcategories. This cannot be undone.").arg(name)
            open()
        }

        onConfirmed: CategoryController.removeCategory(deleteCategoryDialog.categoryIndex)
    }
}
