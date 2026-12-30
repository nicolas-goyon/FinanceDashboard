pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Investments → Portfolio vs Deposits (P&L) ───────────────────────────────
// The value of the assets against the money invested, month by month, and the
// gain (value − money invested) over time, for an account, a category of
// assets and a period (InvestmentAnalysisController). Then the money of each
// month and the habits of the user (calc/InvestorProfile.h). Read only.
Item {
    id: page

    signal closeRequested()

    InvestmentAnalysisController {
        id: analysis
        onChanged: page.fill()
    }

    // The gain chart: the total gain (a line), or the gain of each month from the
    // level of the month before (floating bars).
    property bool monthlyGainMode: false

    // One label out of `flowLabelStep` under the bars of the months, counted
    // from the last month: about 60 px for "déc. 26".
    readonly property int flowLabelStep:
        Math.max(1, Math.ceil(analysis.flowMonths.length * 60 / Math.max(1, flowChart.plotArea.width)))
    readonly property var flowTitles: analysis.flowMonths.map(month => page.monthTitle(month))

    function flowLabelShown(month) {
        var index = analysis.flowMonths.indexOf(month)
        return index >= 0 && (analysis.flowMonths.length - 1 - index) % page.flowLabelStep === 0
    }

    // "2026-12-01" → "décembre 2026", in the language of the app.
    function monthTitle(month) {
        var parts = month.split("-")
        return Qt.locale().toString(new Date(Number(parts[0]), Number(parts[1]) - 1, 1), "MMMM yyyy")
    }

    function fill() {
        flowAxis.categories = analysis.flowMonths
        buySet.values = analysis.monthlyBuys
        // No sell in the period: no empty place next to each bar.
        if (analysis.hasSells && flowBars.count === 1)
            flowBars.append(sellSet)
        else if (!analysis.hasSells && flowBars.count === 2)
            flowBars.take(sellSet)
        sellSet.values = analysis.monthlySells
        earlierValue.fill(analysis.comparedPoints(), "value")
        earlierGain.fill(analysis.comparedPoints(), "gain")
        valueLine.clear()
        investedLine.clear()
        gainLine.clear()
        var t = analysis.timestamps()
        var v = analysis.portfolioValues()
        var d = analysis.investedValues()
        var g = analysis.gainValues()
        for (var i = 0; i < t.length; i++) {
            valueLine.append(t[i], ChartFill.areaValue(v[i]))
            investedLine.append(t[i], d[i])
            gainLine.append(t[i], g[i])
        }
    }

    Component.onCompleted: page.fill()

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                // No back arrow: the menu of the dock leads to the other pages of the section.
                group: qsTr("Portfolio")
                title: qsTr("Portfolio vs Deposits")
                onBackClicked: page.closeRequested()
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The value of the assets against the money that you put in (buys and fees, minus sells). "
                    + "The gap between the two lines is the gain.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            InvestmentFilterBar {
                Layout.fillWidth: true
                controller: analysis
            }

            EmptyState {
                visible: analysis.accountNames.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts "
                    + "→ Manage Accounts.")
            }
            EmptyState {
                visible: analysis.accountNames.length > 0 && !analysis.hasAssets
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No asset for these filters. Add the assets of the account on the Investments page.")
            }

            KpiGrid {
                visible: analysis.hasAssets
                Layout.fillWidth: true
                kpis: analysis.performanceKpis
            }

            ChartCard {
                visible: analysis.hasAssets
                Layout.fillWidth: true
                implicitHeight: 380
                title: qsTr("Value vs money invested (%1)").arg(analysis.currencySymbol)

                GraphsView {
                    anchors.fill: parent
                    theme: ChartTheme {}

                    axisX: DateTimeAxis {
                        gridVisible: false
                        subGridVisible: false
                        min: new Date(analysis.minTimeMs)
                        max: new Date(analysis.maxTimeMs)
                        labelFormat: "yyyy-MM-dd"
                        labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
                    }
                    axisY: ValueAxis {
                        subGridVisible: false
                        lineVisible: false
                        min: 0
                        max: analysis.valueMax
                        labelFormat: "%.0f"
                        labelDelegate: Component { MoneyAxisLabel {} }
                    }

                    // A soft fill under the value line, as in the finance apps (v0.3.3
                    // redesign). Drawn first, so the lines and their points stay above it.
                    AreaSeries {
                        color: Theme.blueArea
                        borderColor: Theme.blue
                        borderWidth: 0
                        upperSeries: valueLine
                    }
                    // Filled by page.fill().
                    LineSeries {
                        id: valueLine
                        name: qsTr("Value")
                        color: Theme.blue
                        width: 2.5
                        pointDelegate: Component {
                            HoverPoint { seriesName: qsTr("Value"); suffix: " " + analysis.currencySymbol }
                        }
                    }
                    LineSeries {
                        id: investedLine
                        name: qsTr("Money invested")
                        color: Theme.overlay0
                        width: 1.5
                        pointDelegate: Component {
                            HoverPoint { seriesName: qsTr("Money invested"); suffix: " " + analysis.currencySymbol }
                        }
                    }
                    ComparedLine {
                        id: earlierValue
                        label: analysis.comparedText
                        suffix: " " + analysis.currencySymbol
                    }
                }
            }

            ChartCard {
                visible: analysis.hasAssets
                Layout.fillWidth: true
                implicitHeight: 320
                title: page.monthlyGainMode ? qsTr("Gain / loss of each month (%1)").arg(analysis.currencySymbol)
                                            : qsTr("Gain / loss over time (%1)").arg(analysis.currencySymbol)
                info: page.monthlyGainMode
                      ? qsTr("What each month gained or lost. The last bar ends at the gain over the period.")
                      : qsTr("What you gained or lost since the first buy, at the end of each month.")
                method: page.monthlyGainMode
                        ? qsTr("change of the value in the month − new money of the month. Each bar starts at the level of the month before: green up, red down.")
                        : qsTr("value − money invested.")

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 4

                    ChipGroup {
                        objectName: "gainChartMode"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        model: [
                            { value: false, label: qsTr("Total gain") },
                            { value: true, label: qsTr("Month by month") }
                        ]
                        current: page.monthlyGainMode
                        onPicked: (value) => page.monthlyGainMode = value
                    }

                    GraphsView {
                        visible: !page.monthlyGainMode
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        theme: ChartTheme {}

                        axisX: DateTimeAxis {
                            gridVisible: false
                            subGridVisible: false
                            min: new Date(analysis.minTimeMs)
                            max: new Date(analysis.maxTimeMs)
                            labelFormat: "yyyy-MM-dd"
                            labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
                        }
                        axisY: ValueAxis {
                            subGridVisible: false
                            lineVisible: false
                            min: analysis.gainMin
                            max: analysis.gainMax
                            labelFormat: "%.0f"
                            labelDelegate: Component { MoneyAxisLabel {} }
                        }

                        LineSeries {
                            id: gainLine
                            name: qsTr("Gain / Loss")
                            color: Theme.green
                            width: 2
                            pointDelegate: Component {
                                HoverPoint { seriesName: qsTr("Gain / Loss"); suffix: " " + analysis.currencySymbol }
                            }
                        }
                        ComparedLine {
                            id: earlierGain
                            label: analysis.comparedText
                            suffix: " " + analysis.currencySymbol
                        }
                    }

                    WaterfallChart {
                        visible: page.monthlyGainMode
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        labels: analysis.monthLabels
                        values: analysis.monthlyGains
                        comparedValues: analysis.comparedMonthlyGains
                        comparedLabel: analysis.comparedText
                        suffix: " " + analysis.currencySymbol
                        totalLabel: qsTr("Since the start of the period")
                        axisLabelDelegate: Component { MoneyAxisLabel {} }
                    }
                }
            }

            ChartCard {
                objectName: "monthlyMoney"
                visible: analysis.hasAssets
                Layout.fillWidth: true
                implicitHeight: 300
                title: qsTr("Money invested each month (%1)").arg(analysis.currencySymbol)
                info: qsTr("The money of your buys in each month, and of your sells when there are any.")
                method: qsTr("buys with their fees; sells after their fees. A price update is not money.")

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 4

                    // The legend, when there are two bars a month.
                    Row {
                        visible: analysis.hasSells
                        spacing: 16
                        Repeater {
                            model: [
                                { label: qsTr("Buys"), color: Theme.blue },
                                { label: qsTr("Sells"), color: Theme.peach }
                            ]
                            delegate: Row {
                                id: legendItem
                                required property var modelData
                                spacing: 6
                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 10; height: 10; radius: 3
                                    color: legendItem.modelData.color
                                }
                                Text { text: legendItem.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
                            }
                        }
                    }

                    GraphsView {
                        id: flowChart
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        theme: ChartTheme {}

                        axisX: BarCategoryAxis {
                            id: flowAxis
                            gridVisible: false
                            subGridVisible: false
                            labelDelegate: Component {
                                DateAxisLabel {
                                    id: flowLabel
                                    displayFormat: "MMM yy"
                                    opacity: page.flowLabelShown(flowLabel.text) ? 1 : 0
                                }
                            }
                        }
                        axisY: ValueAxis {
                            subGridVisible: false
                            lineVisible: false
                            min: 0
                            max: analysis.flowMax
                            labelFormat: "%.0f"
                            labelDelegate: Component { MoneyAxisLabel {} }
                        }

                        // Filled by page.fill().
                        BarSeries {
                            id: flowBars
                            barDelegate: Component {
                                HoverBar { suffix: " " + analysis.currencySymbol; titles: page.flowTitles }
                            }
                            BarSet {
                                id: buySet
                                label: qsTr("Buys")
                                color: Theme.blue
                            }
                            BarSet {
                                id: sellSet
                                label: qsTr("Sells")
                                color: Theme.peach
                            }
                        }
                    }
                }
            }

            KpiGrid {
                objectName: "monthlyMoneyKpis"
                visible: analysis.hasAssets
                Layout.fillWidth: true
                kpis: analysis.flowKpis
            }

            ColumnLayout {
                visible: analysis.hasAssets
                Layout.fillWidth: true
                Layout.topMargin: 8
                spacing: 4

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Your investor style")
                    font.pixelSize: 20
                    font.bold: true
                    font.family: Theme.displayFamily
                    color: Theme.text
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("Your habits over the period, from your buys and sells. They are neither good nor bad: "
                        + "an ETF counts as one line, even when it holds hundreds of companies.")
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
            }

            KpiGrid {
                objectName: "investorStyle"
                visible: analysis.hasAssets
                Layout.fillWidth: true
                kpis: analysis.profileKpis
            }

            ChartCard {
                visible: analysis.hasAssets
                Layout.fillWidth: true
                implicitHeight: monthTable.implicitHeight + 50
                title: qsTr("Month by month")

                DataTable {
                    id: monthTable
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    rows: analysis.performanceRows
                    columns: [
                        { title: qsTr("Month"), role: "monthText", width: 0 },
                        { title: qsTr("Value"), role: "valueText", width: 120, align: "right", bold: true },
                        { title: qsTr("Change"), role: "changeText", width: 110, align: "right", muted: true,
                          info: qsTr("How much the value changed during the month, with the money that you added or took out."),
                          method: qsTr("value at the end of the month − value at the end of the month before.") },
                        { title: qsTr("Money invested"), role: "investedText", width: 130, align: "right",
                          info: qsTr("The money that you put in since the first buy and did not take back."),
                          method: qsTr("buys with their fees − sells after their fees.") },
                        { title: qsTr("Gain / Loss"), role: "gainText", width: 120, align: "right", toneRole: "tone",
                          info: qsTr("What you gained or lost since the first buy, not only during the month."),
                          method: qsTr("value − money invested. In %: gain ÷ money invested; no % when the sells gave back more than the buys cost.") },
                        { title: qsTr("Gain %"), role: "gainPctText", width: 80, align: "right", toneRole: "tone" }
                    ]
                    fillMinimum: 140
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
