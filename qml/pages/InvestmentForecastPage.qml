pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Investments → Forecast ───────────────────────────────────────────────────
// What the user put in and gained over a period, then what the portfolio can
// become (ForecastController, calc/Forecast.h): three scenarios, three sliders
// (payment, return, years), the chart, each year, and why "the same" does not
// use the past return of the user as it is. Read only.
Item {
    id: page

    readonly property bool wide: scroll.availableWidth >= 1100
    readonly property bool narrow: scroll.availableWidth < 720

    readonly property color lineColor: Theme.groupDayToDay
    property int goalCount: 0 // the dots of the chart

    ForecastController {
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
        for (const series of [pastLine, forecastLine, investedLine, worseLine, betterLine, todayLine, goalDots])
            series.clear()
        for (const point of controller.pastPoints()) {
            pastLine.append(point.time, point.value)
            investedLine.append(point.time, point.invested)
        }
        const points = controller.forecastPoints()
        for (const point of points) {
            forecastLine.append(point.time, point.value)
            investedLine.append(point.time, point.invested)
            worseLine.append(point.time, ChartFill.areaValue(point.worse))
            betterLine.append(point.time, ChartFill.areaValue(point.better))
        }
        for (const point of controller.goalPoints())
            goalDots.append(point.time, point.value)
        goalCount = goalDots.count
        if (points.length > 0) {
            todayLine.append(points[0].time, 0)
            todayLine.append(points[0].time, controller.valueMax)
        }
    }

    GoalDialog {
        id: goalDialog
        forecast: controller
    }
    ConfirmDialog {
        id: removeDialog
        property int goalId: -1
        dialogTitle: qsTr("Remove this goal?")
        onConfirmed: controller.removeGoal(removeDialog.goalId)
    }

    Component.onCompleted: {
        controller.reload()
        onlineHistory.refresh()
    }

    component ChartPoint: HoverPoint {
        suffix: " " + controller.currencySymbol
    }

    // Larger than the points of a line: it is always visible.
    component GoalPoint: ChartPoint {
        id: goalPoint
        seriesName: qsTr("Goal")
        Rectangle {
            anchors.centerIn: parent
            width: 14
            height: 14
            radius: 7
            color: goalPoint.pointColor
            border.color: Theme.base
            border.width: 2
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

    // A figure of the page: a label, an amount and a line under it.
    component Figure: ColumnLayout {
        id: figure
        property var entry: ({})
        property real valueSize: 24
        spacing: 2
        InfoLabel {
            Layout.fillWidth: true
            text: figure.entry.label ?? ""
            info: figure.entry.info ?? ""
            method: figure.entry.method ?? ""
        }
        Text {
            Layout.fillWidth: true
            text: figure.entry.value ?? ""
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 14
            font.pixelSize: figure.valueSize
            font.bold: true
            font.family: Theme.displayFamily
            color: page.toneColor(figure.entry.tone ?? 0)
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: figure.entry.sub ?? ""
            font.pixelSize: 13
            color: Theme.overlay0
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
                group: qsTr("Performance")
                title: qsTr("Forecast")
            }

            Flow {
                visible: controller.hasBuys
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
                ChipGroup {
                    objectName: "periodChips"
                    // In the middle of the select box.
                    topPadding: 5
                    model: controller.periodOptions
                    current: controller.period
                    onPicked: (value) => controller.period = value
                }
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
                message: qsTr("No buy yet. Add the buys of the account on the My positions page.")
            }

            // ── What was done ────────────────────────────────────────────────
            Text {
                objectName: "headline"
                visible: controller.hasBuys
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: controller.headline
                font.pixelSize: page.narrow ? 22 : 28
                font.bold: true
                font.family: Theme.displayFamily
                color: Theme.text
            }
            Text {
                objectName: "comparedText"
                visible: controller.hasBuys && text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: controller.comparedText
                font.pixelSize: 15
                color: Theme.overlay0
            }
            GridLayout {
                visible: controller.hasBuys
                Layout.fillWidth: true
                columns: page.narrow ? 2 : 4
                columnSpacing: 20
                rowSpacing: 14

                Repeater {
                    model: controller.recap
                    delegate: RowLayout {
                        id: part
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: 14
                        Text {
                            visible: part.modelData.sign.length > 0
                            text: part.modelData.sign
                            font.pixelSize: 24
                            color: Theme.overlay0
                        }
                        Figure {
                            Layout.fillWidth: true
                            entry: part.modelData
                        }
                    }
                }
            }

            EmptyState {
                visible: controller.running
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("Reading the past prices of the MSCI World…")
            }
            ColumnLayout {
                visible: controller.hasBuys && controller.errorText.length > 0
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

            // ── The scenarios, the sliders and the chart ─────────────────────
            ChartCard {
                visible: controller.hasForecast
                Layout.fillWidth: true
                implicitHeight: plan.implicitHeight + (Theme.flatCards ? 48 : 68)
                title: qsTr("And if you go on?")

                GridLayout {
                    id: plan
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    columns: page.wide ? 2 : 1
                    columnSpacing: 36
                    rowSpacing: 22

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: page.wide ? 360 : -1
                        Layout.maximumWidth: page.wide ? 360 : Number.POSITIVE_INFINITY
                        Layout.alignment: Qt.AlignTop
                        spacing: 18

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Repeater {
                                model: controller.scenarios
                                delegate: Rectangle {
                                    id: choice
                                    required property var modelData
                                    property bool selectableText: true // see TextSelectionLayer
                                    readonly property bool selected: choice.modelData.key === controller.scenario
                                    objectName: "scenario_" + choice.modelData.key
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    implicitHeight: choiceText.implicitHeight + 18
                                    radius: Theme.radiusControl
                                    color: choice.selected ? Theme.selectedBg
                                         : (choiceHover.hovered ? Theme.surfaceHover : "transparent")
                                    border.width: choice.selected ? 2 : 1
                                    border.color: choice.selected ? Theme.blue : Theme.surface0
                                    Accessible.role: Accessible.RadioButton
                                    Accessible.name: choice.modelData.name
                                    Accessible.checked: choice.selected

                                    ColumnLayout {
                                        id: choiceText
                                        anchors { left: parent.left; right: parent.right; margins: 10
                                                  verticalCenter: parent.verticalCenter }
                                        spacing: 1
                                        Text {
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                            text: choice.modelData.name
                                            font.pixelSize: 13
                                            color: Theme.subtext0
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            fontSizeMode: Text.HorizontalFit
                                            minimumPixelSize: 11
                                            text: choice.modelData.value
                                            font.pixelSize: 18
                                            font.bold: true
                                            font.family: Theme.displayFamily
                                            color: Theme.text
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            fontSizeMode: Text.HorizontalFit
                                            minimumPixelSize: 10
                                            text: choice.modelData.rate
                                            font.pixelSize: 12
                                            color: Theme.overlay0
                                        }
                                    }
                                    HoverHandler { id: choiceHover; cursorShape: Qt.PointingHandCursor }
                                    TapHandler {
                                        gesturePolicy: TapHandler.ReleaseWithinBounds
                                        onTapped: controller.scenario = choice.modelData.key
                                    }
                                }
                            }
                        }

                        SliderField {
                            objectName: "monthlySlider"
                            Layout.fillWidth: true
                            label: qsTr("Payment a month")
                            valueText: controller.monthlyText
                            valueNote: controller.yearlyText
                            help: controller.usualMonthlyText
                            from: 0
                            to: controller.monthlyMax
                            stepSize: 25
                            value: controller.monthly
                            onMoved: (value) => controller.monthly = value
                        }
                        SliderField {
                            objectName: "returnSlider"
                            Layout.fillWidth: true
                            label: qsTr("Return a year")
                            valueText: controller.annualText
                            help: controller.rareText.length > 0 ? controller.rareText
                                                                 : qsTr("In colour: 8 past periods out of 10")
                            helpColor: controller.rareText.length > 0 ? Theme.yellow : Theme.overlay0
                            from: -15
                            to: 30
                            stepSize: 0.5
                            value: controller.annualPercent
                            bandVisible: true
                            bandFrom: controller.worsePercent
                            bandTo: controller.betterPercent
                            onMoved: (value) => controller.annualPercent = value
                        }
                        SliderField {
                            objectName: "yearsSlider"
                            Layout.fillWidth: true
                            label: qsTr("Time")
                            valueText: controller.yearsText
                            from: 1
                            to: 15
                            stepSize: 1
                            value: controller.years
                            onMoved: (value) => controller.years = Math.round(value)
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Amounts")
                                font.pixelSize: 14
                                color: Theme.text
                            }
                            ChipGroup {
                                objectName: "inflationChips"
                                Layout.fillWidth: true
                                model: [
                                    { value: false, label: qsTr("As they will be") },
                                    { value: true, label: qsTr("In the money of today (2 % inflation)") }
                                ]
                                current: controller.inflation
                                onPicked: (value) => controller.inflation = value
                            }
                        }
                        PillButton {
                            objectName: "resetButton"
                            text: qsTr("Back to \"the same\"")
                            variant: "neutral"
                            fontSize: 14
                            onClicked: controller.reset()
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: 10

                        GridLayout {
                            Layout.fillWidth: true
                            columns: page.narrow ? 2 : 4
                            columnSpacing: 20
                            rowSpacing: 14
                            Repeater {
                                model: controller.results
                                delegate: Figure {
                                    required property var modelData
                                    required property int index
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: index === 3 && !page.narrow ? 1.5 : 1
                                    Layout.alignment: Qt.AlignTop
                                    entry: modelData
                                    valueSize: index === 0 ? 30 : 22
                                }
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 16
                            Repeater {
                                model: [
                                    { label: qsTr("Your portfolio"), color: page.lineColor, strength: 1 },
                                    { label: qsTr("8 past periods out of 10"), color: page.lineColor, strength: 0.3 },
                                    { label: qsTr("Money put in"), color: Theme.overlay0, strength: 1 }
                                ].concat(page.goalCount > 0 ? [{ label: qsTr("Goal"), color: Theme.yellow, strength: 1 }] : [])
                                delegate: Row {
                                    id: legendItem
                                    required property var modelData
                                    spacing: 6
                                    Rectangle {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 14
                                        height: legendItem.modelData.strength < 1 ? 10 : 4
                                        radius: 2
                                        color: legendItem.modelData.color
                                        opacity: legendItem.modelData.strength
                                    }
                                    Text { text: legendItem.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
                                }
                            }
                        }

                        GraphsView {
                            objectName: "forecastChart"
                            Layout.fillWidth: true
                            Layout.preferredHeight: page.narrow ? 280 : 360
                            theme: ChartTheme {}

                            axisX: DateTimeAxis {
                                gridVisible: false
                                subGridVisible: false
                                min: new Date(controller.minTimeMs)
                                max: new Date(controller.maxTimeMs)
                                labelFormat: "yyyy-MM-dd HH:mm"
                                labelDelegate: Component { DateAxisLabel {} }
                            }
                            axisY: ValueAxis {
                                subGridVisible: false
                                lineVisible: false
                                min: 0
                                max: controller.valueMax
                                labelFormat: "%.0f"
                                labelDelegate: Component { MoneyAxisLabel {} }
                            }

                            // Filled by page.fill(). First the range, then the
                            // lines, so that the lines stay above it.
                            AreaSeries {
                                color: Qt.rgba(page.lineColor.r, page.lineColor.g, page.lineColor.b, 0.18)
                                borderWidth: 0
                                upperSeries: LineSeries { id: betterLine }
                                lowerSeries: LineSeries { id: worseLine }
                            }
                            // The day of today.
                            LineSeries {
                                id: todayLine
                                color: Theme.surface1
                                width: 1
                            }
                            LineSeries {
                                id: investedLine
                                color: Theme.overlay0
                                width: 1.5
                                pointDelegate: Component { ChartPoint { seriesName: qsTr("Money put in") } }
                            }
                            LineSeries {
                                id: forecastLine
                                color: page.lineColor
                                width: 2
                                pointDelegate: Component { ChartPoint { seriesName: qsTr("Your setting") } }
                            }
                            LineSeries {
                                id: pastLine
                                color: page.lineColor
                                width: 3
                                pointDelegate: Component { ChartPoint { seriesName: qsTr("Your portfolio") } }
                            }
                            ScatterSeries {
                                id: goalDots
                                color: Theme.yellow
                                pointDelegate: Component { GoalPoint {} }
                            }
                        }
                    }
                }
            }

            // ── The goals ────────────────────────────────────────────────────
            ChartCard {
                visible: controller.hasBuys
                Layout.fillWidth: true
                implicitHeight: goalColumn.implicitHeight + (Theme.flatCards ? 48 : 68)
                title: qsTr("My goals")

                ColumnLayout {
                    id: goalColumn
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    spacing: 16

                    Text {
                        visible: !controller.goalsShown || controller.goals.length === 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: controller.goalsShown
                            ? qsTr("No goal yet. Choose an amount to put in each year, or an amount to have at the end of a year.")
                            : qsTr("Your goals are for all the accounts together. Choose \"All accounts\" to see them.")
                        font.pixelSize: 14
                        color: Theme.overlay0
                    }
                    GridLayout {
                        visible: controller.goals.length > 0
                        Layout.fillWidth: true
                        columns: page.narrow ? 1 : (page.wide ? 3 : 2)
                        columnSpacing: 28
                        rowSpacing: 20
                        Repeater {
                            model: controller.goals
                            delegate: ColumnLayout {
                                id: goal
                                required property var modelData
                                objectName: "goal_" + goal.modelData.kind
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.alignment: Qt.AlignTop
                                spacing: 6
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: goal.modelData.title
                                        font.pixelSize: 14
                                        font.bold: true
                                        color: Theme.text
                                    }
                                    StatusBadge {
                                        visible: text.length > 0
                                        text: goal.modelData.status ?? ""
                                        variant: goal.modelData.variant
                                    }
                                    RowActionsMenu {
                                        MenuAction { text: qsTr("Change"); onTriggered: goalDialog.openFor(goal.modelData) }
                                        MenuAction {
                                            text: qsTr("Remove")
                                            danger: true
                                            onTriggered: {
                                                removeDialog.goalId = goal.modelData.id
                                                removeDialog.message = goal.modelData.title
                                                removeDialog.open()
                                            }
                                        }
                                    }
                                }
                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        id: goalValue
                                        text: goal.modelData.value
                                        font.pixelSize: 22
                                        font.bold: true
                                        font.family: Theme.displayFamily
                                        color: Theme.text
                                    }
                                    Text {
                                        height: goalValue.height
                                        verticalAlignment: Text.AlignVCenter
                                        text: goal.modelData.sub ?? ""
                                        font.pixelSize: 13
                                        color: Theme.overlay0
                                    }
                                }
                                Rectangle {
                                    visible: goal.modelData.share >= 0
                                    Layout.fillWidth: true
                                    implicitHeight: 8
                                    radius: 4
                                    color: Theme.surface0
                                    Rectangle {
                                        width: parent.width * Math.max(0, goal.modelData.share)
                                        height: parent.height
                                        radius: 4
                                        color: goal.modelData.variant === "success" ? Theme.green : page.lineColor
                                    }
                                }
                                Text {
                                    visible: text.length > 0
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    // The names of the lines are texts of the user.
                                    textFormat: Text.PlainText
                                    text: goal.modelData.text ?? ""
                                    font.pixelSize: 14
                                    color: Theme.subtext0
                                }
                                PillButton {
                                    visible: (goal.modelData.monthly ?? 0) > 0
                                    text: qsTr("Set %1 a month").arg(goal.modelData.monthlyText ?? "")
                                    variant: "neutral"
                                    fontSize: 14
                                    onClicked: controller.monthly = goal.modelData.monthly
                                }
                            }
                        }
                    }
                    PillButton {
                        objectName: "addGoalButton"
                        visible: controller.goalsShown
                        text: qsTr("＋ Goal")
                        variant: "neutral"
                        fontSize: 14
                        onClicked: goalDialog.openNew()
                    }
                }
            }

            // ── Each year, and the return of "the same" ──────────────────────
            GridLayout {
                visible: controller.hasBuys
                Layout.fillWidth: true
                columns: page.wide ? 2 : 1
                columnSpacing: 24
                rowSpacing: 18

                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 3
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: yearColumn.implicitHeight + (Theme.flatCards ? 48 : 68)
                    title: qsTr("Year by year")

                    ColumnLayout {
                        id: yearColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 8
                        DataTable {
                            objectName: "yearTable"
                            Layout.fillWidth: true
                            rows: controller.yearRows
                            boldRole: "next"
                            fillMinimum: 150
                            columns: [
                                { title: qsTr("Year"), role: "yearText", width: 0 },
                                { title: qsTr("Put in"), role: "putText", width: 90, align: "right" },
                                { title: qsTr("Gained"), role: "gainText", width: 90, align: "right", toneRole: "tone" },
                                { title: qsTr("Value at the end"), role: "valueText", width: 120, align: "right" },
                                { title: qsTr("From worse to better"), role: "rangeText", width: 180, align: "right", muted: true }
                            ]
                        }
                        Text {
                            visible: controller.hasForecast
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("One year alone is much less sure than five: the return changes a lot from a year to the next. "
                                + "So look at the range of next year, not only at its value.")
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }
                    }
                }

                ChartCard {
                    visible: controller.hasForecast
                    Layout.fillWidth: true
                    Layout.preferredWidth: 2
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: sameColumn.implicitHeight + (Theme.flatCards ? 48 : 68)
                    title: controller.sameTitle

                    ColumnLayout {
                        id: sameColumn
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        spacing: 8
                        Repeater {
                            model: controller.sameRows
                            delegate: ColumnLayout {
                                id: sameRow
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 8
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1
                                        Text {
                                            Layout.fillWidth: true
                                            wrapMode: Text.WordWrap
                                            text: sameRow.modelData.label
                                            font.pixelSize: 14
                                            color: Theme.text
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            wrapMode: Text.WordWrap
                                            text: sameRow.modelData.sub
                                            font.pixelSize: 13
                                            color: Theme.overlay0
                                        }
                                    }
                                    Text {
                                        text: sameRow.modelData.value
                                        font.pixelSize: 15
                                        font.bold: true
                                        color: Theme.text
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.surface0 }
                            }
                        }
                        Text {
                            objectName: "sameText"
                            visible: text.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            // The names of the lines are texts of the user.
                            textFormat: Text.PlainText
                            text: controller.sameText
                            font.pixelSize: 14
                            color: Theme.subtext0
                        }
                    }
                }
            }

            ChartCard {
                visible: controller.hasForecast
                Layout.fillWidth: true
                implicitHeight: notes.implicitHeight + (Theme.flatCards ? 48 : 68)
                title: qsTr("Keep in mind")

                GridLayout {
                    id: notes
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    columns: page.narrow ? 1 : 3
                    columnSpacing: 24
                    rowSpacing: 14
                    Note {
                        title: qsTr("Where \"worse\" and \"better\" come from")
                        text: controller.sourceText
                    }
                    Note {
                        title: qsTr("What is not counted")
                        text: qsTr("The dividends, the taxes when you sell, and the fees. The index is in dollars, without the "
                            + "effect of the exchange rate.")
                    }
                    Note {
                        title: qsTr("This is not a promise")
                        text: qsTr("1 past period out of 10 ended lower than \"worse\". The page shows orders of size. It does "
                            + "not advise any purchase.")
                    }
                }
            }

            Item { implicitHeight: 20 }
        }
    }
}
