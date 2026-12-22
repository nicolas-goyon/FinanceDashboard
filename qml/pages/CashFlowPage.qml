pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Cash Flow — PROJECT.md page 2 (Orbite layout, v0.3.3) ─────────────────────
// A month chooser and the KPIs of the month (balance, income, spending,
// 3-month average, savings rate) · income vs spending bars with the rolling
// 3-month average on the same chart · spending by category of the month as
// horizontal bars · each category month by month as a heat map (each cell
// against the average of its category) · biggest expenses of the month · the
// money flow (Sankey) of the month. From the rows of the accounts of the net
// worth, without the internal transfers (#210): CashFlowController reads them
// again each time the page is shown.

Item {
    id: page

    // "See the transactions": Main.qml opens View & Edit Transactions.
    signal transactionsRequested()
    // The categories page, and a new account of the kind "current".
    signal categoriesRequested()
    signal newAccountRequested(string kind)

    CashFlowController { id: controller }

    // The label of the selected month, or "" when the index is outside the list (#69).
    readonly property string selectedMonthLabel:
        controller.selectedMonth >= 0 && controller.selectedMonth < controller.monthLabels.length
            ? controller.monthLabels[controller.selectedMonth] : ""

    // The figures of the selected month.
    readonly property real monthIncome: page.valueAt(controller.incomeValues, controller.selectedMonth)
    readonly property real monthSpending: page.valueAt(controller.expenseValues, controller.selectedMonth)
    readonly property real monthBalance: page.monthIncome - page.monthSpending
    // The rolling average starts at the 3rd month (CashFlowCalc::kRollingWindow).
    property var rolling: []
    readonly property int rollingOffset: controller.monthLabels.length - page.rolling.length
    readonly property real monthAverage: page.valueAt(page.rolling, controller.selectedMonth - page.rollingOffset)

    function valueAt(list, index) {
        return index >= 0 && index < list.length ? Number(list[index]) : 0
    }
    function money(value, signed) {
        const text = Number(Math.abs(value)).toLocaleString(Qt.locale(), "f", 0) + " €"
        if (!signed)
            return text
        return (value < 0 ? "−" : "+") + text
    }

    // The slices of the month, the biggest first; the total of the month.
    readonly property var monthCategories: controller.monthSlices.slice().sort((a, b) => b.value - a.value)
    readonly property real monthCategoriesTotal: page.monthCategories.reduce((sum, s) => sum + s.value, 0)

    // The heat map: [{ name, color, values, average }] from the stacked
    // categories of the controller (the 5 with the most spending, then Other).
    property var heatRows: []

    // Fills the charts that are not bound to a property. Also after a reload.
    function fill() {
        monthAxis.categories = controller.monthLabels
        incomeSet.values = controller.incomeValues
        expenseSet.values = controller.expenseValues
        page.rolling = controller.rollingValues()
        rollingLine.clear()
        // A BarCategoryAxis puts bar i at x = i + 0.5 (QtGraphsExamples,
        // barchart/mixedline).
        for (var i = 0; i < page.rolling.length; i++)
            rollingLine.append(page.rollingOffset + i + 0.5, page.rolling[i])
        var rows = []
        for (var k = 0; k < controller.categories.length; k++) {
            var values = controller.categoryValues(k)
            var sum = 0
            for (var m = 0; m < values.length; m++)
                sum += Number(values[m])
            rows.push({ name: controller.categories[k].name, color: controller.categories[k].color,
                        values: values, average: values.length > 0 ? sum / values.length : 0 })
        }
        page.heatRows = rows
    }

    Component.onCompleted: page.fill()
    // The page stays loaded in the StackLayout: read the data again each time
    // it is shown.
    // A new or changed account (the "＋ … account" buttons): read the data again,
    // so that the new account shows at once.
    Connections {
        target: AccountController
        function onAccountsChanged() {
            if (page.visible) {
                controller.reload()
                page.fill()
            }
        }
    }
    onVisibleChanged: {
        if (visible) {
            controller.reload()
            page.fill()
        }
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 24; y: 16
            width: scroll.availableWidth - 48
            spacing: 20

            // ── The month, and the transactions ───────────────────────────────
            Flow {
                Layout.fillWidth: true
                spacing: 10

                // ‹ month ›
                PeriodStepper {
                    objectName: "monthStepper"
                    text: page.selectedMonthLabel
                    canGoBack: controller.selectedMonth > 0
                    canGoForward: controller.selectedMonth < controller.monthLabels.length - 1
                    onPreviousClicked: controller.selectedMonth = controller.selectedMonth - 1
                    onNextClicked: controller.selectedMonth = controller.selectedMonth + 1
                }
                Rectangle {
                    width: transfersNote.implicitWidth + 24
                    height: 36
                    radius: 18
                    color: "transparent"
                    border.color: Theme.surface0
                    Text {
                        id: transfersNote
                        anchors.centerIn: parent
                        text: qsTr("Internal transfers excluded")
                        font.pixelSize: 13
                        color: Theme.overlay0
                    }
                }
                PillButton {
                    height: 36
                    text: qsTr("See the transactions")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.transactionsRequested()
                }
                PillButton {
                    objectName: "cashFlowCategories"
                    height: 36
                    text: qsTr("Categories")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.categoriesRequested()
                }
                PillButton {
                    objectName: "newCurrentAccount"
                    height: 36
                    text: qsTr("+ Current account")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.newAccountRequested("current")
                }
            }

            EmptyState {
                visible: !controller.hasData
                message: qsTr("No transaction in the accounts of your net worth yet. Import a statement in "
                    + "Transactions → Import Transactions.")
            }

            // ── KPIs of the month ─────────────────────────────────────────────
            GridLayout {
                Layout.fillWidth: true
                columns: Math.max(1, Math.min(5, Math.floor((width + columnSpacing) / (170 + columnSpacing))))
                columnSpacing: 12
                rowSpacing: 12

                KpiCard {
                    objectName: "monthBalance"
                    Layout.fillWidth: true
                    label: qsTr("Balance of the month")
                    info: qsTr("What is left of the income of the month after the expenses. Below 0, you spent more than you received.")
                    method: qsTr("income − expenses of the month.")
                    value: page.money(page.monthBalance, true)
                    sub: page.selectedMonthLabel
                    valueColor: page.monthBalance >= 0 ? Theme.green : Theme.red
                }
                KpiCard {
                    Layout.fillWidth: true
                    label: qsTr("Income")
                    info: qsTr("The money that came into the accounts of your net worth during the month. A refund counts as income.")
                    method: qsTr("the sum of the credits, without the internal transfers.")
                    value: page.money(page.monthIncome, false)
                    sub: page.selectedMonthLabel
                }
                KpiCard {
                    Layout.fillWidth: true
                    label: qsTr("Expenses")
                    info: qsTr("The money that went out of the accounts of your net worth during the month.")
                    method: qsTr("the sum of the debits, without the internal transfers.")
                    value: page.money(page.monthSpending, false)
                    sub: page.selectedMonthLabel
                }
                KpiCard {
                    Layout.fillWidth: true
                    label: qsTr("3-month average")
                    info: qsTr("Your usual spending in a month, with the ups and downs smoothed. For the current month it is too low until the month ends.")
                    method: qsTr("the average of the expenses of this month and of the two months before it.")
                    value: page.monthAverage > 0 ? page.money(page.monthAverage, false) : "—"
                    sub: qsTr("spending a month")
                }
                KpiCard {
                    Layout.fillWidth: true
                    label: qsTr("Savings rate")
                    info: qsTr("The part of the income of the month that you did not spend.")
                    method: qsTr("(income − expenses) ÷ income of the month.")
                    value: page.monthIncome > 0
                        ? Number(page.monthBalance / page.monthIncome * 100).toLocaleString(Qt.locale(), "f", 1) + " %"
                        : "—"
                    sub: qsTr("of the income of the month")
                    valueColor: page.monthBalance >= 0 ? Theme.text : Theme.red
                }
            }

            // ── Income vs spending, and spending by category ─────────────────
            GridLayout {
                id: chartsRow
                Layout.fillWidth: true
                columns: width >= 1000 ? 2 : 1
                columnSpacing: 16
                rowSpacing: 16

                ChartCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    implicitHeight: 360
                    title: qsTr("Income and expenses per month (€)")

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 4

                        // The legend: income, spending, 3-month average.
                        Row {
                            spacing: 16
                            Repeater {
                                model: [
                                    { label: qsTr("Income"), color: Theme.green },
                                    { label: qsTr("Expenses"), color: Theme.red },
                                    { label: qsTr("3-month avg"), color: Theme.blue }
                                ]
                                delegate: Row {
                                    required property var modelData
                                    spacing: 6
                                    Rectangle {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 10; height: 10; radius: 3
                                        color: parent.modelData.color
                                    }
                                    Text { text: parent.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
                                }
                            }
                        }

                        GraphsView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            theme: ChartTheme {}

                            axisX: BarCategoryAxis { id: monthAxis; gridVisible: false; subGridVisible: false }
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: 0
                                max: controller.barsMax
                                labelFormat: "%.0f"
                                labelDelegate: Component { MoneyAxisLabel {} }
                            }

                            BarSeries {
                                barDelegate: Component { HoverBar {} }
                                // Filled by page.fill().
                                BarSet {
                                    id: incomeSet
                                    label: qsTr("Income")
                                    color: Theme.green
                                }
                                BarSet {
                                    id: expenseSet
                                    label: qsTr("Expenses")
                                    color: Theme.red
                                }
                            }

                            // The rolling 3-month average of the spending, on
                            // the same axes (filled by page.fill()).
                            LineSeries {
                                id: rollingLine
                                name: qsTr("3-month avg")
                                color: Theme.blue
                                width: 2
                                pointDelegate: Component {
                                    HoverPoint {
                                        seriesName: qsTr("3-month avg")
                                        pointColor: Theme.blue
                                    }
                                }
                            }
                        }
                    }
                }

                // Each category of the month as a bar, the biggest first.
                ChartCard {
                    objectName: "monthCategories"
                    Layout.fillWidth: chartsRow.columns === 1
                    Layout.preferredWidth: chartsRow.columns === 2 ? 400 : -1
                    Layout.fillHeight: true
                    implicitHeight: Math.max(360, categoryList.implicitHeight + 80)
                    title: qsTr("Spending by category — %1").arg(page.selectedMonthLabel)
                    info: qsTr("Where the money of the month went.")
                    method: qsTr("share = spending of the category ÷ all the spending of the month.")

                    ColumnLayout {
                        id: categoryList
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 0

                        Text {
                            Layout.bottomMargin: 8
                            text: page.money(page.monthCategoriesTotal, false)
                            font.pixelSize: 28
                            font.bold: true
                            font.family: Theme.displayFamily
                            color: Theme.text
                        }
                        Text {
                            visible: page.monthCategories.length === 0
                            text: qsTr("No spending this month.")
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }
                        Repeater {
                            model: page.monthCategories
                            delegate: RowLayout {
                                id: categoryRow
                                required property var modelData
                                readonly property real share: page.monthCategoriesTotal > 0
                                    ? categoryRow.modelData.value / page.monthCategoriesTotal : 0
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                spacing: 10

                                Rectangle { width: 9; height: 9; radius: 3; color: Theme.adapt(categoryRow.modelData.color) }
                                Text {
                                    Layout.preferredWidth: 110
                                    text: categoryRow.modelData.label
                                    elide: Text.ElideRight
                                    font.pixelSize: 13
                                    color: Theme.text
                                }
                                Item {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 8
                                    Rectangle {
                                        width: Math.max(3, parent.width * categoryRow.share)
                                        height: parent.height
                                        radius: 4
                                        color: Theme.adapt(categoryRow.modelData.color)
                                    }
                                }
                                Text {
                                    Layout.preferredWidth: 72
                                    horizontalAlignment: Text.AlignRight
                                    text: page.money(categoryRow.modelData.value, false)
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: Theme.text
                                }
                                Text {
                                    Layout.preferredWidth: 40
                                    horizontalAlignment: Text.AlignRight
                                    text: Math.round(categoryRow.share * 100) + " %"
                                    font.pixelSize: 12
                                    color: Theme.overlay0
                                }
                            }
                        }
                    }
                }
            }

            // ── Categories month by month, and the biggest expenses ───────────
            GridLayout {
                id: detailRow
                Layout.fillWidth: true
                columns: width >= 1000 ? 2 : 1
                columnSpacing: 16
                rowSpacing: 16

                // A heat map: one row for each category, one cell for each
                // month. Blue below the average of the category, red above.
                ChartCard {
                    objectName: "categoryHeatMap"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    implicitHeight: heatColumn.implicitHeight + 70
                    title: qsTr("Categories month by month (€)")

                    ColumnLayout {
                        id: heatColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 3

                        readonly property real nameWidth: 110
                        readonly property real cellWidth: controller.monthLabels.length > 0
                            ? (width - nameWidth - 6) / controller.monthLabels.length : 0

                        // Month names.
                        Row {
                            Layout.leftMargin: heatColumn.nameWidth + 6
                            Repeater {
                                model: controller.monthLabels
                                delegate: Text {
                                    required property string modelData
                                    required property int index
                                    width: heatColumn.cellWidth
                                    horizontalAlignment: Text.AlignHCenter
                                    text: modelData.split(" ")[0]
                                    elide: Text.ElideRight
                                    font.pixelSize: 11
                                    font.bold: index === controller.selectedMonth
                                    color: index === controller.selectedMonth ? Theme.text : Theme.overlay0
                                }
                            }
                        }
                        Repeater {
                            model: page.heatRows
                            delegate: Row {
                                id: heatRow
                                required property var modelData
                                spacing: 6
                                Row {
                                    width: heatColumn.nameWidth
                                    spacing: 6
                                    Rectangle {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 9; height: 9; radius: 3
                                        color: Theme.adapt(heatRow.modelData.color)
                                    }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: heatColumn.nameWidth - 15
                                        text: heatRow.modelData.name
                                        elide: Text.ElideRight
                                        font.pixelSize: 13
                                        color: Theme.text
                                    }
                                }
                                Row {
                                    Repeater {
                                        model: heatRow.modelData.values
                                        delegate: Rectangle {
                                            id: cell
                                            required property var modelData
                                            required property int index
                                            readonly property real ratio: heatRow.modelData.average > 0
                                                ? Number(cell.modelData) / heatRow.modelData.average - 1 : 0
                                            width: heatColumn.cellWidth
                                            height: 26
                                            color: cell.ratio > 0
                                                ? Qt.rgba(Theme.red.r, Theme.red.g, Theme.red.b, Math.min(0.55, cell.ratio * 0.6))
                                                : Qt.rgba(Theme.blue.r, Theme.blue.g, Theme.blue.b, Math.min(0.45, -cell.ratio * 0.6))
                                            border.width: cell.index === controller.selectedMonth ? 1.5 : 0
                                            border.color: Theme.text
                                            Text {
                                                anchors.centerIn: parent
                                                width: parent.width - 4
                                                horizontalAlignment: Text.AlignHCenter
                                                text: Math.round(Number(cell.modelData)).toLocaleString(Qt.locale(), "f", 0)
                                                fontSizeMode: Text.HorizontalFit
                                                minimumPixelSize: 8
                                                font.pixelSize: 11
                                                color: Theme.text
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            wrapMode: Text.WordWrap
                            text: qsTr("Each cell against the 12-month average of its category: red above, blue below.")
                            font.pixelSize: 11
                            color: Theme.overlay0
                        }
                    }
                }

                ChartCard {
                    Layout.fillWidth: detailRow.columns === 1
                    Layout.preferredWidth: detailRow.columns === 2 ? 400 : -1
                    Layout.fillHeight: true
                    implicitHeight: Math.max(300, biggestColumn.implicitHeight + 70)
                    title: qsTr("Biggest expenses — %1").arg(page.selectedMonthLabel)

                    ColumnLayout {
                        id: biggestColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 0

                        Repeater {
                            model: controller.biggestRows
                            delegate: TableRow {
                                id: expenseRow
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredHeight: 40
                                striped: false

                                Rectangle {
                                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                                    height: 1
                                    color: Theme.surface0
                                }
                                RowLayout {
                                    anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                                    spacing: 10

                                    Text {
                                        Layout.preferredWidth: 46
                                        text: (expenseRow.modelData.date || "").substring(0, 5)
                                        font.pixelSize: 12
                                        color: Theme.overlay0
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 0
                                        Text {
                                            Layout.fillWidth: true
                                            text: expenseRow.modelData.label
                                            elide: Text.ElideRight
                                            font.pixelSize: 13
                                            color: Theme.text
                                        }
                                        Row {
                                            spacing: 5
                                            Rectangle {
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: 7; height: 7; radius: 2
                                                color: Theme.adapt(expenseRow.modelData.color)
                                            }
                                            Text {
                                                text: expenseRow.modelData.category
                                                font.pixelSize: 11
                                                color: Theme.overlay0
                                            }
                                        }
                                    }
                                    Text {
                                        text: "−" + expenseRow.modelData.amount
                                        font.pixelSize: 14
                                        font.bold: true
                                        color: Theme.red
                                    }
                                }
                            }
                        }
                        Text {
                            visible: controller.biggestRows.length === 0
                            text: qsTr("No spending this month.")
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }
                    }
                }
            }

            // ── Money flow (Sankey) for the selected month ────────────────────
            ChartCard {
                Layout.fillWidth: true
                implicitHeight: 420
                title: qsTr("Money flow — %1 (income → budget → spending & savings)").arg(page.selectedMonthLabel)
                info: qsTr("Where the income of the month goes. Income that you did not spend goes to Savings. Spending above the income comes in as Overspend.")
                method: qsTr("Savings = income − expenses of the month.")

                MoneyFlow {
                    id: moneyFlow
                    anchors.fill: parent
                    centreName: qsTr("Monthly budget")
                    inputs: controller.flowInputs
                    outputs: controller.flowOutputs
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
