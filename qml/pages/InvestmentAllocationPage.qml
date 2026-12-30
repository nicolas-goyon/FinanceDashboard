pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Investments → Asset Allocation ──────────────────────────────────────────
// How the value of the lines is shared today (AllocationController): the
// figures of the concentration, one bar with every line, four cards (type,
// location, sector, currencies), what a move of the euro changes, and the
// table of the lines. A click on a group of a card puts the other lines in the
// background, in the bar and in the table. The location, the sector and the
// risk currency of the lines are chosen in AssetProfileDialog.
Item {
    id: page

    signal closeRequested()

    AllocationController {
        id: allocation
        onFxChanged: page.fillChart()
    }

    Component.onCompleted: {
        allocation.refreshRates()
        page.fillChart()
    }

    // ── The chosen group ─────────────────────────────────────────────────────
    // The role of allocation.rows that the group is about ("" for no choice),
    // and the key of the group.
    property string chosenRole: ""
    property string chosenKey: ""

    function choose(role, key) {
        const same = page.chosenRole === role && page.chosenKey === key
        page.chosenRole = same ? "" : role
        page.chosenKey = same ? "" : key
    }
    function isDimmed(row) {
        return page.chosenRole.length > 0 && row[page.chosenRole] !== page.chosenKey
    }

    // ── Colours ──────────────────────────────────────────────────────────────
    // The colour of a type does not follow its value, so that it stays the same
    // with another account. From the fifth type on, the colour is grey.
    readonly property var palette: [Theme.groupDayToDay, Theme.groupSavings, Theme.groupInvestments, Theme.categoryFour]
    function typeColor(index) {
        return index >= 0 && index < page.palette.length ? page.palette[index] : Theme.overlay0
    }

    // ── The chart of the euro ────────────────────────────────────────────────
    // The rates behind the points, for the tool tips (the lines start at 100).
    property var chartRates: [[], [], [], []]
    function fillChart() {
        const lines = [euro0, euro1, euro2, euro3]
        const rates = []
        for (let k = 0; k < lines.length; ++k) {
            lines[k].clear()
            const points = allocation.fxPoints(k)
            for (const point of points)
                lines[k].append(point.t, point.index)
            rates.push(points.map(point => point.rate))
        }
        page.chartRates = rates
    }

    property string currencyRole: "risk"
    property bool currencyByCount: false

    AssetProfileDialog {
        id: profileDialog
        onSaved: {
            allocation.reload()
            allocation.refreshRates()
        }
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
                // No back arrow: the menu of the dock leads to the other pages of the section.
                group: qsTr("Portfolio")
                title: qsTr("Asset Allocation")
                onBackClicked: page.closeRequested()

                PillButton {
                    objectName: "classifyLines"
                    visible: allocation.hasLines
                    height: 36
                    text: qsTr("Classify the lines")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: profileDialog.openFor(-1)
                }
            }

            SelectBox {
                visible: allocation.accountNames.length > 1
                Layout.preferredWidth: 220
                model: allocation.accountNames
                currentIndex: allocation.accountIndex
                onActivated: {
                    page.choose("", "")
                    allocation.accountIndex = currentIndex
                }
            }

            EmptyState {
                visible: allocation.accountNames.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts "
                    + "→ Manage Accounts.")
            }
            EmptyState {
                visible: allocation.accountNames.length > 0 && !allocation.hasLines
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No line with a value in this account.")
            }

            // ── Lines to classify ───────────────────────────────────────────
            Rectangle {
                objectName: "classifyBanner"
                visible: allocation.unclassifiedCount > 0
                Layout.fillWidth: true
                implicitHeight: bannerRow.implicitHeight + 24
                radius: Theme.radiusControl
                color: Theme.warningBg
                border.color: Theme.warningBgStrong

                RowLayout {
                    id: bannerRow
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
                    spacing: 14
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("%n line(s) have no location, no sector or no risk currency yet. The app proposes "
                            + "values for the stocks linked online.", "", allocation.unclassifiedCount)
                        font.pixelSize: 14
                        color: Theme.text
                    }
                    PillButton {
                        text: qsTr("Classify")
                        onClicked: profileDialog.openFor(-1)
                    }
                }
            }

            KpiGrid {
                visible: allocation.hasLines
                Layout.fillWidth: true
                maxColumns: 5
                kpis: allocation.kpis
            }

            // ── Every line in one bar ───────────────────────────────────────
            ChartCard {
                visible: allocation.hasLines
                Layout.fillWidth: true
                implicitHeight: stripColumn.implicitHeight + 58
                title: qsTr("The portfolio, line by line")
                info: qsTr("One box a line. Its width is the weight of the line, and its colour is its type.")
                method: qsTr("value of the line ÷ value of all the lines.")

                ColumnLayout {
                    id: stripColumn
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    spacing: 10

                    Row {
                        id: strip
                        objectName: "allocationStrip"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 72
                        spacing: 2
                        readonly property real boxesWidth: Math.max(0, width - spacing * (allocation.rows.length - 1))

                        Repeater {
                            model: allocation.rows
                            delegate: Rectangle {
                                id: box
                                required property var modelData
                                width: strip.boxesWidth * box.modelData.share
                                height: strip.height
                                radius: width > 8 ? 3 : 0
                                color: page.typeColor(box.modelData.typeIndex)
                                opacity: page.isDimmed(box.modelData) ? 0.25 : 1
                                clip: true

                                Column {
                                    visible: box.width >= 64
                                    x: 6; y: 7
                                    width: box.width - 10
                                    spacing: 2
                                    Text {
                                        width: parent.width
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                        text: box.modelData.name
                                        font.pixelSize: box.width < 100 ? 12 : 13
                                        font.bold: true
                                        color: Theme.textOnAccent
                                    }
                                    Text {
                                        text: box.modelData.shareText
                                        font.pixelSize: 13
                                        color: Theme.textOnAccent
                                    }
                                }
                                HoverHandler { id: boxHover }
                                ToolTip.visible: boxHover.hovered
                                ToolTip.text: box.modelData.name + "\n" + box.modelData.shareText + " · "
                                    + box.modelData.valueText + "\n" + box.modelData.typeText
                            }
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 14
                        Repeater {
                            model: allocation.types
                            delegate: Legend {
                                required property var modelData
                                swatch: page.typeColor(modelData.typeIndex)
                                text: modelData.label
                            }
                        }
                    }
                }
            }

            // ── The four cards ──────────────────────────────────────────────
            GridLayout {
                id: cards
                visible: allocation.hasLines
                Layout.fillWidth: true
                columns: width >= 1160 ? 4 : (width >= 640 ? 2 : 1)
                uniformCellWidths: true
                columnSpacing: 16
                rowSpacing: 18

                AllocationCard {
                    objectName: "typeCard"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: qsTr("Type of asset")
                    info: page.groupInfo
                    method: page.groupMethod
                    groups: allocation.typeGroups
                    selectedKey: page.chosenRole === "category" ? page.chosenKey : undefined
                    onPicked: (key) => page.choose("category", key)
                }
                AllocationCard {
                    objectName: "regionCard"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: qsTr("Location")
                    info: page.groupInfo
                    method: page.groupMethod
                    groups: allocation.regionGroups
                    selectedKey: page.chosenRole === "region" ? page.chosenKey : undefined
                    onPicked: (key) => page.choose("region", key)
                }
                AllocationCard {
                    objectName: "sectorCard"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: qsTr("Sector")
                    info: page.groupInfo
                    method: page.groupMethod
                    groups: allocation.sectorGroups
                    selectedKey: page.chosenRole === "sector" ? page.chosenKey : undefined
                    onPicked: (key) => page.choose("sector", key)
                }
                AllocationCard {
                    objectName: "currencyCard"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: qsTr("Currencies")
                    info: qsTr("Risk: the currency of the companies that you hold. Price: the currency of the online price. "
                        + "An ETF of American stocks can have a price in euros and a risk in dollars.")
                    method: page.currencyByCount ? qsTr("lines of the group ÷ number of lines.") : page.groupMethod
                    groups: page.currencyRole === "risk" ? allocation.riskGroups : allocation.quoteGroups
                    byCount: page.currencyByCount
                    showGain: false
                    selectedKey: page.chosenRole === page.currencyRole ? page.chosenKey : undefined
                    onPicked: (key) => page.choose(page.currencyRole, key)

                    ChipGroup {
                        objectName: "currencyRoleChips"
                        Layout.fillWidth: true
                        model: [
                            { value: "risk", label: qsTr("Of the risk") },
                            { value: "quote", label: qsTr("Of the price") }
                        ]
                        current: page.currencyRole
                        onPicked: (value) => {
                            page.choose("", "")
                            page.currencyRole = value
                        }
                    }
                    ChipGroup {
                        objectName: "currencyCountChips"
                        Layout.fillWidth: true
                        model: [
                            { value: false, label: qsTr("By value") },
                            { value: true, label: qsTr("By number of lines") }
                        ]
                        current: page.currencyByCount
                        onPicked: (value) => page.currencyByCount = value
                    }
                }
            }

            // ── If the euro moves ───────────────────────────────────────────
            GridLayout {
                visible: allocation.hasLines && allocation.inEuros
                Layout.fillWidth: true
                columns: width >= 1160 && allocation.hasExposure ? 2 : 1
                columnSpacing: 24
                rowSpacing: 18

                ChartCard {
                    objectName: "euroMoves"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 17
                    Layout.fillHeight: true
                    implicitHeight: fxColumn.implicitHeight + 58
                    title: qsTr("If the euro moves")
                    info: qsTr("What the exchange rate alone changes in your portfolio: the assets keep their price in their own currency.")

                    ColumnLayout {
                        id: fxColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 14

                        Text {
                            visible: !allocation.hasExposure
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: allocation.unclassifiedCount > 0
                                ? qsTr("No line has a risk in another currency yet. Classify the lines to see it.")
                                : qsTr("No line has a risk in another currency than the euro.")
                            font.pixelSize: 14
                            color: Theme.overlay0
                        }
                        KpiGrid {
                            visible: allocation.hasExposure
                            Layout.fillWidth: true
                            minimumCardWidth: 170
                            kpis: allocation.fxKpis
                        }
                        Flow {
                            visible: allocation.hasExposure
                            Layout.fillWidth: true
                            spacing: 24
                            Row {
                                spacing: 10
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Move of the euro")
                                    font.pixelSize: 13
                                    color: Theme.overlay0
                                }
                                ValueSlider {
                                    objectName: "euroSlider"
                                    width: 200
                                    from: 1
                                    to: 25
                                    stepSize: 1
                                    value: allocation.movePercent
                                    onMoved: allocation.movePercent = Math.round(value)
                                    Accessible.name: qsTr("Move of the euro")
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 56
                                    text: "± " + allocation.movePercent + " %"
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: Theme.text
                                }
                            }
                            Row {
                                spacing: 10
                                height: Theme.controlHeight
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Already passed over")
                                    font.pixelSize: 13
                                    color: Theme.overlay0
                                }
                                ChipGroup {
                                    objectName: "euroPeriodChips"
                                    anchors.verticalCenter: parent.verticalCenter
                                    model: [
                                        { value: -1, label: qsTr("this year") },
                                        { value: 30, label: qsTr("1 month") },
                                        { value: 91, label: qsTr("3 months") },
                                        { value: 365, label: qsTr("1 year") }
                                    ]
                                    current: allocation.fxDays
                                    onPicked: (value) => allocation.fxDays = value
                                }
                            }
                        }
                        DataTable {
                            visible: allocation.hasExposure
                            Layout.fillWidth: true
                            fillMinimum: 120
                            rows: allocation.fxRows
                            columns: [
                                { title: qsTr("Currency"), role: "currency", width: 120, bold: true },
                                { title: qsTr("Lines"), role: "linesText", width: 0, muted: true },
                                { title: qsTr("Exposed"), role: "valueText", width: 80, align: "right" },
                                { title: qsTr("Euro +%1 %").arg(allocation.movePercent), role: "upText", width: 85, align: "right", toneRole: "upTone" },
                                { title: qsTr("Euro −%1 %").arg(allocation.movePercent), role: "downText", width: 85, align: "right", toneRole: "downTone" },
                                { title: qsTr("Euro, period"), role: "changeText", width: 90, align: "right" },
                                { title: qsTr("Passed"), role: "pastText", width: 80, align: "right", toneRole: "pastTone" }
                            ]
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                            text: allocation.fxNotes.join("\n")
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }
                    }
                }

                ChartCard {
                    objectName: "euroChart"
                    visible: allocation.hasExposure
                    Layout.fillWidth: true
                    Layout.preferredWidth: 10
                    Layout.fillHeight: true
                    implicitHeight: 380
                    title: qsTr("The euro against your currencies")
                    info: qsTr("A line that goes down: the euro loses value, and your assets in this currency are worth more in euros.")
                    method: qsTr("euro rate of the day ÷ euro rate at the start × 100.")

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 8

                        Text {
                            visible: allocation.fxSeries.length === 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: allocation.fxRunning ? qsTr("Reading the rates…") : qsTr("The euro rates are not available now.")
                            font.pixelSize: 14
                            color: Theme.overlay0
                        }
                        Flow {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 14
                            Repeater {
                                model: allocation.fxSeries
                                delegate: Legend {
                                    required property var modelData
                                    required property int index
                                    swatch: page.palette[index]
                                    text: qsTr("%1: %2 (%3)").arg(modelData.label).arg(modelData.rateText).arg(modelData.changeText)
                                }
                            }
                        }
                        GraphsView {
                            visible: allocation.fxSeries.length > 0
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            theme: ChartTheme {}

                            axisX: DateTimeAxis {
                                gridVisible: false
                                subGridVisible: false
                                min: new Date(allocation.fxMinTimeMs)
                                max: new Date(allocation.fxMaxTimeMs)
                                labelFormat: "yyyy-MM-dd"
                                labelDelegate: Component { DateAxisLabel { displayFormat: allocation.fxDays > 100 ? "MMM yy" : "dd/MM" } }
                            }
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: allocation.fxMin
                                max: allocation.fxMax
                                labelFormat: "%.2f"
                                labelDelegate: Component { MoneyAxisLabel { decimals: 1 } }
                            }

                            LineSeries { id: euro0; color: page.palette[0]; width: 2; pointDelegate: Component { EuroPoint { series: 0 } } }
                            LineSeries { id: euro1; color: page.palette[1]; width: 2; pointDelegate: Component { EuroPoint { series: 1 } } }
                            LineSeries { id: euro2; color: page.palette[2]; width: 2; pointDelegate: Component { EuroPoint { series: 2 } } }
                            LineSeries { id: euro3; color: page.palette[3]; width: 2; pointDelegate: Component { EuroPoint { series: 3 } } }
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: allocation.fxDatesText
                            font.pixelSize: 12
                            color: Theme.overlay0
                        }
                    }
                }
            }

            // ── The lines ───────────────────────────────────────────────────
            ChartCard {
                visible: allocation.hasLines
                Layout.fillWidth: true
                implicitHeight: linesTable.implicitHeight + 58
                title: qsTr("Lines")

                DataTable {
                    id: linesTable
                    objectName: "allocationTable"
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    rows: allocation.rows
                    rowDimmed: (row) => page.isDimmed(row)
                    columns: [
                        { title: qsTr("Asset"), role: "name", width: 0, bold: true },
                        { title: qsTr("Type"), role: "typeText", width: 110, muted: true },
                        { title: qsTr("Location"), role: "regionText", width: 150, muted: true },
                        { title: qsTr("Sector"), role: "sectorText", width: 150, muted: true },
                        { title: qsTr("Value"), role: "valueText", width: 110, align: "right" },
                        { title: qsTr("Share"), role: "shareText", width: 70, align: "right", bold: true,
                          info: qsTr("The weight of the line in the total."),
                          method: qsTr("value of the line ÷ value of all the lines.") },
                        { title: qsTr("Cost"), role: "costText", width: 110, align: "right", muted: true,
                          info: qsTr("What the units that you still hold cost you, with the buying fees."),
                          method: qsTr("units held × average cost of a unit.") },
                        { title: qsTr("Unrealized"), role: "gainText", width: 110, align: "right", toneRole: "tone",
                          info: qsTr("What you would gain or lose if you sold the line at the last known price."),
                          method: qsTr("value − cost. In %: gain ÷ cost.") },
                        { title: qsTr("%"), role: "gainPctText", width: 80, align: "right", toneRole: "tone" }
                    ]
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    readonly property string groupInfo: qsTr("The weight of each group, its value and its unrealized gain. A click on a group shows its lines in the bar and in the table.")
    readonly property string groupMethod: qsTr("value of the group ÷ value of all the lines.")

    component Legend: Row {
        id: legend
        property color swatch
        property string text: ""
        spacing: 6
        Rectangle { width: 10; height: 10; radius: 2; anchors.verticalCenter: parent.verticalCenter; color: legend.swatch }
        Text { text: legend.text; textFormat: Text.PlainText; font.pixelSize: 13; color: Theme.overlay0 }
    }

    component EuroPoint: HoverPoint {
        property int series: 0
        seriesName: allocation.fxSeries.length > series ? allocation.fxSeries[series].label : ""
        overrideValues: page.chartRates[series]
        suffix: ""
        decimals: 4
        dateFormat: "d MMM yyyy"
    }
}
