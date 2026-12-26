pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Account Details of a current account ─────────────────────────────────────
// "What comes in, what goes out, what is left?" One period for the whole
// dashboard: the KPIs, the balance day by day, the income and the spending of
// each month, their categories and the operations. The internal transfers are
// apart. Read by CurrentAccountController.
ColumnLayout {
    id: root

    property int accountId: -1

    // The date fields are open: the period is theirs once both are valid.
    property bool customOpen: false
    // A long period: the operations shown, and a button for the others.
    readonly property int rowStep: 50
    property int rowLimit: rowStep

    spacing: 16

    onAccountIdChanged: root.rowLimit = root.rowStep

    CurrentAccountController {
        id: controller
        accountId: root.accountId
        onChanged: root.fill()
    }

    function fill() {
        balanceLine.clear()
        const t = controller.timestamps()
        const b = controller.balances()
        for (let i = 0; i < t.length; ++i)
            balanceLine.append(t[i], b[i])
    }
    Component.onCompleted: root.fill()

    function applyCustom() {
        customError.visible = !controller.setCustomPeriod(fromField.text, toField.text)
        root.rowLimit = root.rowStep
    }

    // ── The period ───────────────────────────────────────────────────────────
    ChipGroup {
        objectName: "currentPeriodChips"
        Layout.fillWidth: true
        model: [
            { value: 1, label: qsTr("1 M") },
            { value: 3, label: qsTr("3 M") },
            { value: 6, label: qsTr("6 M") },
            { value: 12, label: qsTr("1 Y") },
            { value: 24, label: qsTr("2 Y") },
            { value: 0, label: qsTr("All") },
            { value: -1, label: qsTr("Custom") }
        ]
        current: root.customOpen ? -1 : controller.months
        onPicked: (value) => {
            root.customOpen = value === -1
            customError.visible = false
            root.rowLimit = root.rowStep
            if (value === -1) {
                // From the period on screen.
                fromField.text = controller.fromIso
                toField.text = controller.toIso
            } else {
                controller.months = value
            }
        }
    }
    Flow {
        visible: root.customOpen
        Layout.fillWidth: true
        spacing: 12
        DateField {
            id: fromField
            width: 230
            label: qsTr("From")
            labelWidth: 30
            field.onAccepted: root.applyCustom()
        }
        DateField {
            id: toField
            width: 230
            label: qsTr("to")
            labelWidth: 30
            field.onAccepted: root.applyCustom()
        }
        PillButton {
            objectName: "applyCustomPeriod"
            height: 36
            text: qsTr("Apply")
            fontSize: 13
            onClicked: root.applyCustom()
        }
        Text {
            id: customError
            visible: false
            height: 36
            verticalAlignment: Text.AlignVCenter
            text: qsTr("Choose two dates, the first before the second and before today.")
            font.pixelSize: 13
            color: Theme.red
        }
    }

    KpiGrid {
        objectName: "currentAccountKpis"
        Layout.fillWidth: true
        maxColumns: 3
        kpis: controller.kpis
    }

    // ── Balance over time ────────────────────────────────────────────────────
    ChartCard {
        Layout.fillWidth: true
        implicitHeight: 330
        title: qsTr("Balance over time (%1)").arg(controller.currencySymbol)

        ColumnLayout {
            anchors.fill: parent
            spacing: 6

            ChipGroup {
                objectName: "balanceAxisChips"
                Layout.alignment: Qt.AlignRight
                fontSize: 12
                model: [
                    { value: false, label: qsTr("Fitted axis") },
                    { value: true, label: qsTr("Axis from 0") }
                ]
                current: controller.fromZero
                onPicked: (value) => controller.fromZero = value
            }

            GraphsView {
                visible: controller.hasData
                Layout.fillWidth: true
                Layout.fillHeight: true
                theme: ChartTheme {}

                axisX: DateTimeAxis {
                    gridVisible: false
                    subGridVisible: false
                    min: new Date(controller.minTimeMs)
                    max: new Date(controller.maxTimeMs)
                    // Month names in the language of the app (DateAxisLabel).
                    labelFormat: "yyyy-MM-dd"
                    labelDelegate: Component {
                        DateAxisLabel {
                            displayFormat: controller.maxTimeMs - controller.minTimeMs <= 100 * 86400000 ? "d MMM" : "MMM yy"
                        }
                    }
                }
                axisY: ValueAxis {
                    subGridVisible: false
                    lineVisible: false
                    min: controller.valueMin
                    max: controller.valueMax
                    labelFormat: "%.0f"
                    labelDelegate: Component { MoneyAxisLabel {} }
                }
                LineSeries {
                    id: balanceLine
                    color: Theme.groupDayToDay
                    width: 2
                    pointDelegate: Component {
                        HoverPoint {
                            seriesName: qsTr("Balance")
                            suffix: " " + controller.currencySymbol
                            decimals: 2
                            dateFormat: "d MMM yyyy"
                        }
                    }
                }
            }
            EmptyState {
                visible: !controller.hasData
                Layout.alignment: Qt.AlignCenter
                message: qsTr("No operation yet: import a statement of this account.")
            }
            Item { visible: !controller.hasData; Layout.fillHeight: true }
        }
    }

    // ── Income and expenses ──────────────────────────────────────────────────
    ChartCard {
        visible: controller.hasData
        Layout.fillWidth: true
        implicitHeight: 290
        title: qsTr("Income and expenses (%1)").arg(controller.currencySymbol)
        info: qsTr("What came into the account and what left it, month by month (year by year for a long period).")
        method: qsTr("the sum of the credits, and the sum of the debits, without the internal transfers.")

        HistoryBarChart {
            anchors.fill: parent
            labels: controller.barLabels
            firstLabel: qsTr("Income")
            firstValues: controller.barIncome
            firstColor: Theme.green
            secondLabel: qsTr("Expenses")
            secondValues: controller.barSpending
            secondColor: Theme.peach
            suffix: " " + controller.currencySymbol
        }
    }

    GridLayout {
        id: donuts
        visible: controller.hasData
        Layout.fillWidth: true
        columns: width >= 700 ? 2 : 1
        columnSpacing: 16
        rowSpacing: 16

        CategoryDonutCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            title: qsTr("Expenses by category")
            info: qsTr("Where the money that left the account went over the period, without the internal transfers.")
            method: qsTr("the sum of the debits of each category.")
            suffix: " " + controller.currencySymbol
            items: controller.spendingCategories
            emptyText: qsTr("No expense in this period.")
        }
        CategoryDonutCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            title: qsTr("Income by category")
            info: qsTr("Where the money that came into the account comes from over the period, without the internal transfers.")
            method: qsTr("the sum of the credits of each category.")
            suffix: " " + controller.currencySymbol
            items: controller.incomeCategories
            emptyText: qsTr("No income in this period.")
        }
    }

    // ── Operations ───────────────────────────────────────────────────────────
    ChartCard {
        visible: controller.hasData
        Layout.fillWidth: true
        implicitHeight: operationsCol.implicitHeight + 50
        title: qsTr("Operations of the period (%1)").arg(controller.operations.length)

        ColumnLayout {
            id: operationsCol
            anchors { left: parent.left; right: parent.right; top: parent.top }
            spacing: 8

            EmptyState {
                visible: controller.operations.length === 0
                message: qsTr("No operation in this period.")
            }
            DataTable {
                objectName: "currentOperations"
                visible: controller.operations.length > 0
                Layout.fillWidth: true
                rows: controller.operations.slice(0, root.rowLimit)
                fillMinimum: 200
                columns: [
                    { title: qsTr("Date"), role: "dateText", width: 90, muted: true },
                    { title: qsTr("Name"), role: "name", width: 0 },
                    { title: qsTr("Category"), role: "category", width: 220, muted: true },
                    { title: qsTr("Amount"), role: "amountText", width: 120, align: "right", bold: true, toneRole: "tone" },
                    { title: qsTr("Balance after"), role: "balanceText", width: 120, align: "right", muted: true }
                ]
            }
            PillButton {
                visible: controller.operations.length > root.rowLimit
                text: qsTr("Show %1 more").arg(Math.min(root.rowStep, controller.operations.length - root.rowLimit))
                variant: "neutral"
                fontSize: 13
                onClicked: root.rowLimit += root.rowStep
            }
        }
    }
}
