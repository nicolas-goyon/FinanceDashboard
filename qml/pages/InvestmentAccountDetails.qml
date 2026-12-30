pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Account Details of an investment account ─────────────────────────────────
// "What is it worth, and what did it gain?" The value of the lines against the
// money invested, the lines held, their weight, the performance of each month
// and the last buys and sells. The figures are those of Investments › Overview
// for this account alone (InvestmentOverviewController). An account with no
// line shows its valuations (SavingsAccountDetails).
ColumnLayout {
    id: root

    property int accountId: -1

    spacing: 16

    InvestmentOverviewController {
        id: controller
        accountId: root.accountId
        onChanged: root.fill()
    }
    // The online prices of the linked assets, as on the Investments pages.
    OnlineHistoryController {
        id: onlineHistory
        onUpdated: controller.reload()
    }

    readonly property var performance: controller.monthlyRows.length > 0 ? controller.monthlyRows[0] : null

    function fill() {
        const layer = controller.layers[0]
        chart.fill(controller.timestamps(), layer ? layer.upper : [], controller.investedValues(), [], controller.comparedPoints())
        shares.setSlices(controller.holdings.map((line) => ({ label: line.name, value: line.value })))
    }
    Component.onCompleted: {
        root.fill()
        onlineHistory.refresh()
    }

    Loader {
        Layout.fillWidth: true
        active: !controller.hasAssets
        visible: active
        sourceComponent: SavingsAccountDetails {
            accountId: root.accountId
            lineColor: Theme.groupInvestments
            emptyText: qsTr("No line in this account yet: add its buys in Investments → My positions.")
        }
    }

    Text {
        visible: controller.hasAssets
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: controller.stalePrices > 0
            ? qsTr("Prices of %1 · older than a week: %2").arg(controller.priceDateText).arg(controller.stalePrices)
            : qsTr("Prices of %1").arg(controller.priceDateText)
        font.pixelSize: 13
        color: controller.stalePrices > 0 ? Theme.yellow : Theme.overlay0
    }

    KpiGrid {
        objectName: "investmentDetailsKpis"
        visible: controller.hasAssets
        Layout.fillWidth: true
        maxColumns: 5
        kpis: controller.kpis
    }

    PaidInChart {
        id: chart
        visible: controller.hasAssets
        Layout.fillWidth: true
        title: qsTr("Value and money invested (%1)").arg(controller.currencySymbol)
        paidInLabel: qsTr("Money invested")
        lineColor: Theme.groupInvestments
        currencySymbol: controller.currencySymbol
        minTimeMs: controller.minTimeMs
        maxTimeMs: controller.maxTimeMs
        valueMin: controller.valueMin
        valueMax: controller.valueMax
        months: controller.months
        onMonthsPicked: (months) => controller.months = months
        comparedText: controller.comparedText
        compare: controller.compare
        onCompareToggled: controller.compare = !controller.compare
    }

    ChartCard {
        visible: controller.hasAssets
        Layout.fillWidth: true
        implicitHeight: holdingsCol.implicitHeight + 50
        title: qsTr("Lines held (%1)").arg(controller.holdings.length)

        ColumnLayout {
            id: holdingsCol
            anchors { left: parent.left; right: parent.right; top: parent.top }

            EmptyState {
                visible: controller.holdings.length === 0
                message: qsTr("Every line of this account is sold.")
            }
            DataTable {
                objectName: "investmentHoldings"
                visible: controller.holdings.length > 0
                Layout.fillWidth: true
                rows: controller.holdings.slice().sort((a, b) => b.value - a.value)
                columns: [
                    { title: qsTr("Line"), role: "name", width: 0, bold: true },
                    { title: qsTr("Category"), role: "category", width: 120, muted: true },
                    { title: qsTr("Units"), role: "quantityText", width: 90, align: "right" },
                    { title: qsTr("Last price"), role: "priceText", width: 110, align: "right" },
                    { title: qsTr("Value"), role: "valueText", width: 120, align: "right", bold: true },
                    { title: qsTr("Gain"), role: "gainText", width: 120, align: "right", toneRole: "tone",
                      info: qsTr("What you would gain or lose if you sold the line at the last known price."),
                      method: qsTr("value of the line − cost of the units held, with the buying fees.") },
                    { title: qsTr("Gain in %"), role: "gainPercentText", width: 80, align: "right", toneRole: "tone" },
                    { title: qsTr("Share"), role: "shareText", width: 60, align: "right", muted: true }
                ]
            }
        }
    }

    GridLayout {
        visible: controller.hasAssets
        Layout.fillWidth: true
        columns: width > 900 ? 2 : 1
        columnSpacing: 16
        rowSpacing: 16

        ChartCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 300
            title: root.performance !== null
                ? qsTr("Performance of each month: %1 over 12 months").arg(root.performance.yearText)
                : qsTr("Performance of each month")
            info: qsTr("How each month went, whatever the money that you added or took out. The total chains the 12 months.")
            method: qsTr("gain of the month ÷ (value at its start + new money of the month, when it is above 0).")

            HistoryBarChart {
                id: performanceChart
                anchors.fill: parent
                labels: controller.monthLabels
                firstLabel: qsTr("Performance")
                firstValues: root.performance !== null ? root.performance.values : []
                firstColor: Theme.groupInvestments
                signedValues: true
                decimals: 1
                suffix: " %"
                axisLabelFormat: "%.1f"
                axisLabelDelegate: null
            }
        }
        ChartCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 300
            title: qsTr("Share of each line")

            DonutChart {
                id: shares
                anchors.fill: parent
                suffix: " " + controller.currencySymbol
            }
        }
    }

    ChartCard {
        visible: controller.trades.length > 0
        Layout.fillWidth: true
        implicitHeight: tradeTable.implicitHeight + 50
        title: qsTr("Last buys and sells")

        DataTable {
            id: tradeTable
            anchors { left: parent.left; right: parent.right; top: parent.top }
            rows: controller.trades
            columns: [
                { title: qsTr("Date"), role: "dateText", width: 90, muted: true },
                { title: qsTr("Operation"), role: "kindText", width: 90 },
                { title: qsTr("Line"), role: "name", width: 0, bold: true },
                { title: qsTr("Units"), role: "quantityText", width: 100, align: "right" },
                { title: qsTr("Amount"), role: "amountText", width: 120, align: "right", bold: true }
            ]
        }
    }
}
