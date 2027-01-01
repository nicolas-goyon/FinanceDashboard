pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Savings — PROJECT.md page 3 ───────────────────────────────────────────────
// Tiles of different sizes: the total and its line · the share of each account ·
// the three other figures · a tile for each account · balances · gains per year.
// From the savings accounts of the net worth (#211).

Item {
    id: page

    // A new account of the kind "savings" (the form of Manage Accounts).
    signal newAccountRequested(string kind)
    // A click on an account opens its tab (SavingsAccountPage).
    signal accountRequested(int accountId)

    SavingsController { id: controller }

    // The width of the tiles: three on the first row, or two with the figures
    // under them, or one.
    readonly property real contentWidth: scroll.availableWidth - 40
    readonly property bool wide: contentWidth >= 1000
    readonly property bool narrow: contentWidth < 620
    readonly property real gap: 16

    // The colour of an account. A second account with the same colour has it
    // lighter (darker in the dark theme), so that the slices and the lines stay apart.
    function accountColor(entry) {
        if (!entry || !entry.color)
            return Theme.surface1
        const factor = 1 + 0.35 * entry.shade
        const color = Theme.adapt(entry.color)
        return Theme.dark ? Qt.darker(color, factor) : Qt.lighter(color, factor)
    }
    // The name and colour of slot i (controller.seriesSlots). An unused slot
    // has an empty name: its line is hidden.
    function slotName(i) {
        return i < controller.seriesSlots.length ? controller.seriesSlots[i].name : ""
    }
    function slotColor(i) {
        return page.accountColor(controller.seriesSlots[i])
    }

    function fill() {
        const t = controller.timestamps()
        const lines = [line0, line1, line2, line3, line4, line5]
        for (let k = 0; k < lines.length; k++) {
            lines[k].clear()
            const v = controller.accountValues(k)
            for (let i = 0; i < v.length; i++)
                lines[k].append(t[i], v[i])
        }
        comparedLine.fill(controller.comparedPoints(), "value")
        for (const series of [totalLine, totalTop, totalBase])
            series.clear()
        const total = controller.totalValues()
        for (let m = 0; m < total.length; m++) {
            totalLine.append(t[m], total[m])
            totalTop.append(t[m], total[m])
            totalBase.append(t[m], controller.totalMin)
        }
        page.fillShares()
    }
    function fillShares() {
        shares.setSlices(controller.slices.map(
            (slice) => ({ label: slice.label, value: slice.value, color: page.accountColor(slice) })))
    }
    Connections {
        target: Theme
        function onDarkChanged() { page.fillShares() }
    }

    component MonthAxis: DateTimeAxis {
        gridVisible: false
        subGridVisible: false
        min: new Date(controller.minTimeMs)
        max: new Date(controller.maxTimeMs)
        // Four parts (3 months for a year): in half a page, more labels overlap.
        // Fewer at the start of the year, or a month shows twice.
        tickInterval: Math.max(1, Math.min(4, controller.monthCount - 1))
        // Month names in the language of the app (DateAxisLabel).
        labelFormat: "yyyy-MM-dd HH:mm"
        labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
    }
    component AccountLine: LineSeries {
        id: accountLine
        required property int slot
        name: page.slotName(slot)
        visible: name.length > 0
        color: page.slotColor(slot)
        width: 2
        pointDelegate: Component { HoverPoint { seriesName: accountLine.name; pointColor: accountLine.color } }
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
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                title: qsTr("Savings")
                PillButton {
                    objectName: "newSavingsAccount"
                    height: 36
                    text: qsTr("+ Savings account")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.newAccountRequested("savings")
                }
            }

            EmptyState {
                visible: !controller.hasData
                message: qsTr("No savings account in your net worth yet. Add one here, or in Accounts → Manage Accounts.")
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

            // ── The total, the shares, the figures ────────────────────────────
            GridLayout {
                visible: controller.hasData
                Layout.fillWidth: true
                columns: page.wide ? 3 : page.narrow ? 1 : 2
                columnSpacing: page.gap
                rowSpacing: page.gap

                ChartCard {
                    objectName: "savingsTotal"
                    Layout.fillWidth: true
                    Layout.preferredWidth: page.contentWidth * 5 / 12
                    implicitHeight: 310

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 2
                        InfoLabel {
                            Layout.fillWidth: true
                            text: qsTr("Total Savings").toUpperCase()
                            info: controller.total.info || ""
                            method: controller.total.method || ""
                            font.pixelSize: 12
                            font.bold: true
                            font.letterSpacing: 0.6
                        }
                        Text {
                            Layout.fillWidth: true
                            text: controller.total.valueText || ""
                            fontSizeMode: Text.HorizontalFit
                            minimumPixelSize: 20
                            font.pixelSize: 38
                            font.bold: true
                            font.family: Theme.displayFamily
                            color: Theme.text
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 4
                            Text {
                                text: controller.total.changeText || ""
                                font.pixelSize: 13
                                color: controller.total.changeTone > 0 ? Theme.green
                                     : controller.total.changeTone < 0 ? Theme.red : Theme.overlay0
                            }
                            Text { text: controller.total.sub || ""; font.pixelSize: 13; color: Theme.overlay0 }
                            Text {
                                objectName: "totalCompared"
                                visible: text.length > 0
                                width: parent.width // on its own line
                                elide: Text.ElideRight
                                text: controller.total.comparedText || ""
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }
                        }
                        GraphsView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            theme: ChartTheme {}
                            axisX: MonthAxis {}
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: controller.totalMin
                                max: controller.totalMax
                                tickInterval: controller.totalStep
                                labelFormat: "%.0f"
                                labelDelegate: Component { MoneyAxisLabel {} }
                            }
                            AreaSeries {
                                color: Theme.blueArea
                                borderWidth: 0
                                upperSeries: LineSeries { id: totalTop }
                                lowerSeries: LineSeries { id: totalBase }
                            }
                            LineSeries {
                                id: totalLine
                                color: Theme.groupDayToDay
                                width: 2
                                pointDelegate: Component { HoverPoint { seriesName: qsTr("Total Savings"); pointColor: Theme.groupDayToDay } }
                            }
                            ComparedLine { id: comparedLine; label: controller.comparedText }
                        }
                    }
                }

                ChartCard {
                    objectName: "savingsShares"
                    Layout.fillWidth: true
                    Layout.preferredWidth: page.contentWidth * 4 / 12
                    implicitHeight: 310
                    title: qsTr("Distribution")
                    info: qsTr("The part of each account in your savings. Click a part to see its balance.")
                    method: qsTr("balance of the account ÷ total savings.")

                    DonutChart { id: shares; anchors.fill: parent }
                }

                GridLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: page.contentWidth * 3 / 12
                    Layout.columnSpan: page.wide || page.narrow ? 1 : 2
                    Layout.alignment: Qt.AlignTop
                    columns: page.wide || page.narrow ? 1 : 3
                    columnSpacing: page.gap
                    rowSpacing: page.wide ? 11 : page.gap
                    Repeater {
                        model: controller.kpis
                        delegate: KpiCard {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: Math.max(page.wide ? 96 : 0, implicitHeight)
                            label: modelData.label
                            value: modelData.value
                            sub: modelData.sub
                            info: modelData.info
                            method: modelData.method
                            valueColor: modelData.color
                        }
                    }
                }
            }

            // ── The accounts ──────────────────────────────────────────────────
            // Every savings account, also outside the net worth. As many tiles
            // on a row as have 210 px. The rows are even: 6 tiles are 3 and 3,
            // not 5 and 1.
            GridLayout {
                id: tiles
                objectName: "savingsAccounts"
                visible: controller.accountRows.length > 0
                Layout.fillWidth: true
                readonly property int fit: Math.max(1, Math.floor((page.contentWidth + page.gap) / (210 + page.gap)))
                readonly property int count: controller.accountRows.length
                columns: Math.max(1, Math.ceil(count / Math.max(1, Math.ceil(count / fit))))
                columnSpacing: page.gap
                rowSpacing: page.gap
                uniformCellWidths: true
                Repeater {
                    model: controller.accountRows
                    delegate: SavingsAccountTile {
                        required property var modelData
                        objectName: "savingsAccountRow_" + modelData.accountId
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        account: modelData
                        accent: page.accountColor(modelData)
                        onClicked: page.accountRequested(modelData.accountId)
                    }
                }
            }

            // ── Balances over time, gains per year ────────────────────────────
            GridLayout {
                visible: controller.hasData
                Layout.fillWidth: true
                columns: page.contentWidth >= 760 ? 2 : 1
                columnSpacing: page.gap
                rowSpacing: page.gap
                uniformCellWidths: true

                ChartCard {
                    Layout.fillWidth: true
                    implicitHeight: 290
                    title: qsTr("Balance over time — per account (€)")
                    info: qsTr("The balance of the six savings accounts of your net worth that hold the most.")
                    method: qsTr("the balance at the end of each month, and the balance of today for the current month.")

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 4
                        ChartLegend {
                            entries: controller.seriesSlots.filter((slot) => slot.name.length > 0)
                                .map((slot) => ({ label: slot.name, color: page.accountColor(slot) }))
                        }
                        GraphsView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            theme: ChartTheme {}
                            axisX: MonthAxis {}
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: 0
                                max: controller.balanceMax
                                labelFormat: "%.0f"
                                labelDelegate: Component { MoneyAxisLabel {} }
                            }

                            // Six static lines (the accounts with the highest
                            // balance); filled by page.fill().
                            AccountLine { id: line0; slot: 0 }
                            AccountLine { id: line1; slot: 1 }
                            AccountLine { id: line2; slot: 2 }
                            AccountLine { id: line3; slot: 3 }
                            AccountLine { id: line4; slot: 4 }
                            AccountLine { id: line5; slot: 5 }
                        }
                    }
                }

                ChartCard {
                    Layout.fillWidth: true
                    implicitHeight: 290
                    title: qsTr("Gains per year (€)")
                    info: qsTr("What all the savings accounts of your net worth earned (or lost) each year.")
                    method: qsTr("Interest: the credits of the year whose category, name or description says \"interest\". Valuations: the part of the valuations that no operation explains, in the year of the valuation.")

                    HistoryBarChart {
                        id: gainsChart
                        anchors.fill: parent
                        labels: controller.yearLabels
                        // The first series always keeps its place: with no row of
                        // interest, the valuations are the first.
                        readonly property bool hasInterest: controller.yearInterest.some(value => value !== 0)
                        firstLabel: gainsChart.hasInterest ? qsTr("Interest") : qsTr("Valuations")
                        firstValues: gainsChart.hasInterest ? controller.yearInterest : controller.yearValuationGains
                        firstColor: gainsChart.hasInterest ? Theme.green : Theme.blue
                        secondLabel: qsTr("Valuations")
                        secondValues: gainsChart.hasInterest ? controller.yearValuationGains : []
                        secondColor: Theme.blue
                        signedValues: true
                        decimals: 2
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
