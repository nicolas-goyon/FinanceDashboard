pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Regular Operations — Cash Flow → "Regular Operations" ───────────────────
// The payments of the current accounts that come back: subscriptions, bills,
// income, automatic transfers. What they weigh in a month, the series that the
// app finds (to confirm or refuse), and the confirmed ones by kind. Backed by
// RegularOperationsController. The rhythm of one operation is set by hand in
// the "✎ Edit" dialog of a transaction (TransactionTable).
Item {
    id: page

    // The user confirmed, refused or changed an operation.
    signal edited()

    readonly property var kindNames: ({
        subscription: qsTr("Subscription"),
        bill: qsTr("Bill or rent"),
        income: qsTr("Income"),
        transfer: qsTr("Automatic transfer")
    })
    // The kinds that an operation can have: money received is not a cost.
    function kindsOf(credit) {
        return credit ? ["income", "transfer"] : ["subscription", "bill", "transfer"]
    }

    RegularOperationsController {
        id: regular
        onChanged: page.edited()
    }

    Component.onCompleted: regular.reload()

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
                title: qsTr("Regular Operations")

                StatusBadge {
                    visible: regular.statusText.length > 0
                    text: regular.statusText
                    variant: regular.statusLevel
                }
                PillButton {
                    objectName: "regularConfirmAll"
                    visible: regular.suggestionCount > 1
                    text: qsTr("Confirm all (%1)").arg(regular.suggestionCount)
                    variant: "primary"
                    onClicked: regular.confirmAll()
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The app looks for payments of a similar amount, with the same name, that come back every month, "
                    + "every 2, 3 or 6 months, or every year. A few days early or late do not matter. "
                    + "For a yearly payment that you have only once, open the operation with “✎ Edit” and choose its rhythm.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            RateNote {
                Layout.fillWidth: true
                note: regular.rateNote
            }

            KpiGrid {
                Layout.fillWidth: true
                visible: regular.groups.length > 0
                kpis: regular.kpis
            }

            // ── Suggestions ──────────────────────────────────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: suggestionsCol.implicitHeight + 50
                title: qsTr("Suggestions (%1)").arg(regular.suggestionCount)

                ColumnLayout {
                    id: suggestionsCol
                    anchors.fill: parent
                    spacing: 0

                    EmptyState {
                        visible: regular.suggestionCount === 0
                        message: qsTr("No regular operation to confirm.")
                    }

                    Repeater {
                        model: regular.suggestions
                        delegate: TableRow {
                            id: suggestion
                            required property var modelData
                            required property int index
                            readonly property var kinds: page.kindsOf(modelData.credit)
                            objectName: "regularSuggestion_" + index
                            rowIndex: index
                            Layout.fillWidth: true
                            Layout.preferredHeight: suggestionGrid.implicitHeight + 16

                            // A narrow window puts the buttons under the text.
                            GridLayout {
                                id: suggestionGrid
                                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 10; rightMargin: 10 }
                                columns: suggestion.width > 760 ? 2 : 1
                                columnSpacing: 12
                                rowSpacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        spacing: 0
                                        Text { Layout.fillWidth: true; text: suggestion.modelData.name; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 15; font.bold: true; color: Theme.text }
                                        Text {
                                            Layout.fillWidth: true
                                            text: [suggestion.modelData.rhythm, suggestion.modelData.detail, suggestion.modelData.account].join(" · ")
                                            textFormat: Text.PlainText
                                            elide: Text.ElideRight
                                            font.pixelSize: 12
                                            color: Theme.overlay0
                                        }
                                    }
                                    Text { text: suggestion.modelData.amountText; font.pixelSize: 15; font.bold: true; color: suggestion.modelData.credit ? Theme.green : Theme.text }
                                }
                                Flow {
                                    Layout.fillWidth: suggestionGrid.columns === 1
                                    Layout.preferredWidth: suggestionGrid.columns === 2 ? implicitWidth : -1
                                    Layout.minimumWidth: 0
                                    spacing: 8
                                    SelectBox {
                                        id: kindBox
                                        objectName: "regularSuggestionKind"
                                        width: 180
                                        implicitHeight: 28
                                        font.pixelSize: 13
                                        model: suggestion.kinds.map((kind) => page.kindNames[kind])
                                        currentIndex: suggestion.kinds.indexOf(suggestion.modelData.kind)
                                    }
                                    GhostButton {
                                        height: 28
                                        text: qsTr("✓ Confirm")
                                        textColor: Theme.green
                                        onClicked: regular.confirm(suggestion.index, suggestion.kinds[kindBox.currentIndex])
                                    }
                                    GhostButton {
                                        height: 28
                                        text: qsTr("Not regular")
                                        variant: "danger"
                                        onClicked: regular.refuse(suggestion.index)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── The confirmed operations, one card for each kind ──────────────
            Repeater {
                model: regular.groups
                delegate: ChartCard {
                    id: group
                    required property var modelData
                    objectName: "regularGroup_" + modelData.kind
                    Layout.fillWidth: true
                    implicitHeight: groupCol.implicitHeight + 50
                    title: qsTr("%1 — %2 a month").arg(group.modelData.title).arg(group.modelData.totalText)

                    ColumnLayout {
                        id: groupCol
                        anchors.fill: parent
                        spacing: 0

                        // A narrow window hides the last and the next payment.
                        readonly property bool wide: width > 680

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 10
                            Layout.rightMargin: 10
                            Layout.bottomMargin: 6
                            spacing: 10
                            Text { Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 200; text: qsTr("Operation"); font.pixelSize: 13; color: Theme.overlay0 }
                            Text { visible: groupCol.wide; Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: qsTr("Last"); font.pixelSize: 13; color: Theme.overlay0 }
                            Text { visible: groupCol.wide; Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: qsTr("Next, around"); font.pixelSize: 13; color: Theme.overlay0 }
                            Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: qsTr("Amount"); font.pixelSize: 13; color: Theme.overlay0 }
                            Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: qsTr("For a month"); font.pixelSize: 13; color: Theme.overlay0 }
                            Item { Layout.preferredWidth: 32 }
                        }

                        Repeater {
                            model: group.modelData.rows
                            delegate: TableRow {
                                id: line
                                required property var modelData
                                required property int index
                                objectName: "regularRow_" + modelData.id
                                rowIndex: index
                                Layout.fillWidth: true
                                Layout.preferredHeight: 48

                                RowLayout {
                                    anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                    spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        Layout.preferredWidth: 200
                                        spacing: 0
                                        Text { Layout.fillWidth: true; text: line.modelData.name; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 15; font.bold: true; color: line.modelData.active ? Theme.text : Theme.overlay0 }
                                        Text {
                                            Layout.fillWidth: true
                                            text: [line.modelData.rhythm,
                                                   !line.modelData.active ? qsTr("stopped? The expected payment is missing")
                                                       : line.modelData.counted ? "" : qsTr("not in the totals"),
                                                   line.modelData.account].filter((part) => part.length > 0).join(" · ")
                                            textFormat: Text.PlainText
                                            elide: Text.ElideRight
                                            font.pixelSize: 12
                                            color: line.modelData.active ? Theme.overlay0 : Theme.yellow
                                        }
                                    }
                                    Text { visible: groupCol.wide; Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: line.modelData.lastText; font.pixelSize: 14; color: Theme.subtext0 }
                                    Text { visible: groupCol.wide; Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: line.modelData.nextText; font.pixelSize: 14; color: Theme.subtext0 }
                                    Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: line.modelData.amountText; font.pixelSize: 14; color: Theme.subtext0 }
                                    Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: line.modelData.active ? line.modelData.monthText : "—"; font.pixelSize: 15; font.bold: true; color: Theme.text }
                                    RowActionsMenu {
                                        MenuAction { text: qsTr("Edit"); onTriggered: editDialog.openFor(line.modelData) }
                                        MenuAction { text: qsTr("Not regular any more"); danger: true; onTriggered: regular.stop(line.modelData.id) }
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

    // The name, the kind and the rhythm of a confirmed operation.
    FormDialog {
        id: editDialog
        dialogTitle: qsTr("Change the regular operation")
        preferredWidth: 460

        property int operationId: -1
        property var kinds: []

        function openFor(row) {
            operationId = row.id
            kinds = page.kindsOf(row.credit)
            nameRow.text = row.name
            editKindBox.model = kinds.map((kind) => page.kindNames[kind])
            editKindBox.currentIndex = kinds.indexOf(row.kind)
            rhythmBox.currentIndex = regular.rhythms.findIndex((rhythm) => rhythm.value === row.periodMonths)
            open()
        }

        FormRow { id: nameRow; objectName: "regularName"; label: qsTr("Name"); labelWidth: 80 }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 80; text: qsTr("Kind"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox { id: editKindBox; Layout.fillWidth: true }
        }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 80; text: qsTr("Rhythm"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox { id: rhythmBox; Layout.fillWidth: true; model: regular.rhythms; textRole: "label" }
        }

        saveEnabled: nameRow.text.trim().length > 0
        onSaveClicked: {
            if (regular.change(operationId, nameRow.text, kinds[editKindBox.currentIndex], regular.rhythms[rhythmBox.currentIndex].value))
                close()
        }
    }
}
