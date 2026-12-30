pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Investments › Overview (Orbite redesign, v0.3.3) ─────────────────────────
// A page to look at the portfolio, not to enter data: the KPIs, the value of
// each account against the money invested (or the gain alone), where the gain comes from, the
// composition (a click on a box shows what is in it), the performance of each
// month and one row an account. The operations and the prices are entered on
// My positions and Update tabs: "Update the values" opens the Update tab.
Item {
    id: page

    signal updateRequested()
    // The asset categories (Accounts → Account types & categories), and a new
    // account of the kind "investment".
    signal assetCategoriesRequested()
    signal newAccountRequested(string kind)

    // The colours of the layers of the chart, from the bottom.
    readonly property var layerColors: [Theme.groupDayToDay, Theme.groupInvestments, Theme.groupSavings]
    readonly property var layerAreas: [Theme.blueArea, Theme.mauveArea, Theme.greenArea]
    // The colours of the boxes of the composition, in order.
    readonly property var boxColors: [Theme.groupDayToDay, Theme.groupInvestments, Theme.groupSavings,
                                      Theme.mauve, Theme.yellow, Theme.red]

    // The composition: "account" (account › category › line) or "category"
    // (category › line), and the names chosen from the top.
    property string groupBy: "account"
    property var path: []

    // A period of 3 months or less: the axis shows the days.
    readonly property bool shortPeriod: controller.shortPeriod

    // The chart shows the gain (value − money invested) in place of the value.
    property bool gainMode: false
    onGainModeChanged: page.fill()

    // The period of the euro banner, in days. Default: the last week.
    property int euroDays: 7
    // The rates of the period, for the small line of the banner.
    property var euroValues: []

    EuroHistoryController {
        id: euroHistory
        days: page.euroDays
        onChanged: page.euroValues = euroHistory.values()
    }

    InvestmentOverviewController {
        id: controller
        onChanged: page.fill()
    }

    // Fills the lines of the chart shown (up to 1100 points each).
    function fill() {
        // An empty line: only the line of the chart shown has points.
        earlierValue.fill(page.gainMode ? [] : controller.comparedPoints(), "value")
        earlierGain.fill(page.gainMode ? controller.comparedPoints() : [], "gain")
        if (page.gainMode)
            page.fillGain()
        else
            page.fillValue()
    }

    function fillGain() {
        const t = controller.timestamps()
        const gains = controller.gainValues()
        // The fills start at 0, or at the edge of the axis when 0 is outside it.
        const base = Math.min(Math.max(0, controller.gainMin), controller.gainMax)
        for (const line of [gainLine, gainBase, gainTop, lossBottom])
            line.clear()
        for (let i = 0; i < t.length; ++i) {
            // The point where the line crosses the base: without it, the two
            // fills overlap between the two days.
            const before = i > 0 ? gains[i - 1] - base : 0
            const after = gains[i] - base
            if (before * after < 0) {
                const crossing = t[i - 1] + (t[i] - t[i - 1]) * before / (before - after)
                gainBase.append(crossing, base)
                gainTop.append(crossing, base + ChartFill.zeroValue)
                lossBottom.append(crossing, base - ChartFill.zeroValue)
            }
            gainLine.append(t[i], gains[i])
            gainBase.append(t[i], base)
            gainTop.append(t[i], Math.max(gains[i], base + ChartFill.zeroValue))
            lossBottom.append(t[i], Math.min(gains[i], base - ChartFill.zeroValue))
        }
    }

    function fillValue() {
        const t = controller.timestamps()
        const lines = [layer0, layer1, layer2]
        for (let k = 0; k < lines.length; ++k) {
            lines[k].clear()
            // A layer that is not used follows the last one, in its colour. Do
            // not leave its line empty or hidden: Qt Graphs 6.10 then keeps the
            // old path of the line after it ("Money invested") on the chart.
            const layer = controller.layers[Math.min(k, controller.layers.length - 1)]
            if (!layer)
                continue
            for (let i = 0; i < t.length; ++i)
                lines[k].append(t[i], ChartFill.areaValue(layer.upper[i]))
        }
        investedLine.clear()
        const invested = controller.investedValues()
        for (let i = 0; i < t.length; ++i)
            investedLine.append(t[i], invested[i])
    }

    // The online prices of the linked assets (as on the My positions page): read
    // when the page shows, then the values follow them.
    OnlineHistoryController {
        id: onlineHistory
        onUpdated: controller.reload()
    }

    Component.onCompleted: {
        page.fill()
        onlineHistory.refresh()
        euroHistory.refresh()
    }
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
            onlineHistory.refresh()
            euroHistory.refresh()
        }
    }

    // ── Composition ──────────────────────────────────────────────────────────
    // The levels of the composition, from the top.
    readonly property var levels: groupBy === "account" ? ["account", "category", "name"] : ["category", "name"]

    // The boxes of the current level: [{ name, value, invested, color, leaf }].
    readonly property var boxes: page.groupsOf(page.path, controller.holdings, page.levels)

    // The groups of the level under `chosen` (a path from the top).
    function groupsOf(chosen, holdings, levels) {
        let list = holdings
        for (let d = 0; d < chosen.length; ++d)
            list = list.filter(h => h[levels[d]] === chosen[d])
        const key = levels[Math.min(chosen.length, levels.length - 1)]
        const leaf = key === "name"
        let groups = []
        let index = {}
        for (const h of list) {
            if (index[h[key]] === undefined) {
                index[h[key]] = groups.length
                groups.push({ name: h[key], value: 0, invested: 0, leaf: leaf, count: 0 })
            }
            const g = groups[index[h[key]]]
            g.value += h.value
            g.invested += h.invested
            g.count += 1
        }
        groups.sort((a, b) => b.value - a.value)
        for (let i = 0; i < groups.length; ++i)
            groups[i].color = page.boxColors[i % page.boxColors.length]
        return groups
    }
    readonly property real boxesTotal: boxes.reduce((s, b) => s + b.value, 0)

    // Squarified boxes in a w × h area: [{ box, x, y, w, h }].
    function layout(items, w, h) {
        let out = []
        let rest = items.slice()
        let x = 0, y = 0, width = w, height = h
        let total = rest.reduce((s, b) => s + b.value, 0)
        while (rest.length > 0 && total > 0) {
            const across = width >= height
            const side = across ? height : width
            let row = []
            let best = Infinity
            for (const item of rest) {
                const next = row.concat([item])
                const sum = next.reduce((s, b) => s + b.value, 0)
                const length = sum / total * (across ? width : height)
                const worst = Math.max(...next.map(b => {
                    const l = b.value / sum * side
                    return Math.max(length / l, l / length)
                }))
                if (worst > best)
                    break
                best = worst
                row = next
            }
            const sum = row.reduce((s, b) => s + b.value, 0)
            const length = sum / total * (across ? width : height)
            let offset = 0
            for (const b of row) {
                const l = b.value / sum * side
                out.push(across ? { box: b, x: x, y: y + offset, w: length, h: l }
                                : { box: b, x: x + offset, y: y, w: l, h: length })
                offset += l
            }
            if (across) { x += length; width -= length } else { y += length; height -= length }
            total -= sum
            rest = rest.slice(row.length)
        }
        return out
    }

    function percent(part, whole) {
        return whole > 0 ? Number(part / whole * 100).toLocaleString(Qt.locale(), "f", 0) + " %" : "—"
    }
    function signedPercent(gain, base) {
        if (base <= 0)
            return "—"
        const p = gain / base * 100
        return (p >= 0 ? "+" : "−") + Number(Math.abs(p)).toLocaleString(Qt.locale(), "f", 1) + " %"
    }
    function shortMoney(value) {
        const abs = Math.abs(value)
        if (abs >= 1000)
            return Number(value / 1000).toLocaleString(Qt.locale(), "f", abs >= 10000 ? 0 : 1) + " k" + controller.currencySymbol
        return Number(value).toLocaleString(Qt.locale(), "f", 0) + " " + controller.currencySymbol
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

            PageHeader { title: qsTr("Overview") }

            // ── Scope, period, prices ─────────────────────────────────────────
            Flow {
                Layout.fillWidth: true
                spacing: 10

                ChipGroup {
                    objectName: "accountChips"
                    visible: controller.accountNames.length > 1
                    model: controller.accountNames.map((name, i) => ({ value: i, label: name }))
                    current: controller.accountIndex
                    onPicked: (value) => controller.accountIndex = value
                }
                ChipGroup {
                    objectName: "periodChips"
                    // "d…": a number of days; "m…": a number of months (m-1: this
                    // year, m-2: this month, m0: all; calc/Periods.h).
                    model: [
                        { value: "m-1", label: qsTr("This year") },
                        { value: "m-2", label: qsTr("This month") },
                        { value: "d7", label: qsTr("1 W") },
                        { value: "d30", label: qsTr("1 M") },
                        { value: "d91", label: qsTr("3 M") },
                        { value: "m6", label: qsTr("6 M") },
                        { value: "m12", label: qsTr("1 Y") },
                        { value: "m24", label: qsTr("2 Y") },
                        { value: "m60", label: qsTr("5 Y") },
                        { value: "m0", label: qsTr("All") }
                    ]
                    current: controller.days > 0 ? "d" + controller.days : "m" + controller.months
                    onPicked: (value) => {
                        const n = parseInt(value.substring(1))
                        if (value[0] === "d")
                            controller.days = n
                        else
                            controller.months = n
                    }
                }
                CompareChip {
                    objectName: "compareChip"
                    text: controller.comparedText
                    checked: controller.compare
                    onToggled: controller.compare = !controller.compare
                }
                Text {
                    height: 36
                    verticalAlignment: Text.AlignVCenter
                    visible: controller.hasAssets
                    text: controller.stalePrices > 0
                        ? qsTr("Prices of %1 · older than a week: %2").arg(controller.priceDateText).arg(controller.stalePrices)
                        : qsTr("Prices of %1").arg(controller.priceDateText)
                    font.pixelSize: 13
                    color: controller.stalePrices > 0 ? Theme.yellow : Theme.overlay0
                }
                PillButton {
                    objectName: "updateValues"
                    height: 36
                    text: qsTr("Update the values")
                    variant: "primary"
                    fontSize: 14
                    onClicked: page.updateRequested()
                }
                PillButton {
                    objectName: "assetCategories"
                    height: 36
                    text: qsTr("Asset categories")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.assetCategoriesRequested()
                }
                PillButton {
                    objectName: "newInvestmentAccount"
                    height: 36
                    text: qsTr("+ Investment account")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.newAccountRequested("investment")
                }
            }

            EmptyState {
                visible: controller.accountNames.length === 0
                Layout.fillWidth: true
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts → Manage Accounts.")
            }
            EmptyState {
                visible: controller.accountNames.length > 0 && controller.holdings.length === 0
                Layout.fillWidth: true
                message: qsTr("No asset held. Add the lines of the account on the My positions page.")
            }

            // ── The euro in dollars: one line, to see a big change at a glance ──
            Rectangle {
                objectName: "euroBanner"
                Layout.preferredWidth: euroRow.implicitWidth + 28
                Layout.maximumWidth: parent.width
                implicitHeight: euroRow.implicitHeight + 16
                color: Theme.base
                border.color: Theme.surface0
                radius: Theme.radiusControl
                clip: true

                Row {
                    id: euroRow
                    anchors.verticalCenter: parent.verticalCenter
                    x: 14
                    spacing: 16

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: euroHistory.hasData ? euroHistory.lastText
                            : (euroHistory.failed ? qsTr("Euro rate: not available") : qsTr("Euro rate: reading…"))
                        font.pixelSize: 14
                        font.bold: true
                        color: Theme.text
                    }
                    Sparkline {
                        visible: euroHistory.hasData
                        anchors.verticalCenter: parent.verticalCenter
                        width: 110
                        height: 22
                        values: page.euroValues
                        color: euroHistory.changeTone < 0 ? Theme.red : Theme.green
                    }
                    Text {
                        visible: euroHistory.changeText.length > 0
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.StyledText
                        text: qsTr("<b>%1</b> over %2 days").arg(euroHistory.changeText).arg(page.euroDays)
                        font.pixelSize: 14
                        color: euroHistory.changeTone > 0 ? Theme.green
                             : euroHistory.changeTone < 0 ? Theme.red : Theme.subtext0
                    }
                    Text {
                        visible: euroHistory.rangeText.length > 0
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("low – high: %1").arg(euroHistory.rangeText)
                        font.pixelSize: 13
                        color: Theme.overlay0
                    }
                    ChipGroup {
                        objectName: "euroPeriodChips"
                        anchors.verticalCenter: parent.verticalCenter
                        fontSize: 12
                        model: [
                            { value: 7, label: qsTr("7 d") },
                            { value: 30, label: qsTr("1 m") },
                            { value: 91, label: qsTr("3 m") }
                        ]
                        current: page.euroDays
                        onPicked: (value) => page.euroDays = value
                    }
                    GhostButton {
                        anchors.verticalCenter: parent.verticalCenter
                        text: euroHistory.sourceName + " ↗"
                        textColor: Theme.blue
                        onClicked: euroHistory.openPage()
                    }
                }
            }

            KpiGrid {
                objectName: "overviewKpis"
                Layout.fillWidth: true
                maxColumns: 5
                kpis: controller.kpis
            }

            // ── Chart, and where the gain comes from ─────────────────────────
            GridLayout {
                id: topRow
                Layout.fillWidth: true
                columns: width > 1000 ? 2 : 1
                columnSpacing: 20
                rowSpacing: 20

                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 3
                    Layout.fillHeight: true
                    implicitHeight: 360
                    objectName: "valueChart"
                    info: page.gainMode
                        ? qsTr("What you gained or lost since the first buy, day by day, with the units already sold. Money that you add or take out does not move the line.")
                        : ""
                    method: page.gainMode ? qsTr("value − money invested.") : ""
                    title: page.gainMode
                        ? qsTr("Gain / loss over time (%1)").arg(controller.currencySymbol)
                        : controller.layers.length > 1
                        ? qsTr("Value of each account and money invested (%1)").arg(controller.currencySymbol)
                        : qsTr("Value and money invested (%1)").arg(controller.currencySymbol)

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 6

                        ChipGroup {
                            objectName: "chartModeChips"
                            Layout.fillWidth: true
                            model: [
                                { value: false, label: qsTr("Value") },
                                { value: true, label: qsTr("Gain / loss") }
                            ]
                            current: page.gainMode
                            onPicked: (value) => page.gainMode = value
                        }

                        Row {
                            visible: !page.gainMode
                            spacing: 14
                            Repeater {
                                model: controller.layers
                                delegate: Row {
                                    id: legendItem
                                    required property var modelData
                                    required property int index
                                    spacing: 6
                                    Rectangle {
                                        width: 10; height: 10; radius: 2
                                        anchors.verticalCenter: parent.verticalCenter
                                        color: page.layerColors[legendItem.index]
                                    }
                                    Text { text: legendItem.modelData.name; font.pixelSize: 12; color: Theme.overlay0 }
                                }
                            }
                            Row {
                                spacing: 6
                                Rectangle { width: 14; height: 2; anchors.verticalCenter: parent.verticalCenter; color: Theme.overlay0 }
                                Text { text: qsTr("Money invested"); font.pixelSize: 12; color: Theme.overlay0 }
                            }
                        }

                        GraphsView {
                            visible: page.gainMode
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            theme: ChartTheme {}

                            axisX: DateTimeAxis {
                                gridVisible: false
                                subGridVisible: false
                                min: new Date(controller.minTimeMs)
                                max: new Date(controller.maxTimeMs)
                                labelFormat: "yyyy-MM-dd"
                                labelDelegate: Component { DateAxisLabel { displayFormat: page.shortPeriod ? "d MMM" : "MMM yy" } }
                            }
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: controller.gainMin
                                max: controller.gainMax
                                labelFormat: "%.0f"
                                labelDelegate: Component { MoneyAxisLabel {} }
                            }

                            // Green above 0, red below it. Filled by page.fillGain().
                            AreaSeries {
                                color: Theme.greenArea
                                borderWidth: 0
                                upperSeries: gainTop
                                lowerSeries: gainBase
                            }
                            AreaSeries {
                                color: Theme.redArea
                                borderWidth: 0
                                upperSeries: gainBase
                                lowerSeries: lossBottom
                            }
                            LineSeries { id: gainTop; visible: false }
                            LineSeries { id: lossBottom; visible: false }
                            ComparedLine {
                                id: earlierGain
                                label: controller.comparedText
                                suffix: " " + controller.currencySymbol
                                dateFormat: "d MMM yyyy"
                            }
                            LineSeries { id: gainBase; color: Theme.overlay0; width: 1 }
                            LineSeries {
                                id: gainLine
                                color: Theme.blue
                                width: 2
                                pointDelegate: Component {
                                    HoverPoint {
                                        seriesName: qsTr("Gain / loss")
                                        suffix: " " + controller.currencySymbol
                                        dateFormat: "d MMM yyyy"
                                    }
                                }
                            }
                        }

                        GraphsView {
                            visible: !page.gainMode
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            theme: ChartTheme {}

                            axisX: DateTimeAxis {
                                gridVisible: false
                                subGridVisible: false
                                min: new Date(controller.minTimeMs)
                                max: new Date(controller.maxTimeMs)
                                labelFormat: "yyyy-MM-dd"
                                labelDelegate: Component { DateAxisLabel { displayFormat: page.shortPeriod ? "d MMM" : "MMM yy" } }
                            }
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: controller.valueMin
                                max: controller.valueMax
                                labelFormat: "%.0f"
                                labelDelegate: Component { MoneyAxisLabel {} }
                            }

                            // Each layer sits on the one under it.
                            AreaSeries {
                                visible: controller.layers.length > 0
                                color: page.layerAreas[0]
                                borderWidth: 0
                                upperSeries: layer0
                            }
                            AreaSeries {
                                visible: controller.layers.length > 1
                                color: page.layerAreas[1]
                                borderWidth: 0
                                upperSeries: layer1
                                lowerSeries: layer0
                            }
                            AreaSeries {
                                visible: controller.layers.length > 2
                                color: page.layerAreas[2]
                                borderWidth: 0
                                upperSeries: layer2
                                lowerSeries: layer1
                            }
                            LineSeries {
                                id: layer0
                                color: page.layerColors[0]
                                width: 2
                                pointDelegate: Component {
                                    HoverPoint {
                                        seriesName: controller.layers.length > 0 ? controller.layers[0].name : ""
                                        suffix: " " + controller.currencySymbol
                                        dateFormat: "d MMM yyyy"
                                    }
                                }
                            }
                            LineSeries {
                                id: layer1
                                color: page.layerColors[Math.min(1, Math.max(0, controller.layers.length - 1))]
                                width: 2
                                pointDelegate: Component {
                                    HoverPoint {
                                        visible: controller.layers.length > 1
                                        seriesName: qsTr("Total")
                                        suffix: " " + controller.currencySymbol
                                        dateFormat: "d MMM yyyy"
                                    }
                                }
                            }
                            LineSeries {
                                id: layer2
                                color: page.layerColors[Math.min(2, Math.max(0, controller.layers.length - 1))]
                                width: 2
                                pointDelegate: Component {
                                    HoverPoint {
                                        visible: controller.layers.length > 2
                                        seriesName: qsTr("Total")
                                        suffix: " " + controller.currencySymbol
                                        dateFormat: "d MMM yyyy"
                                    }
                                }
                            }
                            LineSeries {
                                id: investedLine
                                color: Theme.overlay0
                                width: 1.5
                                pointDelegate: Component {
                                    HoverPoint { seriesName: qsTr("Money invested"); suffix: " " + controller.currencySymbol; dateFormat: "d MMM yyyy" }
                                }
                            }
                            ComparedLine {
                                id: earlierValue
                                label: controller.comparedText
                                suffix: " " + controller.currencySymbol
                                dateFormat: "d MMM yyyy"
                            }
                        }
                    }
                }

                ChartCard {
                    objectName: "contributions"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 2
                    Layout.fillHeight: true
                    implicitHeight: Math.max(360, contributionList.implicitHeight + 70)
                    title: qsTr("Where the gain comes from")
                    info: qsTr("What each line held adds to your gain, or takes from it, if you sold it at the last known price.")
                    method: qsTr("value of the line − cost of the units held, with the buying fees.")

                    ColumnLayout {
                        id: contributionList
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 0

                        Repeater {
                            model: controller.contributions
                            delegate: TableRow {
                                id: contribution
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredHeight: 32
                                striped: false

                                RowLayout {
                                    anchors { fill: parent; leftMargin: 8; rightMargin: 4 }
                                    spacing: 10
                                    Text {
                                        Layout.preferredWidth: 170
                                        text: contribution.modelData.name
                                        elide: Text.ElideRight
                                        font.pixelSize: 13
                                        color: Theme.text
                                    }
                                    Item {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 10
                                        Rectangle {
                                            height: parent.height
                                            radius: 2
                                            width: controller.contributionMax > 0
                                                ? Math.max(2, parent.width * Math.abs(contribution.modelData.gain) / controller.contributionMax) : 0
                                            color: contribution.modelData.tone < 0 ? Theme.red : Theme.green
                                            opacity: 0.8
                                        }
                                    }
                                    Text {
                                        Layout.preferredWidth: 90
                                        horizontalAlignment: Text.AlignRight
                                        text: contribution.modelData.gainText
                                        font.pixelSize: 13
                                        font.bold: true
                                        color: contribution.modelData.tone < 0 ? Theme.red : Theme.green
                                    }
                                }
                            }
                        }
                        Text {
                            Layout.topMargin: 8
                            visible: controller.contributions.length > 0
                            text: qsTr("Gains not sold yet. Already made by selling: %1").arg(controller.realizedText)
                            font.pixelSize: 12
                            color: Theme.overlay0
                        }
                    }
                }
            }

            // ── Composition, with drill-down ─────────────────────────────────
            ChartCard {
                objectName: "composition"
                visible: controller.holdings.length > 0
                Layout.fillWidth: true
                implicitHeight: 420
                title: qsTr("Composition of the portfolio")

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        // The path: a click on a name goes back to it.
                        Repeater {
                            model: [qsTr("Portfolio")].concat(page.path)
                            delegate: Row {
                                id: crumb
                                required property var modelData
                                required property int index
                                readonly property bool last: crumb.index === page.path.length
                                spacing: 6
                                Text {
                                    objectName: "crumb_" + crumb.index
                                    text: crumb.modelData
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: crumb.last ? Theme.text : Theme.blue
                                    HoverHandler { enabled: !crumb.last; cursorShape: Qt.PointingHandCursor }
                                    TapHandler { enabled: !crumb.last; onTapped: page.path = page.path.slice(0, crumb.index) }
                                }
                                Text { visible: !crumb.last; text: "›"; font.pixelSize: 13; color: Theme.overlay0 }
                            }
                        }
                        Item { Layout.fillWidth: true }
                        Text { text: qsTr("Click a box to see what is in it"); font.pixelSize: 12; color: Theme.overlay0 }
                        ChipGroup {
                            objectName: "groupByChips"
                            model: [
                                { value: "account", label: qsTr("Account › category › line") },
                                { value: "category", label: qsTr("Category › line") }
                            ]
                            current: page.groupBy
                            onPicked: (value) => { page.groupBy = value; page.path = [] }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 20

                        Item {
                            id: treemap
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 3

                            Repeater {
                                model: page.layout(page.boxes, treemap.width, treemap.height)
                                delegate: Rectangle {
                                    id: box
                                    property bool selectableText: true // see TextSelectionLayer
                                    required property var modelData
                                    readonly property var info: modelData.box
                                    objectName: "box_" + info.name
                                    x: modelData.x + 1
                                    y: modelData.y + 1
                                    width: Math.max(0, modelData.w - 2)
                                    height: Math.max(0, modelData.h - 2)
                                    radius: Theme.dark ? 8 : 2
                                    color: info.color
                                    opacity: boxHover.hovered && !info.leaf ? 0.88 : 1
                                    clip: true

                                    HoverHandler { id: boxHover; cursorShape: box.info.leaf ? Qt.ArrowCursor : Qt.PointingHandCursor }
                                    TapHandler {
                                        enabled: !box.info.leaf
                                        onTapped: page.path = page.path.concat([box.info.name])
                                    }
                                    ToolTip.visible: boxHover.hovered
                                    ToolTip.text: box.info.name + " · " + page.shortMoney(box.info.value) + " · "
                                        + page.percent(box.info.value, page.boxesTotal)

                                    Column {
                                        x: 10; y: 8
                                        width: box.width - 20
                                        spacing: 2
                                        visible: box.height > 34 && box.width > 60
                                        Text {
                                            width: parent.width
                                            text: box.info.name
                                            elide: Text.ElideRight
                                            font.pixelSize: 13
                                            font.bold: true
                                            color: Theme.textOnAccent
                                        }
                                        Text {
                                            visible: box.height > 56
                                            text: page.shortMoney(box.info.value)
                                            font.pixelSize: 17
                                            font.bold: true
                                            font.family: Theme.displayFamily
                                            color: Theme.textOnAccent
                                        }
                                        Text {
                                            visible: box.height > 80 && box.width > 110
                                            text: page.percent(box.info.value, page.boxesTotal) + " · "
                                                + page.signedPercent(box.info.value - box.info.invested, box.info.invested)
                                            font.pixelSize: 11
                                            color: Theme.textOnAccent
                                        }
                                    }
                                    Text {
                                        visible: !box.info.leaf && !inner.visible && box.height > 60 && box.width > 70
                                        anchors { right: parent.right; bottom: parent.bottom; margins: 8 }
                                        text: box.info.count + " ›"
                                        font.pixelSize: 11
                                        font.bold: true
                                        color: Theme.textOnAccent
                                    }

                                    // What is in a group, one level down, lighter.
                                    Item {
                                        id: inner
                                        visible: !box.info.leaf && box.height > 120 && box.width > 120
                                        anchors { fill: parent; topMargin: 74; leftMargin: 4; rightMargin: 4; bottomMargin: 4 }
                                        Repeater {
                                            model: inner.visible
                                                ? page.layout(page.groupsOf(page.path.concat([box.info.name]), controller.holdings, page.levels),
                                                              inner.width, inner.height)
                                                : []
                                            delegate: Rectangle {
                                                id: sub
                                                required property var modelData
                                                x: modelData.x + 1
                                                y: modelData.y + 1
                                                width: Math.max(0, modelData.w - 2)
                                                height: Math.max(0, modelData.h - 2)
                                                radius: Theme.dark ? 5 : 1
                                                color: Qt.rgba(Theme.textOnAccent.r, Theme.textOnAccent.g, Theme.textOnAccent.b, 0.16)
                                                border.color: Qt.rgba(Theme.textOnAccent.r, Theme.textOnAccent.g, Theme.textOnAccent.b, 0.3)
                                                clip: true
                                                Column {
                                                    x: 7; y: 5
                                                    width: sub.width - 14
                                                    visible: sub.height > 30 && sub.width > 60
                                                    Text {
                                                        width: parent.width
                                                        text: sub.modelData.box.name
                                                        elide: Text.ElideRight
                                                        font.pixelSize: 12
                                                        font.bold: true
                                                        color: Theme.textOnAccent
                                                    }
                                                    Text {
                                                        visible: sub.height > 48
                                                        text: page.shortMoney(sub.modelData.box.value)
                                                        font.pixelSize: 11
                                                        color: Theme.textOnAccent
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // The level on screen: its total and its boxes as rows.
                        ColumnLayout {
                            Layout.fillHeight: true
                            Layout.preferredWidth: 2
                            Layout.fillWidth: true
                            spacing: 4

                            Text {
                                text: page.path.length > 0 ? page.path.join(" · ") : qsTr("The whole portfolio")
                                font.pixelSize: 12
                                font.bold: true
                                color: Theme.overlay0
                            }
                            Text {
                                text: page.shortMoney(page.boxesTotal)
                                font.pixelSize: 28
                                font.bold: true
                                font.family: Theme.displayFamily
                                color: Theme.text
                            }
                            Repeater {
                                model: page.boxes
                                delegate: TableRow {
                                    id: boxRow
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 30
                                    striped: false

                                    HoverHandler { cursorShape: boxRow.modelData.leaf ? Qt.ArrowCursor : Qt.PointingHandCursor }
                                    TapHandler {
                                        enabled: !boxRow.modelData.leaf
                                        onTapped: page.path = page.path.concat([boxRow.modelData.name])
                                    }
                                    RowLayout {
                                        anchors { fill: parent; leftMargin: 8; rightMargin: 4 }
                                        spacing: 8
                                        Rectangle { width: 10; height: 10; radius: 2; color: boxRow.modelData.color }
                                        Text {
                                            Layout.fillWidth: true
                                            text: boxRow.modelData.name
                                            elide: Text.ElideRight
                                            font.pixelSize: 13
                                            color: Theme.text
                                        }
                                        Text {
                                            Layout.preferredWidth: 70
                                            horizontalAlignment: Text.AlignRight
                                            text: page.shortMoney(boxRow.modelData.value)
                                            font.pixelSize: 13
                                            color: Theme.text
                                        }
                                        Text {
                                            Layout.preferredWidth: 46
                                            horizontalAlignment: Text.AlignRight
                                            text: page.percent(boxRow.modelData.value, page.boxesTotal)
                                            font.pixelSize: 13
                                            color: Theme.overlay0
                                        }
                                        Text {
                                            Layout.preferredWidth: 60
                                            horizontalAlignment: Text.AlignRight
                                            text: page.signedPercent(boxRow.modelData.value - boxRow.modelData.invested, boxRow.modelData.invested)
                                            font.pixelSize: 13
                                            color: boxRow.modelData.value >= boxRow.modelData.invested ? Theme.green : Theme.red
                                        }
                                    }
                                }
                            }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }

            // ── Monthly performance, and the accounts ────────────────────────
            GridLayout {
                Layout.fillWidth: true
                columns: width > 1100 ? 2 : 1
                columnSpacing: 20
                rowSpacing: 20

                ChartCard {
                    objectName: "monthlyHeat"
                    visible: controller.holdings.length > 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 3
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: heat.implicitHeight + 70
                    title: qsTr("Performance of each month, new money left out")
                    info: qsTr("How each month went, whatever the money that you added or took out. \"12 M\" chains the 12 months.")
                    method: qsTr("gain of the month ÷ (value at its start + new money of the month, when it is above 0).")

                    GridLayout {
                        id: heat
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        columns: controller.monthLabels.length + 2
                        columnSpacing: 3
                        rowSpacing: 3

                        Item { Layout.preferredWidth: 90; Layout.preferredHeight: 1 }
                        Repeater {
                            model: controller.monthLabels
                            delegate: Text {
                                required property string modelData
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: modelData
                                font.pixelSize: 11
                                color: Theme.overlay0
                            }
                        }
                        Text {
                            Layout.preferredWidth: 60
                            horizontalAlignment: Text.AlignRight
                            text: qsTr("12 M")
                            font.pixelSize: 11
                            color: Theme.overlay0
                        }

                        Repeater {
                            model: controller.monthlyRows
                            delegate: Repeater {
                                id: heatRow
                                required property var modelData
                                model: heatRow.modelData.values.length + 2
                                delegate: Item {
                                    id: heatCell
                                    required property int index
                                    readonly property bool first: index === 0
                                    readonly property bool last: index === heatRow.modelData.values.length + 1
                                    readonly property real pct: first || last ? 0 : heatRow.modelData.values[index - 1]
                                    Layout.fillWidth: !first && !last
                                    Layout.preferredWidth: first ? 90 : (last ? 60 : 40)
                                    Layout.preferredHeight: 28

                                    Text {
                                        visible: heatCell.first
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width
                                        text: heatRow.modelData.name
                                        elide: Text.ElideRight
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: Theme.text
                                    }
                                    Rectangle {
                                        visible: !heatCell.first && !heatCell.last
                                        anchors.fill: parent
                                        radius: Theme.dark ? 6 : 2
                                        color: heatCell.pct >= 0
                                            ? Qt.rgba(Theme.green.r, Theme.green.g, Theme.green.b, Math.min(0.6, 0.12 + heatCell.pct * 0.12))
                                            : Qt.rgba(Theme.red.r, Theme.red.g, Theme.red.b, Math.min(0.6, 0.12 - heatCell.pct * 0.12))
                                        Text {
                                            anchors.centerIn: parent
                                            text: (heatCell.pct > 0 ? "+" : (heatCell.pct < 0 ? "−" : ""))
                                                + Number(Math.abs(heatCell.pct)).toLocaleString(Qt.locale(), "f", 1)
                                            font.pixelSize: 11
                                            font.bold: true
                                            color: Theme.text
                                        }
                                    }
                                    Text {
                                        visible: heatCell.last
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width
                                        horizontalAlignment: Text.AlignRight
                                        text: heatRow.modelData.yearText
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: heatRow.modelData.tone < 0 ? Theme.red : Theme.green
                                    }
                                }
                            }
                        }
                    }
                }

                ChartCard {
                    objectName: "accounts"
                    visible: controller.holdings.length > 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 2
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: accountTable.implicitHeight + 60
                    title: qsTr("By account")

                    DataTable {
                        id: accountTable
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        rows: controller.accountRows
                        clickable: controller.accountNames.length > 1
                        fillMinimum: 90
                        columns: [
                            { title: qsTr("Account"), role: "name", width: 0, bold: true },
                            { title: qsTr("Value"), role: "valueText", width: 100, align: "right", bold: true },
                            { title: qsTr("Gain"), role: "gainText", width: 140, align: "right", toneRole: "tone",
                              info: qsTr("What the account gained or lost since the first buy, with the units already sold."),
                              method: qsTr("value − money invested. In %: gain ÷ money invested; no % when the sells gave back more than the buys cost.") },
                            { title: qsTr("Share"), role: "shareText", width: 60, align: "right",
                              info: qsTr("The weight of the account in the portfolio."),
                              method: qsTr("value of the account ÷ value of the accounts shown.") }
                        ]
                        // A click shows the account alone.
                        onRowClicked: (index, row) => {
                            const i = controller.accountNames.indexOf(row.name)
                            if (i >= 0)
                                controller.accountIndex = i
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
