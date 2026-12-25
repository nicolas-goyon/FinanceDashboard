pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Investments → Look back ──────────────────────────────────────────────────
// The investments against an index with the same money (RetrospectiveController,
// calc/Retrospective.h), over the whole history or a chosen period: a verdict,
// the three ways to invest, their value and their return over time, each year,
// where the gap comes from, and each buy. Under 12 months of average age
// the page gives no verdict. Read only. It reads the prices of the index each
// time it opens.
Item {
    id: page

    readonly property bool wide: scroll.availableWidth >= 1100
    // Wide enough for the table of the buys next to the lines.
    readonly property bool sideBySide: scroll.availableWidth >= 1480
    readonly property bool narrow: scroll.availableWidth < 720

    // You, the index, the regular investor: also the colours of the lines.
    readonly property var wayColors: [Theme.groupDayToDay, Theme.groupSavings, Theme.groupInvestments]

    readonly property var wayEntries:
        controller.ways.map((way, i) => ({ label: way.name, color: page.wayColors[i] }))

    // The buys in the table before "Show all the buys".
    readonly property int fewBuys: 8
    property bool allBuys: false

    RetrospectiveController {
        id: controller
        onChanged: page.fill()
    }

    // The online prices of the linked assets first, as on the other pages.
    OnlineHistoryController {
        id: onlineHistory
        onUpdated: controller.reload()
    }

    function toneColor(tone) {
        return tone > 0 ? Theme.green : (tone < 0 ? Theme.red : Theme.text)
    }

    function fill() {
        investedLine.clear()
        regularLine.clear()
        indexLine.clear()
        yourLine.clear()
        for (const point of controller.points()) {
            investedLine.append(point.time, point.invested)
            regularLine.append(point.time, point.regular)
            indexLine.append(point.time, point.index)
            yourLine.append(point.time, point.you)
        }
        regularReturnLine.clear()
        indexReturnLine.clear()
        yourReturnLine.clear()
        for (const point of controller.returnPoints()) {
            regularReturnLine.append(point.time, point.regular)
            indexReturnLine.append(point.time, point.index)
            yourReturnLine.append(point.time, point.you)
        }
    }

    // Goes down to the chart of the returns.
    function showReturns() {
        const view = scrollMove.view
        const place = returnCard.mapToItem(view.contentItem, 0, 0).y
        scrollMove.to = Math.max(0, Math.min(place - 12, view.contentHeight - view.height))
        scrollMove.restart()
    }

    NumberAnimation {
        id: scrollMove
        readonly property Flickable view: scroll.contentItem as Flickable
        target: view
        property: "contentY"
        duration: 350
        easing.type: Easing.OutCubic
    }

    Component.onCompleted: {
        controller.reload()
        onlineHistory.refresh()
    }

    component ChartPoint: HoverPoint {
        suffix: " " + controller.currencySymbol
        dateFormat: "d MMM yyyy"
    }

    component ReturnPoint: HoverPoint {
        suffix: " %"
        decimals: 1
        dateFormat: "d MMM yyyy"
    }

    // The names and the colours of the lines of a chart: [{ label, color }].
    component Legend: Flow {
        id: legend
        property var entries: []
        Layout.fillWidth: true
        spacing: 16
        Repeater {
            model: legend.entries
            delegate: Row {
                id: legendItem
                required property var modelData
                spacing: 6
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14; height: 4; radius: 2
                    color: legendItem.modelData.color
                }
                Text { text: legendItem.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
            }
        }
    }

    component Note: ColumnLayout {
        id: note
        property string title: ""
        property string text: ""
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        spacing: 4
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: note.title
            font.pixelSize: 14
            font.bold: true
            color: Theme.text
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: note.text
            font.pixelSize: 14
            color: Theme.subtext0
        }
    }

    // The index or the regular investor against the user, and what it bought.
    FormDialog {
        id: wayDialog
        objectName: "wayDialog"
        property int wayIndex: 1
        readonly property var way: controller.ways[wayDialog.wayIndex] ?? null
        preferredWidth: 720
        dialogTitle: way ? qsTr("%1, against you").arg(way.name) : ""
        cancelVisible: false
        saveText: qsTr("Close")
        onSaveClicked: close()

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: wayDialog.way ? wayDialog.way.info : ""
            font.pixelSize: 14
            color: Theme.subtext0
        }
        DataTable {
            objectName: "compareTable"
            Layout.fillWidth: true
            rows: wayDialog.way?.compareRows ?? []
            columns: [
                { title: "", role: "label", width: 0 },
                { title: wayDialog.way?.name ?? "", role: "theirText", width: 150, align: "right" },
                { title: qsTr("You"), role: "yourText", width: 120, align: "right" },
                { title: qsTr("Difference"), role: "gapText", width: 120, align: "right", bold: true }
            ]
            fillMinimum: 170
        }
        Text {
            Layout.fillWidth: true
            Layout.topMargin: 6
            text: qsTr("What it bought")
            font.pixelSize: 15
            font.bold: true
            color: Theme.text
        }
        DataTable {
            objectName: "stepTable"
            Layout.fillWidth: true
            rows: wayDialog.way?.stepRows ?? []
            columns: [
                { title: qsTr("Date"), role: "dateText", width: 0 },
                { title: qsTr("Amount"), role: "amountText", width: 120, align: "right" },
                { title: qsTr("Price of the index"), role: "priceText", width: 140, align: "right", muted: true },
                { title: qsTr("Worth today"), role: "todayText", width: 130, align: "right" }
            ]
            fillMinimum: 100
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
                title: qsTr("Look back")
            }

            Flow {
                Layout.fillWidth: true
                spacing: 12

                SelectBox {
                    objectName: "accountBox"
                    visible: controller.accountNames.length > 1
                    width: 220
                    model: controller.accountNames
                    currentIndex: controller.accountIndex
                    onActivated: controller.accountIndex = currentIndex
                }
                Text {
                    height: Theme.controlHeight
                    verticalAlignment: Text.AlignVCenter
                    text: qsTr("Compare with")
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
                ChipGroup {
                    objectName: "indexChips"
                    // In the middle of the select box.
                    topPadding: 7
                    model: controller.indexOptions
                    current: controller.indexIndex
                    onPicked: (value) => controller.indexIndex = value
                }
            }
            Flow {
                visible: controller.hasBuys
                Layout.fillWidth: true
                spacing: 12

                Text {
                    height: Theme.controlHeight
                    verticalAlignment: Text.AlignVCenter
                    text: qsTr("Period")
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
                ChipGroup {
                    objectName: "periodChips"
                    topPadding: 7
                    model: controller.periodOptions
                    current: controller.period
                    onPicked: (value) => controller.period = value
                }
                DateField {
                    objectName: "startField"
                    visible: controller.ownPeriod
                    width: 190
                    labelWidth: 0
                    onVisibleChanged: if (visible) text = controller.startText
                    // A date that is not complete changes nothing.
                    onTextChanged: if (visible) controller.startText = text
                }
            }
            Text {
                objectName: "periodText"
                visible: controller.hasBuys
                Layout.fillWidth: true
                Layout.topMargin: -8
                wrapMode: Text.WordWrap
                text: controller.periodText
                font.pixelSize: 14
                color: Theme.overlay0
            }

            EmptyState {
                visible: controller.accountNames.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts "
                    + "→ Manage Accounts.")
            }
            EmptyState {
                visible: controller.accountNames.length > 0 && !controller.hasBuys
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No buy yet. Add the buys of the account on the My positions tab.")
            }
            EmptyState {
                visible: controller.running
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("Reading the prices of the index…")
            }
            ColumnLayout {
                visible: controller.errorText.length > 0
                Layout.fillWidth: true
                spacing: 10
                Text {
                    objectName: "errorText"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: controller.errorText
                    font.pixelSize: 15
                    color: Theme.yellow
                }
                PillButton {
                    text: qsTr("Try again")
                    variant: "neutral"
                    onClicked: controller.refresh()
                }
            }

            // ── The verdict ──────────────────────────────────────────────────
            GridLayout {
                visible: controller.hasResult
                Layout.fillWidth: true
                columns: page.wide ? 2 : 1
                columnSpacing: 40
                rowSpacing: 20

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 3
                    Layout.alignment: Qt.AlignTop
                    spacing: 8
                    Text {
                        objectName: "headline"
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
                        Layout.maximumWidth: 760
                        wrapMode: Text.WordWrap
                        // The names of the lines are texts of the user.
                        textFormat: Text.PlainText
                        text: controller.summary
                        font.pixelSize: 16
                        lineHeight: 1.25
                        color: Theme.subtext0
                    }
                }

                // The gap with the index, or the way to the first verdict.
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 2
                    Layout.alignment: Qt.AlignTop
                    spacing: 6

                    InfoLabel {
                        Layout.fillWidth: true
                        text: controller.tooEarly ? qsTr("Average age of your money")
                                                  : qsTr("Gap of the return a year with the index")
                        info: controller.tooEarly
                            ? qsTr("How long your money has been invested, on average. A large buy counts more than a small one.")
                            : qsTr("How much more or less than the index your money gave each year.")
                        method: controller.tooEarly
                            ? qsTr("sum of (money of each buy × its days until today) ÷ money of the buys.")
                            : qsTr("your return a year − return a year of the index at your dates. The parts of the "
                                + "scale change at −5, −1, +1 and +5 points.")
                    }

                    ColumnLayout {
                        visible: !controller.tooEarly
                        Layout.fillWidth: true
                        spacing: 4
                        Item {
                            id: scale
                            Layout.fillWidth: true
                            implicitHeight: 48
                            readonly property real mark: controller.gapPosition * width

                            Text {
                                x: Math.max(0, Math.min(scale.width - width, scale.mark - width / 2))
                                text: controller.gapText
                                font.pixelSize: 15
                                font.bold: true
                                color: Theme.text
                            }
                            Row {
                                y: 28
                                spacing: 2
                                Repeater {
                                    model: [
                                        { color: Theme.red, strength: 0.8 },
                                        { color: Theme.red, strength: 0.35 },
                                        { color: Theme.overlay0, strength: 0.3 },
                                        { color: Theme.green, strength: 0.35 },
                                        { color: Theme.green, strength: 0.8 }
                                    ]
                                    delegate: Rectangle {
                                        required property var modelData
                                        width: (scale.width - 8) / 5
                                        height: 12
                                        radius: 3
                                        color: modelData.color
                                        opacity: modelData.strength
                                    }
                                }
                            }
                            Rectangle {
                                x: scale.mark - 1.5
                                y: 23
                                width: 3
                                height: 22
                                radius: 1.5
                                color: Theme.text
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Repeater {
                                model: [
                                    { label: qsTr("clearly worse"), align: Text.AlignLeft },
                                    { label: qsTr("as the market"), align: Text.AlignHCenter },
                                    { label: qsTr("clearly better"), align: Text.AlignRight }
                                ]
                                delegate: Text {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    horizontalAlignment: modelData.align
                                    text: modelData.label
                                    font.pixelSize: 13
                                    color: Theme.overlay0
                                }
                            }
                        }
                        Text {
                            objectName: "gapNote"
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            wrapMode: Text.WordWrap
                            text: controller.gapNote
                            font.pixelSize: 14
                            color: Theme.subtext0
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: controller.fragile
                                ? qsTr("Your money has been invested for %1 on average: this verdict is still fragile. It is more solid from 3 years.").arg(controller.ageText)
                                : qsTr("Your money has been invested for %1 on average.").arg(controller.ageText)
                            font.pixelSize: 14
                            color: controller.fragile ? Theme.yellow : Theme.overlay0
                        }
                    }

                    Text {
                        objectName: "caution"
                        visible: controller.cautionText.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: controller.cautionText
                        font.pixelSize: 14
                        color: Theme.yellow
                    }

                    PillButton {
                        objectName: "returnButton"
                        visible: !controller.tooEarly
                        Layout.topMargin: 6
                        text: qsTr("See this return over time")
                        variant: "neutral"
                        fontSize: 14
                        onClicked: page.showReturns()
                    }

                    ColumnLayout {
                        visible: controller.tooEarly
                        Layout.fillWidth: true
                        spacing: 6
                        Text {
                            text: qsTr("%1 out of 12 months").arg(controller.ageText)
                            font.pixelSize: 15
                            font.bold: true
                            color: Theme.text
                        }
                        Rectangle {
                            id: track
                            Layout.fillWidth: true
                            implicitHeight: 12
                            radius: 6
                            color: Theme.surface0
                            Rectangle {
                                width: Math.max(track.height, track.width * controller.ageProgress)
                                height: track.height
                                radius: track.radius
                                color: Theme.blue
                            }
                        }
                    }
                }
            }

            Text {
                visible: controller.hasResult && controller.oldPricesText.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: controller.oldPricesText
                font.pixelSize: 14
                color: Theme.yellow
            }

            // ── The three ways ───────────────────────────────────────────────
            GridLayout {
                visible: controller.hasResult
                Layout.fillWidth: true
                columns: page.narrow ? 1 : 3
                columnSpacing: 24
                rowSpacing: 16

                Repeater {
                    model: controller.ways
                    delegate: ColumnLayout {
                        id: way
                        property bool selectableText: true // see TextSelectionLayer
                        required property var modelData
                        required property int index
                        // The index and the regular investor: against the user.
                        readonly property bool isReference: way.modelData.gapText !== undefined
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: 4

                        HoverHandler { enabled: way.isReference; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            enabled: way.isReference
                            gesturePolicy: TapHandler.ReleaseWithinBounds
                            onTapped: {
                                wayDialog.wayIndex = way.index
                                wayDialog.open()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle {
                                implicitWidth: 16; implicitHeight: 4; radius: 2
                                color: page.wayColors[way.index]
                            }
                            InfoLabel {
                                Layout.fillWidth: true
                                text: way.modelData.name
                                font.pixelSize: 15
                                font.bold: true
                                color: Theme.text
                                info: way.modelData.info
                                method: way.modelData.method
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: way.modelData.value
                            font.pixelSize: 28
                            font.bold: true
                            font.family: Theme.displayFamily
                            color: Theme.text
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                text: way.isReference ? way.modelData.gapText : way.modelData.gain
                                font.pixelSize: 14
                                font.bold: way.isReference
                                // Less than the user is not a loss: no colour.
                                color: way.isReference ? Theme.text : page.toneColor(way.modelData.tone)
                            }
                            Text {
                                visible: !controller.tooEarly
                                text: "· " + way.modelData.annual
                                font.pixelSize: 14
                                color: Theme.subtext0
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: way.modelData.detail
                            font.pixelSize: 14
                            color: Theme.overlay0
                        }
                        Text {
                            visible: way.isReference
                            text: qsTr("See the detail")
                            font.pixelSize: 14
                            font.bold: true
                            color: Theme.blue
                        }
                    }
                }
            }

            ChartCard {
                visible: controller.hasResult
                Layout.fillWidth: true
                implicitHeight: 400
                title: qsTr("The same money, three ways to invest it (%1)").arg(controller.currencySymbol)
                info: qsTr("What each way was worth over time, with the money of the sells not invested again.")
                method: qsTr("money invested: your new money only. Money moved from a line to another counts once.")

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 4

                    Legend {
                        entries: page.wayEntries.concat([{ label: qsTr("Money invested"), color: Theme.overlay0 }])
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
                            min: 0
                            max: controller.valueMax
                            labelFormat: "%.0f"
                            labelDelegate: Component { MoneyAxisLabel {} }
                        }

                        // Filled by page.fill(). The line of the user is the
                        // last one: it stays above the others.
                        LineSeries {
                            id: investedLine
                            name: qsTr("Money invested")
                            color: Theme.overlay0
                            width: 1.5
                            pointDelegate: Component { ChartPoint { seriesName: qsTr("Money invested") } }
                        }
                        LineSeries {
                            id: regularLine
                            name: qsTr("Regular investor")
                            color: page.wayColors[2]
                            width: 2
                            pointDelegate: Component { ChartPoint { seriesName: qsTr("Regular investor") } }
                        }
                        LineSeries {
                            id: indexLine
                            name: qsTr("Index at your dates")
                            color: page.wayColors[1]
                            width: 2
                            pointDelegate: Component { ChartPoint { seriesName: qsTr("Index at your dates") } }
                        }
                        LineSeries {
                            id: yourLine
                            name: qsTr("You")
                            color: page.wayColors[0]
                            width: 3
                            pointDelegate: Component { ChartPoint { seriesName: qsTr("You") } }
                        }
                    }
                }
            }

            // ── The return over time ─────────────────────────────────────────
            ChartCard {
                id: returnCard
                objectName: "returnCard"
                visible: controller.hasResult
                Layout.fillWidth: true
                implicitHeight: 440
                title: qsTr("Your return against the market, over time")
                info: qsTr("Where your line is above the one of the index, your lines did better than the index bought "
                    + "on the same days.")
                method: qsTr("return a year: the rate that gives the value of the date, from the date of each buy and "
                    + "sell. Gain for 100: gain up to the date ÷ money put in up to the date.")

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 6

                    ChipGroup {
                        objectName: "returnChips"
                        visible: controller.hasAnnualReturns
                        Layout.fillWidth: true
                        model: [
                            { value: true, label: qsTr("Return a year") },
                            { value: false, label: qsTr("Gain for 100 %1 put in").arg(controller.currencySymbol) }
                        ]
                        current: controller.annualReturns
                        onPicked: (value) => controller.annualReturns = value
                    }
                    Text {
                        objectName: "returnText"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: controller.returnText
                        font.pixelSize: 14
                        color: Theme.subtext0
                    }
                    Legend { entries: page.wayEntries }

                    GraphsView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        theme: ChartTheme {}

                        axisX: DateTimeAxis {
                            gridVisible: false
                            subGridVisible: false
                            min: new Date(controller.returnMinTimeMs)
                            max: new Date(controller.maxTimeMs)
                            labelFormat: "yyyy-MM-dd"
                            labelDelegate: Component {
                                DateAxisLabel {
                                    displayFormat: controller.maxTimeMs - controller.returnMinTimeMs < 90 * 86400000 ? "d MMM" : "MMM yy"
                                }
                            }
                        }
                        axisY: ValueAxis {
                            subGridVisible: false
                            lineVisible: false
                            min: controller.returnMin
                            max: controller.returnMax
                            labelFormat: "%.0f %%"
                        }

                        LineSeries {
                            id: regularReturnLine
                            name: qsTr("Regular investor")
                            color: page.wayColors[2]
                            width: 1.5
                            pointDelegate: Component { ReturnPoint { seriesName: qsTr("Regular investor") } }
                        }
                        LineSeries {
                            id: indexReturnLine
                            name: qsTr("Index at your dates")
                            color: page.wayColors[1]
                            width: 2
                            pointDelegate: Component { ReturnPoint { seriesName: qsTr("Index at your dates") } }
                        }
                        LineSeries {
                            id: yourReturnLine
                            name: qsTr("You")
                            color: page.wayColors[0]
                            width: 3
                            pointDelegate: Component { ReturnPoint { seriesName: qsTr("You") } }
                        }
                    }
                }
            }

            // ── Year by year ─────────────────────────────────────────────────
            ChartCard {
                visible: controller.hasResult && (!controller.tooEarly || controller.period !== 0)
                    && controller.yearRows.length > 0
                Layout.fillWidth: true
                implicitHeight: yearColumn.implicitHeight + 60
                title: qsTr("Year by year, against the index")
                info: qsTr("A good year for everybody is not a merit: what counts is the gap with the index over the same year.")

                ColumnLayout {
                    id: yearColumn
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    spacing: 8

                    Text {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: controller.yearsText
                        font.pixelSize: 14
                        color: Theme.subtext0
                    }
                    HistoryBarChart {
                        id: yearChart
                        objectName: "yearChart"
                        // The table is newest first, the chart oldest first.
                        readonly property var years: Array.from(controller.yearRows).reverse()
                        visible: yearChart.years.length > 1 && !yearChart.empty
                        Layout.fillWidth: true
                        Layout.preferredHeight: 220
                        labels: yearChart.years.map(year => year.yearLabel)
                        titles: yearChart.years.map(year => year.periodText)
                        firstLabel: qsTr("You")
                        firstValues: yearChart.years.map(year => year.yourPercent)
                        firstColor: page.wayColors[0]
                        secondLabel: qsTr("Index, your dates")
                        secondValues: yearChart.years.map(year => year.indexPercent)
                        secondColor: page.wayColors[1]
                        suffix: " %"
                        decimals: 1
                        signedValues: true
                        axisLabelFormat: "%.0f %%"
                        axisLabelDelegate: null
                    }
                    DataTable {
                        objectName: "yearTable"
                        Layout.fillWidth: true
                        rows: controller.yearRows
                        columns: [
                            { title: qsTr("Year"), role: "periodText", width: 0 },
                            { title: qsTr("You"), role: "yourText", width: 90, align: "right",
                              info: qsTr("What your lines gave during the year."),
                              method: qsTr("gain of the year ÷ average money at work in the year.") },
                            { title: qsTr("Index, your dates"), role: "indexText", width: 160, align: "right",
                              info: qsTr("What the index would have given to you during the year: your payments, on "
                                  + "your dates. It is not the performance of the market."),
                              method: qsTr("same value at the start, same buys and sells, ÷ the same average money.") },
                            { title: qsTr("Index alone"), role: "marketText", width: 105, align: "right", muted: true,
                              info: qsTr("The performance of the market over the year, with no payment."),
                              method: qsTr("price of the index at the end ÷ its price at the start − 1.") },
                            { title: qsTr("Gap"), role: "gapText", width: 100, align: "right", bold: true, toneRole: "tone",
                              info: qsTr("Above zero, you did better than the index that year."),
                              method: qsTr("your result − result of the index at your dates, in points.") },
                            { title: qsTr("Gap in money"), role: "gapMoneyText", width: 130, align: "right", toneRole: "tone",
                              info: qsTr("The years do not add up to the total gap. Each year starts again from the "
                                  + "value of your portfolio, so a past lead no longer grows with the index."),
                              method: qsTr("your gain of the year − gain of the index at your dates.") }
                        ]
                        fillMinimum: 150
                    }
                }
            }

            GridLayout {
                visible: controller.hasResult
                Layout.fillWidth: true
                columns: page.sideBySide ? 2 : 1
                columnSpacing: 24
                rowSpacing: 18

                // ── Where the gap comes from ─────────────────────────────────
                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: gapColumn.implicitHeight + 60
                    title: qsTr("Where the gap comes from")

                    ColumnLayout {
                        id: gapColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 6

                        GridLayout {
                            Layout.fillWidth: true
                            Layout.bottomMargin: 8
                            columns: page.narrow ? 1 : 2
                            columnSpacing: 20
                            rowSpacing: 10
                            Repeater {
                                model: controller.effects
                                delegate: ColumnLayout {
                                    id: effect
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    spacing: 2
                                    InfoLabel {
                                        Layout.fillWidth: true
                                        text: effect.modelData.label
                                        info: effect.modelData.info
                                        method: effect.modelData.method
                                    }
                                    Text {
                                        text: effect.modelData.value
                                        font.pixelSize: 24
                                        font.bold: true
                                        font.family: Theme.displayFamily
                                        color: page.toneColor(effect.modelData.tone)
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: effect.modelData.sub
                                        font.pixelSize: 13
                                        color: Theme.overlay0
                                    }
                                }
                            }
                        }

                        InfoLabel {
                            Layout.fillWidth: true
                            text: qsTr("Line by line")
                            info: qsTr("What each line gained or lost against the same money in the index.")
                            method: qsTr("gain of the line − gain of the index bought on the same dates.")
                        }
                        Repeater {
                            id: lineBars
                            readonly property real largest:
                                Math.max(1, ...controller.lineRows.map(row => Math.abs(row.gap)))
                            model: controller.lineRows
                            delegate: RowLayout {
                                id: lineBar
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 10
                                Text {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 2
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    text: lineBar.modelData.name
                                    font.pixelSize: 14
                                    color: Theme.text
                                }
                                Item {
                                    id: barPlace
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 3
                                    implicitHeight: 30
                                    Rectangle {
                                        readonly property real size:
                                            Math.max(2, Math.abs(lineBar.modelData.gap) / lineBars.largest * barPlace.width / 2)
                                        anchors.verticalCenter: parent.verticalCenter
                                        x: lineBar.modelData.gap < 0 ? barPlace.width / 2 - size : barPlace.width / 2
                                        width: size
                                        height: 14
                                        radius: 2
                                        color: page.toneColor(lineBar.modelData.tone)
                                    }
                                    Rectangle {
                                        x: barPlace.width / 2
                                        width: 1
                                        height: parent.height
                                        color: Theme.overlay0
                                    }
                                }
                                Text {
                                    Layout.preferredWidth: 100
                                    horizontalAlignment: Text.AlignRight
                                    text: lineBar.modelData.gapText
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: page.toneColor(lineBar.modelData.tone)
                                }
                            }
                        }
                    }
                }

                // ── Buy by buy ───────────────────────────────────────────────
                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: buyColumn.implicitHeight + 60
                    title: qsTr("Buy by buy")
                    info: qsTr("What each buy gave from its day to today, also when you sold it later.")

                    ColumnLayout {
                        id: buyColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 8

                        DataTable {
                            objectName: "buyTable"
                            Layout.fillWidth: true
                            rows: page.allBuys ? controller.buyRows : controller.buyRows.slice(0, page.fewBuys)
                            columns: [
                                { title: qsTr("Buy"), role: "name", width: 0 },
                                { title: qsTr("Date"), role: "dateText", width: 82, muted: true },
                                { title: qsTr("Amount"), role: "paidText", width: 86, align: "right" },
                                { title: qsTr("Result"), role: "resultText", width: 74, align: "right",
                                  info: qsTr("What the units of this buy gained or lost."),
                                  method: qsTr("value of these units today ÷ money of the buy, with its fees − 1.") },
                                { title: qsTr("Index"), role: "indexText", width: 74, align: "right",
                                  info: qsTr("What the index did from the same day."),
                                  method: qsTr("price of the index today ÷ its price on the day of the buy − 1.") },
                                { title: qsTr("Gap"), role: "gapText", width: 82, align: "right", bold: true, toneRole: "tone",
                                  info: qsTr("Above zero, this buy did better than the index."),
                                  method: qsTr("result − index, in points.") },
                                { title: qsTr("Price paid"), role: "aroundText", width: 92, align: "right", muted: true,
                                  info: qsTr("Below zero, you paid less than the average price of the days around the "
                                      + "buy. Only for a line with online prices."),
                                  method: qsTr("price paid ÷ average online price of the 30 days before and after − 1. "
                                      + "For the first buy of a line, the app knows only the days after.") }
                            ]
                            fillMinimum: 100
                        }
                        PillButton {
                            visible: !page.allBuys && controller.buyRows.length > page.fewBuys
                            text: qsTr("Show the %1 buys").arg(controller.buyRows.length)
                            variant: "neutral"
                            fontSize: 14
                            onClicked: page.allBuys = true
                        }
                    }
                }
            }

            // ── To keep in mind ──────────────────────────────────────────────
            ChartCard {
                visible: controller.hasResult
                Layout.fillWidth: true
                implicitHeight: notes.implicitHeight + 60
                title: qsTr("To keep in mind")

                GridLayout {
                    id: notes
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    columns: page.narrow ? 1 : 3
                    columnSpacing: 24
                    rowSpacing: 14
                    Note {
                        title: qsTr("The dividends")
                        text: qsTr("The index is an ETF that reinvests its dividends. The app does not know the "
                            + "dividends that your lines paid you: your real result is a little better if you had some.")
                    }
                    Note {
                        title: qsTr("The regular investor")
                        text: qsTr("It is a computed reference: the same total, in equal parts each month, in the "
                            + "index. It is not a statistic on real people.")
                    }
                    Note {
                        title: qsTr("The past is not a promise")
                        text: qsTr("A gap over one or two years is mostly luck. This page describes what happened. "
                            + "It does not advise any buy.")
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
