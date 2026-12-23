pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Investments → Portfolio vs Deposits (P&L) ───────────────────────────────
// The value of the assets against the money invested, month by month, and the
// gain (value − money invested) over time, for an account, a category of
// assets and a period (InvestmentAnalysisController). Read only.
Item {
    id: page

    signal closeRequested()

    InvestmentAnalysisController {
        id: analysis
        months: 24
        onChanged: page.fill()
    }

    function fill() {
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
                // No back arrow: the tabs under the top bar lead to the other pages of the section.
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
                }
            }

            ChartCard {
                visible: analysis.hasAssets
                Layout.fillWidth: true
                implicitHeight: 260
                title: qsTr("Gain / loss over time (%1)").arg(analysis.currencySymbol)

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
                }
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
