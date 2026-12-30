pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Savings → one account ────────────────────────────────────────────────────
// A tab for each savings account (Main.qml). Its value against the money paid
// in, its gains and its return per year, its rate (SavingsTermsDialog), the room
// under its ceiling; the value
// and the money paid in over time, with its valuations; the operations and the valuations, to add, change or
// remove. Read and written by SavingsAccountController.
Item {
    id: page

    // The account to show (accounts.id).
    property int accountId: -1
    // "all", "deposit", "withdrawal" or "interest".
    property string kindFilter: "all"
    // The error of a removal (the forms show their own).
    property string message: ""
    readonly property var rows: controller.operations.filter(function (row) {
        return page.kindFilter === "all" || row.kind === page.kindFilter
    })
    // A long history: the rows shown, and a button for the others.
    readonly property int rowStep: 100
    property int rowLimit: rowStep

    onAccountIdChanged: {
        page.kindFilter = "all"
        page.message = ""
        page.rowLimit = page.rowStep
    }
    onKindFilterChanged: page.rowLimit = page.rowStep

    SavingsAccountController {
        id: controller
        accountId: page.accountId
        onChanged: page.fillChart()
    }

    function fillChart() {
        chart.fill(controller.timestamps(), controller.values(), controller.paidInValues(), controller.valuationPoints)
    }

    Component.onCompleted: page.fillChart()

    // A new name or a new type (the menu of the tab).
    Connections {
        target: AccountController
        function onAccountsChanged() { controller.reload() }
    }

    component HeaderText: Text {
        font.pixelSize: 13
        color: Theme.overlay0
    }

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
                title: controller.exists ? controller.name : qsTr("Account not found")

                PillButton {
                    objectName: "savingsTerms"
                    visible: controller.isSavings
                    height: 36
                    text: qsTr("Rate and ceiling")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: termsDialog.openTerms()
                }
                PillButton {
                    objectName: "addSavingsValuation"
                    visible: controller.exists
                    height: 36
                    text: qsTr("＋ Valuation")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: valuationDialog.openNew()
                }
                PillButton {
                    objectName: "addSavingsOperation"
                    visible: controller.exists
                    height: 36
                    text: qsTr("＋ Operation")
                    fontSize: 14
                    // The kind of the filter, when there is one.
                    onClicked: operationDialog.openNew(page.kindFilter === "all" ? "deposit" : page.kindFilter)
                }
            }

            Text {
                visible: controller.exists && text.length > 0
                Layout.fillWidth: true
                Layout.topMargin: -10
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: controller.inNetWorth ? controller.details
                    : [controller.details, qsTr("not in your net worth")].filter(function (t) { return t.length > 0 }).join(" · ")
                font.pixelSize: 13
                color: Theme.overlay0
            }

            EmptyState {
                visible: !controller.exists
                Layout.fillWidth: true
                message: qsTr("This account is not in your savings accounts any more.")
            }

            Text {
                visible: page.message.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: page.message
                font.pixelSize: 13
                color: Theme.red
            }

            KpiGrid {
                objectName: "savingsAccountKpis"
                visible: controller.exists
                Layout.fillWidth: true
                maxColumns: controller.kpis.length > 5 ? 3 : 5
                kpis: controller.kpis
            }

            Text {
                objectName: "savingsGainNote"
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: controller.gainNote
                font.pixelSize: 13
                color: Theme.overlay0
            }

            PaidInChart {
                id: chart
                visible: controller.exists
                Layout.fillWidth: true
                title: qsTr("Valuation and money paid in (%1)").arg(controller.currencySymbol)
                currencySymbol: controller.currencySymbol
                minTimeMs: controller.minTimeMs
                maxTimeMs: controller.maxTimeMs
                valueMin: controller.valueMin
                valueMax: controller.valueMax
                months: controller.months
                onMonthsPicked: (months) => controller.months = months
                emptyText: controller.operations.length === 0 && controller.valuations.length === 0
                    ? qsTr("No data yet: add a valuation (the balance of today) or an operation.") : ""
            }

            GridLayout {
                id: tables
                visible: controller.exists
                Layout.fillWidth: true
                columns: width > 1240 ? 2 : 1
                columnSpacing: 24
                rowSpacing: 16

                // ── Operations ────────────────────────────────────────────────
                ChartCard {
                    objectName: "savingsOperations"
                    Layout.fillWidth: true
                    Layout.preferredWidth: tables.columns > 1 ? tables.width - 520 - tables.columnSpacing : tables.width
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: operationsCol.implicitHeight + 50
                    title: qsTr("Operations (%1)").arg(page.rows.length)

                    ColumnLayout {
                        id: operationsCol
                        anchors.fill: parent
                        spacing: 8

                        ChipGroup {
                            objectName: "savingsKindChips"
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            model: [
                                { value: "all", label: qsTr("All") },
                                { value: "deposit", label: qsTr("Deposits") },
                                { value: "withdrawal", label: qsTr("Withdrawals") },
                                { value: "interest", label: qsTr("Interest") }
                            ]
                            current: page.kindFilter
                            onPicked: (value) => page.kindFilter = value
                        }

                        Text {
                            visible: page.rows.length === 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: controller.operations.length === 0
                                ? qsTr("No operation yet: add one, or import a statement of this account.")
                                : qsTr("No operation of this kind.")
                            font.pixelSize: 14
                            color: Theme.overlay0
                        }

                        TableScrollView {
                            id: opScroll
                            visible: page.rows.length > 0
                            Layout.fillWidth: true
                            Layout.preferredWidth: 0
                            Layout.preferredHeight: opTable.implicitHeight
                                + (opScroll.ScrollBar.horizontal.visible ? opScroll.ScrollBar.horizontal.height : 0)
                            ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                            ScrollBar.horizontal.policy: opTable.columnsWidth > opScroll.availableWidth
                                ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                            contentWidth: opTable.width
                            contentHeight: opTable.implicitHeight

                            ColumnLayout {
                                id: opTable
                                // 85 + 125 + 80 + 105 + 105 + 150 = 650, 5 spacings
                                // of 10 and the 10 + 10 margins of a row.
                                readonly property real columnsWidth: 650 + 5 * 10 + 20
                                Binding on width { value: Math.max(opScroll.availableWidth, opTable.columnsWidth); delayed: true }
                                spacing: 0

                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 10
                                    Layout.rightMargin: 10
                                    Layout.bottomMargin: 6
                                    spacing: 10
                                    HeaderText { Layout.preferredWidth: 85; text: qsTr("Date") }
                                    HeaderText { Layout.fillWidth: true; Layout.minimumWidth: 125; Layout.preferredWidth: 125; text: qsTr("Name") }
                                    HeaderText { Layout.preferredWidth: 80; text: qsTr("Operation") }
                                    HeaderText { Layout.preferredWidth: 105; horizontalAlignment: Text.AlignRight; text: qsTr("Amount") }
                                    HeaderText { Layout.preferredWidth: 105; horizontalAlignment: Text.AlignRight; text: qsTr("Balance after") }
                                    Item { Layout.preferredWidth: 150 }
                                }

                                Repeater {
                                    model: page.rows.slice(0, page.rowLimit)
                                    delegate: TableRow {
                                        id: opRow
                                        required property var modelData
                                        required property int index
                                        rowIndex: index
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: Math.max(44, opLayout.implicitHeight + 8)

                                        RowLayout {
                                            id: opLayout
                                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                            spacing: 10

                                            Text { Layout.preferredWidth: 85; text: opRow.modelData.dateText; font.pixelSize: 14; color: Theme.text }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 125
                                                Layout.preferredWidth: 125
                                                spacing: 0
                                                Text {
                                                    Layout.fillWidth: true
                                                    text: opRow.modelData.name.length > 0 ? opRow.modelData.name : "—"
                                                    textFormat: Text.PlainText
                                                    elide: Text.ElideRight
                                                    font.pixelSize: 14
                                                    font.bold: true
                                                    color: Theme.text
                                                }
                                                Text {
                                                    visible: text.length > 0
                                                    Layout.fillWidth: true
                                                    text: opRow.modelData.roundUp ? qsTr("⇄ Round-up")
                                                        : opRow.modelData.internalTransfer ? qsTr("⇄ Internal transfer")
                                                        : [opRow.modelData.category, opRow.modelData.subcategory]
                                                            .filter(function (t) { return t.length > 0 }).join(" › ")
                                                    textFormat: Text.PlainText
                                                    elide: Text.ElideRight
                                                    font.pixelSize: 12
                                                    color: Theme.overlay0
                                                }
                                            }
                                            Text {
                                                Layout.preferredWidth: 80
                                                wrapMode: Text.WordWrap
                                                text: opRow.modelData.kindText
                                                font.pixelSize: 14
                                                color: opRow.modelData.kind === "interest" ? Theme.blue
                                                     : opRow.modelData.kind === "withdrawal" ? Theme.peach : Theme.subtext0
                                            }
                                            Text {
                                                Layout.preferredWidth: 105
                                                horizontalAlignment: Text.AlignRight
                                                text: opRow.modelData.amountText
                                                font.pixelSize: 14
                                                font.bold: true
                                                color: opRow.modelData.kind === "withdrawal" ? Theme.text : Theme.green
                                            }
                                            Text { Layout.preferredWidth: 105; horizontalAlignment: Text.AlignRight; text: opRow.modelData.balanceText; font.pixelSize: 14; color: Theme.subtext0 }
                                            Row {
                                                Layout.preferredWidth: 150
                                                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                                layoutDirection: Qt.RightToLeft
                                                spacing: 4
                                                GhostButton {
                                                    objectName: "removeSavingsOperation"
                                                    text: qsTr("Remove")
                                                    variant: "danger"
                                                    onClicked: removeOperationDialog.openFor(opRow.modelData)
                                                }
                                                GhostButton {
                                                    objectName: "editSavingsOperation"
                                                    text: qsTr("Edit")
                                                    onClicked: operationDialog.openFor(opRow.modelData)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        PillButton {
                            visible: page.rows.length > page.rowLimit
                            text: qsTr("Show %1 more").arg(Math.min(page.rowStep, page.rows.length - page.rowLimit))
                            variant: "neutral"
                            fontSize: 13
                            onClicked: page.rowLimit += page.rowStep
                        }
                    }
                }

                // ── Valuations ────────────────────────────────────────────────
                ChartCard {
                    objectName: "savingsValuations"
                    Layout.fillWidth: true
                    Layout.preferredWidth: tables.columns > 1 ? 520 : tables.width
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: valuationsCol.implicitHeight + 50
                    title: qsTr("Valuations (%1)").arg(controller.valuations.length)

                    ColumnLayout {
                        id: valuationsCol
                        anchors.fill: parent
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("The balances that you read at your bank. The gap is what your operations do not "
                                + "explain: interest, or a missing operation.")
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }

                        TableScrollView {
                            id: valScroll
                            visible: controller.valuations.length > 0
                            Layout.fillWidth: true
                            Layout.preferredWidth: 0
                            Layout.preferredHeight: valTable.implicitHeight
                                + (valScroll.ScrollBar.horizontal.visible ? valScroll.ScrollBar.horizontal.height : 0)
                            ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                            ScrollBar.horizontal.policy: valTable.columnsWidth > valScroll.availableWidth
                                ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                            contentWidth: valTable.width
                            contentHeight: valTable.implicitHeight

                            ColumnLayout {
                                id: valTable
                                // 105 + 105 + 100 + 150 = 460, 3 spacings of 10
                                // and the 10 + 10 margins of a row.
                                readonly property real columnsWidth: 460 + 3 * 10 + 20
                                Binding on width { value: Math.max(valScroll.availableWidth, valTable.columnsWidth); delayed: true }
                                spacing: 0

                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 10
                                    Layout.rightMargin: 10
                                    Layout.bottomMargin: 6
                                    spacing: 10
                                    HeaderText { Layout.fillWidth: true; Layout.preferredWidth: 105; text: qsTr("Date") }
                                    HeaderText { Layout.preferredWidth: 105; horizontalAlignment: Text.AlignRight; text: qsTr("Balance") }
                                    InfoLabel {
                                        Layout.preferredWidth: 100
                                        Layout.maximumWidth: 100
                                        alignRight: true
                                        text: qsTr("Gap")
                                        info: qsTr("The part of the balance that your operations do not explain: interest, or a missing operation.")
                                        method: qsTr("this valuation − (the valuation before it + the operations since).")
                                    }
                                    Item { Layout.preferredWidth: 150 }
                                }

                                Repeater {
                                    model: controller.valuations
                                    delegate: TableRow {
                                        id: valRow
                                        required property var modelData
                                        required property int index
                                        rowIndex: index
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: Math.max(44, valLayout.implicitHeight + 8)

                                        RowLayout {
                                            id: valLayout
                                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                            spacing: 10

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.preferredWidth: 105
                                                spacing: 0
                                                Text { Layout.fillWidth: true; text: valRow.modelData.dateText; font.pixelSize: 14; color: Theme.text }
                                                Text {
                                                    visible: valRow.modelData.note.length > 0
                                                    Layout.fillWidth: true
                                                    text: valRow.modelData.note
                                                    textFormat: Text.PlainText
                                                    elide: Text.ElideRight
                                                    font.pixelSize: 12
                                                    color: Theme.overlay0
                                                }
                                            }
                                            Text { Layout.preferredWidth: 105; horizontalAlignment: Text.AlignRight; text: valRow.modelData.valueText; font.pixelSize: 14; font.bold: true; color: Theme.text }
                                            Text {
                                                Layout.preferredWidth: 100
                                                horizontalAlignment: Text.AlignRight
                                                text: valRow.modelData.expectedText.length === 0 ? "—"
                                                    : valRow.modelData.gapTone === 0 ? qsTr("none") : valRow.modelData.gapText
                                                font.pixelSize: 14
                                                color: valRow.modelData.gapTone > 0 ? Theme.green
                                                     : valRow.modelData.gapTone < 0 ? Theme.red : Theme.overlay0
                                                HoverHandler { id: gapHover }
                                                ToolTip.visible: gapHover.hovered && valRow.modelData.expectedText.length > 0
                                                ToolTip.text: qsTr("From the operations: %1").arg(valRow.modelData.expectedText)
                                            }
                                            Row {
                                                Layout.preferredWidth: 150
                                                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                                layoutDirection: Qt.RightToLeft
                                                spacing: 4
                                                GhostButton {
                                                    objectName: "removeSavingsValuation"
                                                    text: qsTr("Remove")
                                                    variant: "danger"
                                                    onClicked: removeValuationDialog.openFor(valRow.modelData)
                                                }
                                                GhostButton {
                                                    objectName: "editSavingsValuation"
                                                    text: qsTr("Edit")
                                                    onClicked: valuationDialog.openFor(valRow.modelData)
                                                }
                                            }
                                        }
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

    SavingsOperationDialog { id: operationDialog; account: controller; linker: transferLinkDialog }
    TransferLinkDialog { id: transferLinkDialog; onLinked: controller.reload() }
    SavingsValuationDialog { id: valuationDialog; account: controller }
    SavingsTermsDialog { id: termsDialog; account: controller }

    ConfirmDialog {
        id: removeOperationDialog
        dialogTitle: qsTr("Remove the operation")
        confirmText: qsTr("Remove")

        property int operationId: -1

        function openFor(row) {
            operationId = row.id
            const parts = [qsTr("Remove \"%1\" (%2) of %3?").arg(row.name).arg(row.amountText).arg(row.dateText)]
            if (row.internalTransfer)
                parts.push(qsTr("The other side of the internal transfer goes back to the operations to decide."))
            if (row.imported)
                parts.push(qsTr("It comes from a statement: a new import of this statement adds it again."))
            message = parts.join(" ")
            open()
        }

        onConfirmed: page.message = controller.removeOperation(removeOperationDialog.operationId) ? "" : controller.error
    }

    ConfirmDialog {
        id: removeValuationDialog
        dialogTitle: qsTr("Remove the valuation")
        confirmText: qsTr("Remove")

        property int valuationId: -1

        function openFor(row) {
            valuationId = row.id
            message = qsTr("Remove the valuation of %1 (%2)? The balance then comes from the valuation before it, "
                + "or from the operations.").arg(row.dateText).arg(row.valueText)
            open()
        }

        onConfirmed: page.message = controller.removeValuation(removeValuationDialog.valuationId) ? "" : controller.error
    }
}
