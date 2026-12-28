pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Category Rules — Cash Flow → "Category rules" (#249) ─────────────────────
// The rules "always put this merchant in this category", made with the ＋ of the
// RULE column in the import review: see them, change their category, remove
// them. Backed by CategoryRulesController.
Item {
    id: page

    CategoryRulesController { id: rulesController }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                title: qsTr("Category rules")

                StatusBadge {
                    visible: rulesController.statusText.length > 0
                    text: rulesController.statusText
                    variant: rulesController.statusLevel
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("At each import, a rule gives its category to every operation of the merchant, for the money "
                    + "that goes out and the money that comes in. A change counts for the next imports: the saved "
                    + "operations stay as they are.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            ChartCard {
                Layout.fillWidth: true
                implicitHeight: rulesCol.implicitHeight + 50
                title: qsTr("Rules (%1)").arg(rulesController.rules.length)

                ColumnLayout {
                    id: rulesCol
                    anchors.fill: parent
                    spacing: 0

                    EmptyState {
                        visible: rulesController.rules.length === 0
                        message: qsTr("No rule yet. In the review of an import, choose the category of a row, then click ＋ in the RULE column.")
                    }

                    Repeater {
                        model: rulesController.rules
                        delegate: TableRow {
                            id: ruleRow
                            required property var modelData
                            required property int index
                            objectName: "categoryRule_" + index
                            rowIndex: index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44

                            RowLayout {
                                anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                spacing: 10
                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: 200
                                    text: ruleRow.modelData.pattern
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.pixelSize: 15
                                    font.bold: true
                                    color: Theme.text
                                }
                                Rectangle {
                                    Layout.preferredWidth: 14; Layout.preferredHeight: 14; radius: 7
                                    visible: !ruleRow.modelData.missing
                                    color: Theme.adapt(CategoryController.categoryColor(ruleRow.modelData.category)) || Theme.overlay0
                                }
                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: 240
                                    readonly property string target: ruleRow.modelData.category
                                        + (ruleRow.modelData.subcategory.length > 0 ? " / " + ruleRow.modelData.subcategory : "")
                                    text: ruleRow.modelData.missing ? qsTr("⚠ %1: not in your categories any more").arg(target) : target
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.pixelSize: 15
                                    color: ruleRow.modelData.missing ? Theme.yellow : Theme.subtext0
                                }
                                RowActionsMenu {
                                    MenuAction { text: qsTr("Edit"); onTriggered: editDialog.openFor(ruleRow.modelData) }
                                    MenuAction { text: qsTr("Remove"); danger: true; onTriggered: removeDialog.openFor(ruleRow.modelData) }
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    FormDialog {
        id: editDialog
        dialogTitle: qsTr("Change the rule")
        preferredWidth: 460
        saveEnabled: categoryBox.currentIndex >= 0

        property int ruleId: -1
        property string pattern: ""
        readonly property string none: qsTr("None")

        function subcategoryNames(index) {
            const subs = index >= 0 ? CategoryController.categories[index].subcategories : []
            return [none].concat(subs.map((sub) => sub.name))
        }
        function openFor(rule) {
            ruleId = rule.id
            pattern = rule.pattern
            const names = CategoryController.categories.map((category) => category.name)
            categoryBox.model = names
            categoryBox.currentIndex = names.indexOf(rule.category)
            const subs = subcategoryNames(categoryBox.currentIndex)
            subcategoryBox.model = subs
            subcategoryBox.currentIndex = Math.max(0, rule.subcategory.length > 0 ? subs.indexOf(rule.subcategory, 1) : 0)
            open()
        }

        Text {
            Layout.fillWidth: true
            text: editDialog.pattern
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.pixelSize: 15
            font.bold: true
            color: Theme.text
        }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 100; text: qsTr("Category"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: categoryBox
                Layout.fillWidth: true
                onActivated: {
                    subcategoryBox.model = editDialog.subcategoryNames(currentIndex)
                    subcategoryBox.currentIndex = 0
                }
            }
        }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 100; text: qsTr("Subcategory"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox { id: subcategoryBox; Layout.fillWidth: true }
        }

        onSaveClicked: {
            if (rulesController.changeTarget(ruleId, categoryBox.currentText,
                                             subcategoryBox.currentIndex > 0 ? subcategoryBox.currentText : ""))
                close()
        }
    }

    ConfirmDialog {
        id: removeDialog
        dialogTitle: qsTr("Remove the rule?")
        confirmText: qsTr("Remove")

        property int ruleId: -1

        function openFor(rule) {
            ruleId = rule.id
            message = qsTr("The next imports will not use the rule “%1” any more. The saved operations do not change.").arg(rule.pattern)
            open()
        }

        onConfirmed: rulesController.removeRule(removeDialog.ruleId)
    }
}
