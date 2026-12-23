pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import QtQuick.Shapes
import FinanceDashboard

// ── Overview (Net Worth) — PROJECT.md page 1 ──────────────────────────────────
// Orbite (v0.3.3): the net worth in big, its changes and the savings rate,
// next to the stacked area by group of accounts; a card for each account;
// allocation donut, net change bars and the years side by side; spending by
// category. From the accounts of the net worth (#206, #209):
// NetWorthController reads them again each time the page is shown.
//
// Note: axis labelFormat cannot render "€" (shows "?"), so units live in the
// card titles; tooltips (QML Text) keep the € symbol.

Item {
    id: page

    NetWorthController { id: controller }

    // Stacked-area boundaries (outside GraphsView — never drawn as lines)
    LineSeries { id: checkingBound }
    LineSeries { id: savingsBound }
    LineSeries { id: tradingBound }

    // Per-layer OWN values for the hover tooltips (not cumulative)
    property var checkingOwn: []
    property var savingsOwn: []
    property var tradingOwn: []

    // One value a month from the gains (0 or more) and the losses (0 or
    // less) of the controller: one bar a month, coloured by its sign
    // (HoverBar.colorBySign).
    function signedValues(gains, losses) {
        var values = []
        for (var i = 0; i < gains.length; i++)
            values.push(gains[i] + (i < losses.length ? losses[i] : 0))
        return values
    }

    // Fills the series from the controller. Also after a reload: the series
    // are cleared first.
    function fill() {
        checkingBound.clear()
        savingsBound.clear()
        tradingBound.clear()
        hoverChecking.clear()
        hoverSavings.clear()
        hoverTrading.clear()
        var t  = controller.timestamps()
        var b1 = controller.dayToDayBound()
        var b2 = controller.savingsBound()
        var b3 = controller.investmentsBound()
        var own1 = [], own2 = [], own3 = []
        for (var i = 0; i < t.length; i++) {
            checkingBound.append(t[i], ChartFill.areaValue(b1[i]))
            savingsBound.append(t[i], b2[i])
            tradingBound.append(t[i], b3[i])
            hoverChecking.append(t[i], b1[i])
            hoverSavings.append(t[i], b2[i])
            hoverTrading.append(t[i], b3[i])
            own1.push(b1[i])
            own2.push(b2[i] - b1[i])
            own3.push(b3[i] - b2[i])
        }
        checkingOwn = own1
        savingsOwn = own2
        tradingOwn = own3

        allocation.setSlices(page.groupSlices())
        monthAxis.categories = controller.monthLabels
        changeSet.values = page.signedValues(controller.netGains, controller.netLosses)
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
        const colors = [Theme.groupDayToDay, Theme.groupSavings, Theme.groupInvestments]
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

    // The 4 KPIs of the controller: net worth, this month, 12 months, savings
    // rate. Empty texts until the controller has them.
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
                    + "Accounts, and import their statements.")
            }

            RateNote {
                Layout.fillWidth: true
                note: controller.rateNote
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
                        font.pixelSize: 13
                        color: Theme.overlay0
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
                    // This month, over 12 months: a chip with the change, then
                    // its date.
                    Repeater {
                        model: [1, 2]
                        delegate: RowLayout {
                            id: changeRow
                            required property int modelData
                            readonly property var kpiData: page.kpi(modelData)
                            readonly property bool negative: changeRow.kpiData.value.indexOf("-") === 0
                                || changeRow.kpiData.value.indexOf("−") === 0
                            Layout.fillWidth: true
                            spacing: 10
                            visible: changeRow.kpiData.value.length > 0
                            Rectangle {
                                Layout.preferredWidth: chipText.implicitWidth + 18
                                Layout.preferredHeight: 26
                                radius: 13
                                color: changeRow.negative ? Theme.dangerBg : Theme.successBg
                                Text {
                                    id: chipText
                                    anchors.centerIn: parent
                                    text: changeRow.kpiData.value
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: changeRow.negative ? Theme.red : Theme.green
                                }
                            }
                            InfoLabel {
                                Layout.fillWidth: true
                                text: changeRow.kpiData.label.toLowerCase() + " · " + changeRow.kpiData.sub
                                info: changeRow.kpiData.info
                                method: changeRow.kpiData.method
                                // The date goes to a second line in a narrow column.
                                wrapMode: Text.WordWrap
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }
                        }
                    }
                    KpiCard {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        label: page.kpi(3).label
                        value: page.kpi(3).value
                        sub: page.kpi(3).sub
                        info: page.kpi(3).info
                        method: page.kpi(3).method
                        valueColor: page.kpi(3).color || Theme.text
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

                        // The legend: the three groups, in their colours.
                        Row {
                            spacing: 16
                            Repeater {
                                model: [
                                    { label: qsTr("Day-to-day"), color: Theme.groupDayToDay },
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

                            axisX: DateTimeAxis {
                                gridVisible: false
                                subGridVisible: false
                                min: new Date(controller.minTimeMs)
                                max: new Date(controller.maxTimeMs)
                                // Month names in the language of the app (DateAxisLabel).
                                labelFormat: "yyyy-MM-dd"
                                labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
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
                                name: qsTr("Day-to-day")
                                color: Theme.blueArea
                                borderColor: Theme.groupDayToDay
                                borderWidth: 1.5
                                upperSeries: checkingBound
                            }
                            AreaSeries {
                                name: qsTr("Savings")
                                color: Theme.greenArea
                                borderColor: Theme.groupSavings
                                borderWidth: 1.5
                                upperSeries: savingsBound
                                lowerSeries: checkingBound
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
                                id: hoverChecking
                                color: Theme.groupDayToDay
                                width: 1.5
                                pointDelegate: Component {
                                    HoverPoint {
                                        seriesName: qsTr("Day-to-day")
                                        overrideValues: page.checkingOwn
                                    }
                                }
                            }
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
                columnSpacing: 12
                rowSpacing: 12

                Repeater {
                    model: controller.accountCards
                    delegate: AccountCard {
                        required property var modelData
                        Layout.fillWidth: true
                        account: modelData
                    }
                }
            }

            // ── Allocation, monthly net change, year by year ──────────────────
            GridLayout {
                id: bottomGrid
                Layout.fillWidth: true
                columns: width >= 1100 ? 3 : width >= 700 ? 2 : 1
                columnSpacing: 16
                rowSpacing: 16

                ChartCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    implicitHeight: 300
                    title: qsTr("Allocation")
                    info: qsTr("How your net worth is shared today between the day-to-day, the savings and the investments.")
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
                    info: qsTr("What each month added to your net worth, or took from it: savings, gains and losses together.")
                    method: qsTr("net worth at the end of the month − net worth at the end of the month before.")

                    GraphsView {
                        anchors.fill: parent
                        theme: ChartTheme {}

                        axisY: ValueAxis {
                            subGridVisible: false
                            lineVisible: false
                            min: controller.netChangeMin
                            max: controller.netChangeMax
                            labelFormat: "%.0f"
                            labelDelegate: Component { MoneyAxisLabel {} }
                        }

                        BarSeries {
                            barDelegate: Component { HoverBar { colorBySign: true } }

                            // Filled by page.fill().
                            axisX: BarCategoryAxis { id: monthAxis; gridVisible: false; subGridVisible: false }
                            BarSet {
                                id: changeSet
                                label: qsTr("Change")
                                color: Theme.green
                            }
                        }
                    }
                }

                // ── Yearly summary (#212) ─────────────────────────────────────
                // "How much did I save this year?" and "how did my net worth
                // change since last year?". Savings + gains and losses = change
                // of the net worth.
                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.columnSpan: bottomGrid.columns === 2 ? 2 : 1
                    implicitHeight: Math.max(300, yearCol.implicitHeight + 56)
                    title: qsTr("Year by year")
                    info: qsTr("What you saved each year, and how your net worth changed. The note under the table explains the lines.")
                    method: qsTr("savings rate = savings ÷ income of the year.")

                    ColumnLayout {
                        id: yearCol
                        anchors { left: parent.left; right: parent.right; top: parent.top }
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
                            text: qsTr("Savings = income − spending of the accounts of your net worth, without the internal "
                                + "transfers. Savings + gains, losses and other changes = change of the net worth. The "
                                + "other changes are the valuations of the investments, interest that is not in a "
                                + "transaction, a corrected balance, and the opening balance of an account whose first "
                                + "statement is in the year.")
                            font.pixelSize: 11
                            color: Theme.overlay0
                        }
                    }
                }
            }

            ChartCard {
                Layout.fillWidth: true
                implicitHeight: categoryCol.implicitHeight + 50
                title: qsTr("Spending by category — since 1 January, against the same period last year")
                info: qsTr("What you spent in each category since 1 January, against the same days of last year.")
                method: qsTr("difference = spending from 1 January to today − spending from 1 January to the same date last year, without the internal transfers.")

                ColumnLayout {
                    id: categoryCol
                    anchors.fill: parent
                    spacing: 0

                    EmptyState {
                        visible: controller.categoryComparison.length === 0
                        message: qsTr("No spending since 1 January, or in the same period last year.")
                    }
                    RowLayout {
                        visible: controller.categoryComparison.length > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        spacing: 10
                        Text { Layout.fillWidth: true; text: qsTr("CATEGORY"); font.pixelSize: 13; font.bold: true; color: Theme.overlay0 }
                        Text { Layout.preferredWidth: 140; text: controller.lastYearLabel; font.pixelSize: 13; font.bold: true; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
                        Text { Layout.preferredWidth: 140; text: controller.thisYearLabel; font.pixelSize: 13; font.bold: true; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
                        Text { Layout.preferredWidth: 140; text: qsTr("DIFFERENCE"); font.pixelSize: 13; font.bold: true; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
                    }
                    Repeater {
                        model: controller.categoryComparison
                        delegate: TableRow {
                            id: categoryRow
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 32
                            rowIndex: index
                            radius: 4

                            RowLayout {
                                anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                spacing: 10
                                Text { Layout.fillWidth: true; text: categoryRow.modelData.category; font.pixelSize: 15; color: Theme.text; elide: Text.ElideRight }
                                Text { Layout.preferredWidth: 140; text: categoryRow.modelData.lastYearText; font.pixelSize: 15; color: Theme.overlay0; horizontalAlignment: Text.AlignRight }
                                Text { Layout.preferredWidth: 140; text: categoryRow.modelData.thisYearText; font.pixelSize: 15; color: Theme.text; horizontalAlignment: Text.AlignRight }
                                Text { Layout.preferredWidth: 140; text: categoryRow.modelData.diffText; font.pixelSize: 15; color: Theme.adapt(categoryRow.modelData.diffColor); horizontalAlignment: Text.AlignRight }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // A card of an account: its name and type, its balance, its change this
    // month, and a small line of its last 12 months in the colour of its
    // group.
    component AccountCard: Rectangle {
        id: card

        property var account: ({})
        readonly property color groupColor: [Theme.groupDayToDay, Theme.groupSavings,
                                             Theme.groupInvestments][account.group || 0]

        implicitHeight: 118
        color: Theme.flatCards ? "transparent" : Theme.base
        radius: Theme.cardRadius
        border.width: Theme.flatCards ? 0 : 1
        border.color: Theme.surface0

        Rectangle {
            visible: Theme.flatCards
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 1
            color: Theme.surface0
        }

        ColumnLayout {
            anchors { fill: parent; margins: 14; leftMargin: Theme.flatCards ? 0 : 16; rightMargin: Theme.flatCards ? 0 : 16 }
            spacing: 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Rectangle { width: 9; height: 9; radius: 3; color: card.groupColor }
                Text {
                    Layout.fillWidth: true
                    text: card.account.name || ""
                    elide: Text.ElideRight
                    font.pixelSize: 14
                    font.bold: true
                    color: Theme.text
                }
            }
            Text {
                Layout.fillWidth: true
                text: card.account.type || ""
                elide: Text.ElideRight
                font.pixelSize: 12
                color: Theme.overlay0
            }
            Item { Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        text: card.account.balanceText || ""
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 14
                        font.pixelSize: 22
                        font.bold: true
                        font.family: Theme.displayFamily
                        color: Theme.text
                    }
                    Text {
                        Layout.fillWidth: true
                        text: card.account.changeText || ""
                        elide: Text.ElideRight
                        font.pixelSize: 12
                        color: Theme.adapt(card.account.changeColor || "")
                    }
                }
                Sparkline {
                    Layout.preferredWidth: 64
                    Layout.preferredHeight: 30
                    Layout.alignment: Qt.AlignBottom
                    values: card.account.points || []
                    color: card.groupColor
                }
            }
        }
    }

    // A small line of a few values, with no axis.
    component Sparkline: Item {
        id: spark

        property var values: []
        property color color: Theme.blue

        readonly property var points: {
            const n = spark.values.length
            if (n < 2)
                return []
            const lo = Math.min(...spark.values), hi = Math.max(...spark.values)
            const span = hi - lo > 0 ? hi - lo : 1
            let list = []
            for (let i = 0; i < n; ++i)
                list.push(Qt.point(i / (n - 1) * spark.width,
                                   spark.height - 2 - (spark.values[i] - lo) / span * (spark.height - 4)))
            return list
        }

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: spark.color
                strokeWidth: 1.6
                fillColor: "transparent"
                joinStyle: ShapePath.RoundJoin
                capStyle: ShapePath.RoundCap
                PathPolyline { path: spark.points }
            }
        }
    }
}
