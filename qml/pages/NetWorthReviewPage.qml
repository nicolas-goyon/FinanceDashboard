pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Home → Look back ─────────────────────────────────────────────────────────
// A period of all the accounts of the net worth in review
// (NetWorthReviewController, calc/NetWorthReview.h): how much the net worth
// changed, what comes from the money added and what comes from the gains, over
// time and for each account. Read only, no network. The comparison of the
// investments with the market is on Investments → Look back.
Item {
    id: page

    // A click on the line of an account. group: 0 savings, 1 investments.
    signal accountRequested(int accountId, int group)

    readonly property bool narrow: scroll.availableWidth < 720

    NetWorthReviewController {
        id: controller
        onChanged: page.fill()
    }

    function fill() {
        withoutGainsLine.clear()
        valueLine.clear()
        for (const point of controller.points()) {
            withoutGainsLine.append(point.time, point.withoutGains)
            valueLine.append(point.time, point.value)
        }
    }

    Component.onCompleted: page.fill()

    component ReviewPoint: HoverPoint {
        suffix: " €"
        dateFormat: "d MMM yyyy"
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: scroll.availableWidth - 40
            spacing: 18

            PageHeader {
                group: qsTr("All your accounts")
                title: qsTr("Look back")
            }

            EmptyState {
                visible: !controller.hasData
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No account of your net worth has data yet. Add accounts in Accounts → Manage Accounts.")
            }
            RateNote {
                Layout.fillWidth: true
                note: controller.rateNote
            }

            LookBackPeriodBar {
                visible: controller.hasData
                Layout.fillWidth: true
                periodOptions: controller.periodOptions
                period: controller.period
                ownPeriod: controller.ownPeriod
                startText: controller.startText
                endText: controller.endText
                onPeriodPicked: (value) => controller.period = value
                onStartEdited: (text) => controller.startText = text
                onEndEdited: (text) => controller.endText = text
            }
            Text {
                objectName: "reviewError"
                visible: controller.errorText.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: controller.errorText
                font.pixelSize: 15
                color: Theme.yellow
            }

            // ── What happened ────────────────────────────────────────────────
            ColumnLayout {
                visible: controller.hasResult
                Layout.fillWidth: true
                spacing: 8
                Text {
                    objectName: "reviewPeriod"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: controller.periodText
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
                Text {
                    objectName: "reviewHeadline"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: controller.headline
                    font.pixelSize: page.narrow ? 24 : 30
                    font.bold: true
                    font.family: Theme.displayFamily
                    color: Theme.text
                }
                Text {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 860
                    wrapMode: Text.WordWrap
                    text: controller.summary
                    font.pixelSize: 16
                    lineHeight: 1.25
                    color: Theme.subtext0
                }
                Text {
                    objectName: "reviewCompared"
                    visible: controller.comparedText.length > 0
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: controller.comparedText
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
            }

            KpiGrid {
                visible: controller.hasResult
                Layout.fillWidth: true
                maxColumns: 5
                kpis: controller.kpis
            }

            ChartCard {
                visible: controller.hasResult
                Layout.fillWidth: true
                implicitHeight: 380
                title: qsTr("Your net worth over the period (€)")
                info: qsTr("The space between the two lines is what your accounts earned since the start. Below the grey line, they lost money.")
                method: qsTr("without the gains: the net worth at the start + the money added up to each date. The axis does not start at 0.")

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 4

                    ChartLegend {
                        entries: [
                            { label: qsTr("Net worth"), color: Theme.blue },
                            { label: qsTr("Without the gains"), color: Theme.overlay0 }
                        ]
                    }
                    GraphsView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        theme: ChartTheme {}

                        axisX: DateTimeAxis {
                            gridVisible: false
                            subGridVisible: false
                            min: new Date(controller.minTimeMs)
                            max: new Date(controller.maxTimeMs)
                            labelFormat: "yyyy-MM-dd"
                            labelDelegate: Component {
                                DateAxisLabel {
                                    // Under 3 months the axis shows the days.
                                    displayFormat: controller.maxTimeMs - controller.minTimeMs < 90 * 86400000 ? "d MMM" : "MMM yy"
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

                        // Filled by page.fill(). The net worth is the last line:
                        // it stays above the other one.
                        LineSeries {
                            id: withoutGainsLine
                            name: qsTr("Without the gains")
                            color: Theme.overlay0
                            width: 1.5
                            pointDelegate: Component { ReviewPoint { seriesName: qsTr("Without the gains") } }
                        }
                        LineSeries {
                            id: valueLine
                            name: qsTr("Net worth")
                            color: Theme.blue
                            width: 3
                            pointDelegate: Component { ReviewPoint { seriesName: qsTr("Net worth") } }
                        }
                    }
                }
            }

            ChartCard {
                // One bar is already in the figures above.
                visible: controller.hasResult && controller.stepLabels.length > 1 && !stepChart.empty
                Layout.fillWidth: true
                implicitHeight: 300
                title: controller.stepsAreMonths ? qsTr("Month by month") : qsTr("Year by year")
                info: qsTr("The money that you added, and what your accounts earned or lost.")
                method: qsTr("money added + gains and losses = change of the net worth.")

                HistoryBarChart {
                    id: stepChart
                    objectName: "stepChart"
                    anchors.fill: parent
                    labels: controller.stepLabels
                    firstLabel: qsTr("Money added")
                    firstValues: controller.stepAdded
                    firstColor: Theme.groupSavings
                    secondLabel: qsTr("Gains and losses")
                    secondValues: controller.stepGains
                    secondColor: Theme.groupInvestments
                    signedValues: true
                }
            }

            ChartCard {
                visible: controller.hasResult
                Layout.fillWidth: true
                implicitHeight: accountTable.implicitHeight + 60
                title: qsTr("Account by account")
                info: qsTr("What each account had at the start, what you added, what it earned and what it had at the end. Click an account to open it.")
                method: qsTr("start + money added + gains = end.")

                DataTable {
                    id: accountTable
                    objectName: "accountTable"
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    rows: controller.accountRows
                    boldRole: "bold"
                    clickable: true
                    onRowClicked: (index, row) => {
                        if (row.accountId >= 0)
                            page.accountRequested(row.accountId, row.group)
                    }
                    columns: [
                        { title: qsTr("Account"), role: "name", width: 0 },
                        { title: qsTr("At the start"), role: "startText", width: 120, align: "right", muted: true,
                          info: qsTr("The value on the evening before the period."),
                          method: qsTr("when the data of the account begins in the period: the money that it already had.") },
                        { title: qsTr("Money added"), role: "addedText", width: 120, align: "right",
                          info: qsTr("The deposits less the withdrawals of a savings account, the buys less the sells of an investment account.") },
                        { title: qsTr("Gains"), role: "gainsText", width: 120, align: "right", toneRole: "gainsTone" },
                        { title: qsTr("Return"), role: "returnText", width: 116, align: "right", toneRole: "gainsTone",
                          info: qsTr("The gains over the whole period, not a year."),
                          method: qsTr("gains ÷ (value at the start + money added).") },
                        { title: qsTr("At the end"), role: "endText", width: 120, align: "right" }
                    ]
                    fillMinimum: 170
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
