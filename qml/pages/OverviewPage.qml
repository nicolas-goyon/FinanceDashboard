pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Overview (Net Worth) — PROJECT.md page 1 ──────────────────────────────────
// Orbite (v0.3.3): the net worth in big, its changes and the gains of the
// year, next to the stacked area by group of accounts; a card for each account;
// allocation donut, net change bars and the years side by side. From the accounts of the net worth (#206, #209):
// NetWorthController reads them again each time the page is shown.
//
// Note: axis labelFormat cannot render "€" (shows "?"), so units live in the
// card titles; tooltips (QML Text) keep the € symbol.

Item {
    id: page

    // A click on the card of an account opens its page. group: 0 savings,
    // 1 investments (NetWorthController.accountCards).
    signal accountRequested(int accountId, int group)

    NetWorthController { id: controller }

    // Stacked-area boundaries (outside GraphsView — never drawn as lines)
    LineSeries { id: savingsBound }
    LineSeries { id: tradingBound }

    // Per-layer OWN values for the hover tooltips (not cumulative)
    property var savingsOwn: []
    property var tradingOwn: []

    // Fills the series from the controller. Also after a reload: the series
    // are cleared first.
    function fill() {
        comparedLine.fill(controller.comparedPoints(), "value")
        savingsBound.clear()
        tradingBound.clear()
        hoverSavings.clear()
        hoverTrading.clear()
        var t  = controller.timestamps()
        var b2 = controller.savingsBound()
        var b3 = controller.investmentsBound()
        var own2 = [], own3 = []
        for (var i = 0; i < t.length; i++) {
            savingsBound.append(t[i], ChartFill.areaValue(b2[i]))
            tradingBound.append(t[i], b3[i])
            hoverSavings.append(t[i], b2[i])
            hoverTrading.append(t[i], b3[i])
            own2.push(b2[i])
            own3.push(b3[i] - b2[i])
        }
        savingsOwn = own2
        tradingOwn = own3

        allocation.setSlices(page.groupSlices())
    }

    // Hover-carrier lines are children of the GraphsView: they complete before
    // this handler runs, so they are filled here.
    Component.onCompleted: page.fill()
    // The page stays loaded in the StackLayout: read the data again each time
    // it is shown (an import, a transfer or a valuation can change it).
    onVisibleChanged: {
        if (visible) {
            controller.reload()
            page.fill()
        }
    }

    // The slices of the allocation donut, in the colours of the groups.
    function groupSlices() {
        const colors = [Theme.groupSavings, Theme.groupInvestments]
        return controller.allocation.map(item => ({
            label: item.label, value: item.value, color: String(colors[item.group])
        }))
    }

    // The donut keeps the colours it was given: give it those of the new
    // theme after a change of theme.
    Connections {
        target: Theme
        function onDarkChanged() { allocation.setSlices(page.groupSlices()) }
    }

    // The KPIs of the controller: net worth, gains of the period, then the
    // changes, the one of the period first. Empty texts until the controller has them.
    function kpi(index) {
        return index < controller.kpis.length ? controller.kpis[index] : { label: "", value: "", sub: "", color: "", info: "", method: "" }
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

            EmptyState {
                visible: !controller.hasData
                message: qsTr("No account is in your net worth yet. Add accounts in Accounts → Manage "
                    + "Accounts.")
            }

            RateNote {
                Layout.fillWidth: true
                note: controller.rateNote
            }

            Flow {
                Layout.fillWidth: true
                visible: controller.hasData
                spacing: 12
                ChipGroup {
                    objectName: "periodChips"
                    // In months; -1: this year, 0: since the first data (calc/Periods.h).
                    model: [
                        { value: -1, label: qsTr("This year") },
                        { value: 12, label: qsTr("12 months") },
                        { value: 36, label: qsTr("3 years") },
                        { value: 60, label: qsTr("5 years") },
                        { value: 0, label: qsTr("All") }
                    ]
                    current: controller.months
                    onPicked: (value) => {
                        controller.months = value
                        page.fill()
                    }
                }
                CompareChip {
                    objectName: "compareChip"
                    text: controller.comparedText
                    checked: controller.compare
                    onToggled: {
                        controller.compare = !controller.compare
                        page.fill()
                    }
                }
            }

            // ── The net worth, and its chart (Orbite) ─────────────────────────
            // Side by side in a wide window, one above the other in a narrow one.
            GridLayout {
                id: heroRow
                Layout.fillWidth: true
                columns: width >= 900 ? 2 : 1
                columnSpacing: 28
                rowSpacing: 20

                ColumnLayout {
                    Layout.preferredWidth: heroRow.columns === 2 ? 360 : -1
                    Layout.fillWidth: heroRow.columns === 1
                    Layout.alignment: Qt.AlignTop
                    spacing: 10

                    InfoLabel {
                        Layout.fillWidth: true
                        text: page.kpi(0).label + (page.kpi(0).sub.length > 0 ? "  ·  " + page.kpi(0).sub : "")
                        info: page.kpi(0).info
                        method: page.kpi(0).method
                        wrapMode: Text.WordWrap
                        font.pixelSize: 16
                        font.bold: true
                        color: Theme.text
                    }
                    Text {
                        objectName: "netWorthValue"
                        Layout.fillWidth: true
                        text: page.kpi(0).value
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 26
                        font.pixelSize: 54
                        font.bold: true
                        font.family: Theme.displayFamily
                        color: Theme.text
                    }
                    // The changes, the one of the period first. Each one has its period as
                    // a title, then a chip with the change and its date, then the period before.
                    Repeater {
                        model: Array.from({ length: Math.max(0, controller.kpis.length - 2) }, (_, i) => i + 2)
                        delegate: ColumnLayout {
                            id: changeRow
                            required property int modelData
                            readonly property var kpiData: page.kpi(modelData)
                            readonly property int tone: changeRow.kpiData.tone ?? 0
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            spacing: 4
                            visible: changeRow.kpiData.value.length > 0
                            InfoLabel {
                                objectName: "changeTitle"
                                Layout.fillWidth: true
                                text: changeRow.kpiData.label
                                info: changeRow.kpiData.info
                                method: changeRow.kpiData.method
                                wrapMode: Text.WordWrap
                                font.pixelSize: 16
                                font.bold: true
                                color: Theme.text
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                Rectangle {
                                    Layout.preferredWidth: chipText.implicitWidth + 18
                                    Layout.preferredHeight: 26
                                    radius: 13
                                    color: changeRow.tone < 0 ? Theme.dangerBg : changeRow.tone > 0 ? Theme.successBg : Theme.surface0
                                    Text {
                                        id: chipText
                                        anchors.centerIn: parent
                                        text: changeRow.kpiData.value
                                        font.pixelSize: 13
                                        font.bold: true
                                        color: changeRow.tone < 0 ? Theme.red : changeRow.tone > 0 ? Theme.green : Theme.text
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: changeRow.kpiData.sub
                                    // The date goes to a second line in a narrow column.
                                    wrapMode: Text.WordWrap
                                    font.pixelSize: 13
                                    color: Theme.overlay0
                                }
                            }
                            Text {
                                objectName: "changeCompared"
                                visible: text.length > 0
                                Layout.fillWidth: true
                                Layout.leftMargin: 9
                                text: changeRow.kpiData.compared || ""
                                wrapMode: Text.WordWrap
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }
                        }
                    }
                    KpiCard {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        largeLabel: true
                        label: page.kpi(1).label
                        value: page.kpi(1).value
                        sub: page.kpi(1).sub
                        info: page.kpi(1).info
                        method: page.kpi(1).method
                        valueColor: page.kpi(1).color || Theme.text
                    }
                }

                // ── Net worth over time (stacked by group of accounts) ────────
                ChartCard {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: 360
                    title: qsTr("Net worth over time")
                    info: qsTr("What your accounts are worth month after month, by group of accounts.")
                    method: qsTr("the value at the end of each month, and the value of today for the current month.")

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 4

                        // The legend: the two groups, in their colours.
                        Row {
                            spacing: 16
                            Repeater {
                                model: [
                                    { label: qsTr("Savings"), color: Theme.groupSavings },
                                    { label: qsTr("Investments"), color: Theme.groupInvestments }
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

                            axisX: DateAxis {
                                fromMs: controller.minTimeMs
                                toMs: controller.maxTimeMs
                                monthly: true
                            }
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: controller.minTotal
                                max: controller.maxTotal
                                labelFormat: "%.0f"
                                labelDelegate: Component { MoneyAxisLabel {} }
                            }

                            AreaSeries {
                                name: qsTr("Savings")
                                color: Theme.greenArea
                                borderColor: Theme.groupSavings
                                borderWidth: 1.5
                                upperSeries: savingsBound
                            }
                            AreaSeries {
                                name: qsTr("Investments")
                                color: Theme.mauveArea
                                borderColor: Theme.groupInvestments
                                borderWidth: 1.5
                                upperSeries: tradingBound
                                lowerSeries: savingsBound
                            }

                            // ── Hover-carrier lines on each layer boundary ──
                            // AreaSeries has no pointDelegate. These lines put hoverable
                            // marker dots at the top of each layer, and the tooltip shows
                            // the layer's own value. Each line has the border colour and
                            // width of its layer, so it covers that border exactly. Do not
                            // set "transparent": Qt Graphs replaces a colour with alpha 0
                            // by the theme colour. The series colour is also the
                            // pointColor of each HoverPoint.
                            LineSeries {
                                id: hoverSavings
                                color: Theme.groupSavings
                                width: 1.5
                                pointDelegate: Component {
                                    HoverPoint {
                                        seriesName: qsTr("Savings")
                                        overrideValues: page.savingsOwn
                                    }
                                }
                            }
                            LineSeries {
                                id: hoverTrading
                                color: Theme.groupInvestments
                                width: 1.5
                                pointDelegate: Component {
                                    HoverPoint {
                                        seriesName: qsTr("Investments")
                                        overrideValues: page.tradingOwn
                                    }
                                }
                            }
                            // The total of the period before.
                            ComparedLine {
                                id: comparedLine
                                label: controller.comparedText
                            }
                        }
                    }
                }
            }

            // ── One card for each account (Orbite) ────────────────────────────
            // As many cards on a line as have 190 px or more.
            GridLayout {
                id: accountGrid
                Layout.fillWidth: true
                visible: controller.accountCards.length > 0
                columns: Math.max(1, Math.min(controller.accountCards.length,
                                              Math.floor((width + columnSpacing) / (190 + columnSpacing))))
                // Light theme: no panel around a card, so more room between two.
                columnSpacing: Theme.flatCards ? 28 : 12
                rowSpacing: 12

                Repeater {
                    model: controller.accountCards
                    delegate: AccountCard {
                        required property var modelData
                        Layout.fillWidth: true
                        objectName: "accountCard_" + modelData.accountId
                        account: modelData
                        onClicked: page.accountRequested(modelData.accountId, modelData.group)
                    }
                }
            }

            // ── Allocation, monthly net change, year by year ──────────────────
            GridLayout {
                id: bottomGrid
                Layout.fillWidth: true
                columns: width >= 700 ? 2 : 1
                columnSpacing: 16
                rowSpacing: 16

                ChartCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    implicitHeight: 300
                    title: qsTr("Allocation")
                    info: qsTr("How your net worth is shared today between the savings and the investments.")
                    method: qsTr("share = value of the group ÷ total of the groups. A group below 0 is left out.")

                    // Filled by page.fill(): label, value and colour of each
                    // group (controller.allocation).
                    DonutChart {
                        id: allocation
                        anchors.fill: parent
                    }
                }

                ChartCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    implicitHeight: 300
                    title: qsTr("Change of the net worth each month (€)")
                    info: qsTr("What each month added to your net worth, or took from it: money added, gains and losses together.")
                    method: qsTr("net worth at the end of the month − net worth at the end of the month before. Each bar starts at the level of the month before: green up, red down.")

                    WaterfallChart {
                        anchors.fill: parent
                        labels: controller.monthLabels
                        values: controller.netChanges
                        comparedValues: controller.comparedChanges
                        comparedLabel: controller.comparedText
                        axisLabelDelegate: Component { MoneyAxisLabel {} }
                    }
                }

                // ── Yearly summary (#212) ─────────────────────────────────────
                // "How much did I add this year, and how much did it earn?".
                // Money added + gains and losses = change of the net worth.
                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.columnSpan: bottomGrid.columns === 2 ? 2 : 1
                    implicitHeight: Math.max(300, yearCol.implicitHeight + 56)
                    title: qsTr("Year by year")
                    info: qsTr("What you put in each year, what it earned, and how your net worth changed. The note under the table explains the lines.")
                    method: qsTr("money added = change of the net worth − gains and losses.")

                    // The bars next to the table, or above it in a narrow window.
                    GridLayout {
                        id: yearCol
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        columns: width >= 1000 ? 2 : 1
                        columnSpacing: 32
                        rowSpacing: 8

                        HistoryBarChart {
                            id: yearChart
                            objectName: "yearChart"
                            visible: !yearChart.empty
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: yearCol.columns === 2 ? 270 : 210
                            Layout.alignment: Qt.AlignTop
                            labels: controller.yearLabels
                            firstLabel: qsTr("Money added")
                            firstValues: controller.yearAdded
                            firstColor: Theme.groupSavings
                            secondLabel: qsTr("Gains and losses")
                            secondValues: controller.yearGains
                            secondColor: Theme.groupInvestments
                            signedValues: true
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.alignment: Qt.AlignTop
                            spacing: 0

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                spacing: 8
                                Text { Layout.fillWidth: true; text: ""; font.pixelSize: 12 }
                                Repeater {
                                    model: controller.yearLabels
                                    delegate: Text {
                                        required property string modelData
                                        Layout.preferredWidth: 1
                                        Layout.fillWidth: true
                                        text: modelData
                                        elide: Text.ElideRight
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: Theme.overlay0
                                        horizontalAlignment: Text.AlignRight
                                    }
                                }
                            }
                            Repeater {
                                model: controller.yearRows
                                delegate: Item {
                                    id: yearRow
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 34

                                    Rectangle {
                                        anchors { left: parent.left; right: parent.right; top: parent.top }
                                        height: 1
                                        color: Theme.surface0
                                    }
                                    RowLayout {
                                        anchors.fill: parent
                                        spacing: 8
                                        Text {
                                            Layout.fillWidth: true
                                            Layout.preferredWidth: 1.2
                                            text: yearRow.modelData.label
                                            elide: Text.ElideRight
                                            font.pixelSize: 13
                                            color: Theme.text
                                        }
                                        Repeater {
                                            model: yearRow.modelData.values
                                            delegate: Text {
                                                required property string modelData
                                                required property int index
                                                Layout.preferredWidth: 1
                                                Layout.fillWidth: true
                                                text: modelData
                                                fontSizeMode: Text.HorizontalFit
                                                minimumPixelSize: 10
                                                font.pixelSize: 13
                                                font.bold: true
                                                font.family: Theme.displayFamily
                                                color: Theme.adapt(yearRow.modelData.colors[index])
                                                horizontalAlignment: Text.AlignRight
                                            }
                                        }
                                    }
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                Layout.topMargin: 8
                                wrapMode: Text.WordWrap
                                text: qsTr("Money added + gains and losses = change of the net worth. The money added is the "
                                    + "deposits less the withdrawals of the savings, and the buys less the sells of the "
                                    + "investments. The balance that an account already had when its data begins "
                                    + "counts as money added. The gains are the interest, the valuations and the "
                                    + "change of the prices, less the fees.")
                                font.pixelSize: 11
                                color: Theme.overlay0
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
