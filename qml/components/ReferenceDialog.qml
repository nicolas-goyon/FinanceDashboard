pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── ReferenceDialog ──────────────────────────────────────────────────────────
// The dashboard of a reference of the Look back page (the index at the dates of
// the user, or the regular investor) against the user: key figures, the two
// values over time, the lead of the user, and what explains it. For the index,
// that is each year. For the regular investor, it is when the money went in.
// The list of the buys opens with a button. show(wayIndex) opens it.
FormDialog {
    id: root

    required property RetrospectiveController lookBack
    // The colours of the ways, as on the page: you, the index, the regular.
    required property var wayColors

    // In lookBack.ways: 1 the index, 2 the regular investor.
    property int wayIndex: 1
    property bool showSteps: false
    readonly property var way: root.lookBack.ways[root.wayIndex] ?? null
    readonly property bool isRegular: root.wayIndex === 2
    readonly property string wayName: root.way?.name ?? ""
    readonly property color wayColor: root.wayColors[root.wayIndex]
    readonly property string moneySuffix: " " + root.lookBack.currencySymbol
    readonly property var years: root.lookBack.yearRows.slice().reverse()
    readonly property bool wide: root.width >= 900

    // The limits of the charts, set by fill().
    property real valueTop: 1
    property real leadLow: 0
    property real leadHigh: 1
    property real investedTop: 1
    property real yearLow: 0
    property real yearHigh: 1

    function show(index) {
        root.wayIndex = index
        root.showSteps = false
        root.fill()
        root.open()
    }

    function fill() {
        for (const line of [yourLine, theirLine, investedLine, leadLine, zeroLine, yourMoneyLine, theirMoneyLine])
            line.clear()
        const role = root.isRegular ? "regular" : "index"
        let top = 0, low = 0, high = 0, money = 0
        const points = root.lookBack.points()
        for (const point of points) {
            const theirs = point[role]
            // Before the end, the regular investor did not put in the same money yet.
            const theirMoney = root.isRegular ? point.regularInvested : point.invested
            const lead = (point.you - point.invested) - (theirs - theirMoney)
            yourLine.append(point.time, point.you)
            theirLine.append(point.time, theirs)
            investedLine.append(point.time, point.invested)
            leadLine.append(point.time, lead)
            yourMoneyLine.append(point.time, point.invested)
            theirMoneyLine.append(point.time, point.regularInvested)
            top = Math.max(top, point.you, theirs, point.invested)
            low = Math.min(low, lead)
            high = Math.max(high, lead)
            money = Math.max(money, point.invested, point.regularInvested)
        }
        if (points.length > 0) {
            zeroLine.append(points[0].time, 0)
            zeroLine.append(points[points.length - 1].time, 0)
        }
        const margin = Math.max(1, (high - low) * 0.1)
        root.valueTop = Math.max(1, top * 1.1)
        root.leadLow = low < 0 ? low - margin : 0
        root.leadHigh = high > 0 ? high + margin : 0
        root.investedTop = Math.max(1, money * 1.1)

        let worst = 0, best = 0
        for (const year of root.lookBack.yearRows) {
            worst = Math.min(worst, year.yourPercent, year.indexPercent)
            best = Math.max(best, year.yourPercent, year.indexPercent)
        }
        const space = Math.max(1, (best - worst) * 0.1)
        root.yearLow = worst < 0 ? worst - space : 0
        root.yearHigh = best + space
    }

    preferredWidth: 1080
    dialogTitle: root.way ? qsTr("%1, against you").arg(root.wayName) : ""
    cancelVisible: false
    saveText: qsTr("Close")
    onSaveClicked: root.close()

    component MoneyPoint: HoverPoint {
        suffix: root.moneySuffix
        dateFormat: "d MMM yyyy"
    }

    component TimeAxis: DateTimeAxis {
        gridVisible: false
        subGridVisible: false
        min: new Date(root.lookBack.minTimeMs)
        max: new Date(root.lookBack.maxTimeMs)
        labelFormat: "yyyy-MM-dd HH:mm"
        labelDelegate: Component {
            DateAxisLabel {
                displayFormat: root.lookBack.maxTimeMs - root.lookBack.minTimeMs < 90 * 86400000 ? "d MMM" : "MMM yy"
            }
        }
    }

    // Fewer labels, so that they do not touch in half the width.
    component SmallTimeAxis: TimeAxis {
        tickInterval: 5
    }

    component MoneyAxis: ValueAxis {
        subGridVisible: false
        lineVisible: false
        labelFormat: "%.0f"
        labelDelegate: Component { MoneyAxisLabel {} }
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.way?.info ?? ""
        font.pixelSize: 14
        color: Theme.subtext0
    }

    KpiGrid {
        objectName: "referenceKpis"
        Layout.fillWidth: true
        maxColumns: 3
        minimumCardWidth: 210
        kpis: root.way?.kpis ?? []
    }

    ChartCard {
        Layout.fillWidth: true
        implicitHeight: 320
        title: qsTr("Value over time (%1)").arg(root.lookBack.currencySymbol)

        ColumnLayout {
            anchors.fill: parent
            spacing: 4
            ChartLegend {
                entries: [
                    { label: qsTr("You"), color: root.wayColors[0] },
                    { label: root.wayName, color: root.wayColor },
                    { label: qsTr("Your money invested"), color: Theme.overlay0 }
                ]
            }
            GraphsView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                theme: ChartTheme {}
                axisX: TimeAxis { tickInterval: root.wide ? 0 : 5 }
                axisY: MoneyAxis { min: 0; max: root.valueTop }
                LineSeries {
                    id: investedLine
                    color: Theme.overlay0
                    width: 1.5
                    pointDelegate: Component { MoneyPoint { seriesName: qsTr("Your money invested") } }
                }
                LineSeries {
                    id: theirLine
                    color: root.wayColor
                    width: 2
                    pointDelegate: Component { MoneyPoint { seriesName: root.wayName } }
                }
                LineSeries {
                    id: yourLine
                    color: root.wayColors[0]
                    width: 3
                    pointDelegate: Component { MoneyPoint { seriesName: qsTr("You") } }
                }
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: root.wide ? 2 : 1
        columnSpacing: 24
        rowSpacing: 14

        ChartCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 300
            title: qsTr("Your lead or your delay (%1)").arg(root.lookBack.currencySymbol)
            info: qsTr("Above zero, you had gained more than the other. Below zero, you had gained less.")
            method: qsTr("your gain − the gain of the other, on each date.")

            GraphsView {
                anchors.fill: parent
                theme: ChartTheme {}
                axisX: SmallTimeAxis {}
                axisY: MoneyAxis { min: root.leadLow; max: root.leadHigh }
                LineSeries {
                    id: zeroLine
                    color: Theme.overlay0
                    width: 1
                }
                LineSeries {
                    id: leadLine
                    color: root.wayColors[0]
                    width: 2.5
                    pointDelegate: Component { MoneyPoint { seriesName: qsTr("Your lead") } }
                }
            }
        }

        // When the money went in: the regular investor starts earlier or later.
        ChartCard {
            visible: root.isRegular
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 300
            title: qsTr("When the money went in (%1)").arg(root.lookBack.currencySymbol)
            info: qsTr("The same new money at the end, but not on the same dates. Money that goes in early works for longer.")
            method: qsTr("sum of the new money up to each date.")

            ColumnLayout {
                anchors.fill: parent
                spacing: 4
                ChartLegend {
                    entries: [
                        { label: qsTr("You"), color: root.wayColors[0] },
                        { label: root.wayName, color: root.wayColor }
                    ]
                }
                GraphsView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    theme: ChartTheme {}
                    axisX: SmallTimeAxis {}
                    axisY: MoneyAxis { min: 0; max: root.investedTop }
                    LineSeries {
                        id: theirMoneyLine
                        color: root.wayColor
                        width: 2
                        pointDelegate: Component { MoneyPoint { seriesName: root.wayName } }
                    }
                    LineSeries {
                        id: yourMoneyLine
                        color: root.wayColors[0]
                        width: 2.5
                        pointDelegate: Component { MoneyPoint { seriesName: qsTr("You") } }
                    }
                }
            }
        }

        // The same money on the same dates: the years show where the lines won.
        ChartCard {
            visible: !root.isRegular
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: 300
            title: qsTr("Result of each year")
            info: qsTr("What your lines and the index gave each year, with the same money on the same dates.")
            method: qsTr("gain of the year ÷ (value at the start + new money of the year).")

            ColumnLayout {
                anchors.fill: parent
                spacing: 4
                ChartLegend {
                    entries: [
                        { label: qsTr("You"), color: root.wayColors[0] },
                        { label: root.wayName, color: root.wayColor }
                    ]
                }
                GraphsView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    theme: ChartTheme {}
                    axisX: BarCategoryAxis {
                        gridVisible: false
                        subGridVisible: false
                        categories: root.years.map(row => row.year)
                    }
                    axisY: ValueAxis {
                        subGridVisible: false
                        lineVisible: false
                        min: root.yearLow
                        max: root.yearHigh
                        labelFormat: "%.0f %%"
                    }
                    BarSeries {
                        barDelegate: Component {
                            HoverBar { suffix: " %"; decimals: 1; titles: root.years.map(row => row.periodText) }
                        }
                        BarSet {
                            label: qsTr("You")
                            color: root.wayColors[0]
                            borderColor: "transparent"
                            values: root.years.map(row => row.yourPercent)
                        }
                        BarSet {
                            label: root.wayName
                            color: root.wayColor
                            borderColor: "transparent"
                            values: root.years.map(row => row.indexPercent)
                        }
                    }
                }
            }
        }
    }

    PillButton {
        objectName: "stepsButton"
        text: root.showSteps ? qsTr("Hide the list of the buys") : qsTr("See the list of the buys")
        variant: "neutral"
        fontSize: 14
        onClicked: root.showSteps = !root.showSteps
    }
    DataTable {
        objectName: "stepTable"
        visible: root.showSteps
        Layout.fillWidth: true
        rows: root.showSteps ? root.way?.stepRows ?? [] : []
        columns: [
            { title: qsTr("Date"), role: "dateText", width: 0 },
            { title: qsTr("Amount"), role: "amountText", width: 120, align: "right" },
            { title: qsTr("Price of the index"), role: "priceText", width: 140, align: "right", muted: true },
            { title: root.lookBack.ended ? qsTr("Worth at the end") : qsTr("Worth today"), role: "todayText", width: 130, align: "right" }
        ]
        fillMinimum: 100
    }
}
