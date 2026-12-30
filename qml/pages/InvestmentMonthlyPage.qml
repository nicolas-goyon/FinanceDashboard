pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Investments → Monthly Performance ───────────────────────────────────────
// The performance of each month in %: the change of the value that is not
// new money, against the money at work (InvestmentCalc::performancePercent),
// for an account, a category of assets and a period
// (InvestmentAnalysisController). One floating bar a month (WaterfallChart): it
// starts at the performance reached the month before. Read only.
Item {
    id: page

    signal closeRequested()

    InvestmentAnalysisController { id: analysis }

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
                group: qsTr("Performance")
                title: qsTr("Monthly Performance")
                onBackClicked: page.closeRequested()
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The performance of a month is the change of the value that is not new money, against "
                    + "the money at work (the value at the start of the month plus the new money of the month).")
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
                kpis: analysis.monthlyKpis
            }

            ChartCard {
                visible: analysis.hasAssets
                Layout.fillWidth: true
                implicitHeight: 340
                title: qsTr("Cumulative performance, month by month (%)")
                info: qsTr("How your investments did month after month, without the new money. The last bar ends at the performance of the period.")
                method: qsTr("each bar starts at the level of the month before and applies the performance of the month: green up, red down.")

                WaterfallChart {
                    anchors.fill: parent
                    labels: analysis.monthLabels
                    values: analysis.monthlyPerformance
                    comparedValues: analysis.comparedPerformance
                    comparedLabel: analysis.comparedText
                    compounded: true
                    suffix: " %"
                    decimals: 1
                    axisLabelFormat: "%.0f %%"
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
                    rows: analysis.monthlyRows
                    columns: [
                        { title: qsTr("Month"), role: "monthText", width: 0 },
                        { title: qsTr("Start value"), role: "startText", width: 120, align: "right", muted: true },
                        { title: qsTr("New money"), role: "flowText", width: 140, align: "right", muted: true,
                          info: qsTr("The money that you added during the month. Below 0: money that you took out."),
                          method: qsTr("buys with their fees − sells after their fees.") },
                        { title: qsTr("End value"), role: "endText", width: 120, align: "right" },
                        { title: qsTr("Gain / Loss"), role: "gainText", width: 120, align: "right", toneRole: "tone",
                          info: qsTr("What the assets gained or lost during the month."),
                          method: qsTr("end value − start value − new money.") },
                        { title: qsTr("Performance"), role: "perfText", width: 125, align: "right", toneRole: "tone", bold: true,
                          info: qsTr("The gain of the month against the money at work."),
                          method: qsTr("gain ÷ (start value + new money, when it is above 0).") }
                    ].concat(analysis.comparedText.length === 0 ? [] : [
                        { title: analysis.comparedText, role: "comparedText", width: 170, align: "right", toneRole: "comparedTone",
                          info: qsTr("The performance of the same month in the period before.") }
                    ])
                    fillMinimum: 140
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
