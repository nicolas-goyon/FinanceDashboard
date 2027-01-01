pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Savings → Forecast ───────────────────────────────────────────────────────
// What the savings accounts become with a payment each month, their rate and
// their ceiling (SavingsForecastController, calc/SavingsForecast.h). For one
// account: three sliders, the chart with the ceiling, each year. For all of
// them: the total, and a line for each account.
Item {
    id: page

    readonly property bool wide: scroll.availableWidth >= 1100
    readonly property bool narrow: scroll.availableWidth < 720
    readonly property bool oneAccount: controller.accountId >= 0
    readonly property color lineColor: Theme.groupSavings

    SavingsForecastController {
        id: controller
        onChanged: page.fill()
    }
    // The account on screen, for its rates and its ceiling.
    SavingsAccountController {
        id: account
        accountId: controller.accountId
    }
    SavingsTermsDialog {
        id: termsDialog
        account: account
        onClosed: controller.reload()
    }

    function fill() {
        for (const series of [pastLine, forecastLine, paidLine, ceilingLine, todayLine])
            series.clear()
        for (const point of controller.pastPoints())
            pastLine.append(point.time, point.value)
        const points = controller.forecastPoints()
        for (const point of points) {
            forecastLine.append(point.time, point.value)
            paidLine.append(point.time, point.paid)
        }
        if (controller.ceiling > 0 && controller.ceiling <= controller.valueMax) {
            ceilingLine.append(controller.minTimeMs, controller.ceiling)
            ceilingLine.append(controller.maxTimeMs, controller.ceiling)
        }
        if (points.length > 0) {
            todayLine.append(points[0].time, 0)
            todayLine.append(points[0].time, controller.valueMax)
        }
    }
    Component.onCompleted: page.fill()

    component ChartPoint: HoverPoint {
        suffix: " " + controller.currencySymbol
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
                title: qsTr("Savings forecast")
                PillButton {
                    objectName: "forecastTerms"
                    visible: page.oneAccount
                    height: 36
                    text: qsTr("Rate and ceiling")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: termsDialog.openTerms()
                }
            }

            EmptyState {
                visible: controller.accountNames.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No savings account yet. Give an account the kind \"Savings\" in Accounts → Manage Accounts.")
            }

            SelectBox {
                objectName: "savingsForecastAccount"
                visible: controller.accountNames.length > 1
                Layout.preferredWidth: 260
                model: controller.accountNames
                currentIndex: controller.accountIndex
                onActivated: controller.accountIndex = currentIndex
            }

            Text {
                objectName: "noRateText"
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: controller.noRateText
                font.pixelSize: 14
                color: Theme.yellow
            }
            RateNote {
                Layout.fillWidth: true
                note: controller.rateNote
            }

            KpiGrid {
                objectName: "savingsForecastResults"
                Layout.fillWidth: true
                kpis: controller.results
            }

            ChartCard {
                visible: controller.results.length > 0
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
                        Layout.preferredWidth: page.wide ? 320 : -1
                        Layout.maximumWidth: page.wide ? 320 : Number.POSITIVE_INFINITY
                        Layout.alignment: Qt.AlignTop
                        spacing: 18

                        SliderField {
                            objectName: "savingsMonthlySlider"
                            visible: page.oneAccount
                            Layout.fillWidth: true
                            label: qsTr("Payment a month")
                            valueText: controller.monthlyText
                            help: controller.usualMonthlyText
                            from: 0
                            to: controller.monthlyMax
                            stepSize: 5
                            value: controller.monthly
                            onMoved: (value) => controller.monthly = value
                        }
                        SliderField {
                            objectName: "savingsPercentSlider"
                            visible: page.oneAccount
                            Layout.fillWidth: true
                            label: qsTr("Rate a year")
                            valueText: controller.percentText
                            help: controller.savedPercentText
                            from: 0
                            to: 6
                            stepSize: 0.05
                            value: controller.percent
                            onMoved: (value) => controller.percent = Math.round(value * 100) / 100
                        }
                        SliderField {
                            objectName: "savingsYearsSlider"
                            Layout.fillWidth: true
                            label: qsTr("Time")
                            valueText: controller.yearsText
                            from: 1
                            to: 15
                            stepSize: 1
                            value: controller.years
                            onMoved: (value) => controller.years = Math.round(value)
                        }
                        Text {
                            visible: !page.oneAccount
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("Choose an account to change its payment or to try another rate.")
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }
                        PillButton {
                            objectName: "savingsForecastReset"
                            text: qsTr("Back to my figures")
                            variant: "neutral"
                            fontSize: 14
                            onClicked: controller.reset()
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: 10

                        Flow {
                            Layout.fillWidth: true
                            spacing: 16
                            Repeater {
                                model: [
                                    { label: qsTr("Balance"), color: page.lineColor },
                                    { label: qsTr("Without the interest to come"), color: Theme.overlay0 }
                                ].concat(ceilingLine.count > 0 ? [{ label: qsTr("Ceiling"), color: Theme.peach }] : [])
                                delegate: Row {
                                    id: legendItem
                                    required property var modelData
                                    spacing: 6
                                    Rectangle {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 14
                                        height: 4
                                        radius: 2
                                        color: legendItem.modelData.color
                                    }
                                    Text { text: legendItem.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
                                }
                            }
                        }

                        GraphsView {
                            objectName: "savingsForecastChart"
                            Layout.fillWidth: true
                            Layout.preferredHeight: page.narrow ? 280 : 340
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

                            // Filled by page.fill().
                            LineSeries {
                                id: todayLine
                                color: Theme.surface1
                                width: 1
                            }
                            LineSeries {
                                id: ceilingLine
                                color: Theme.peach
                                width: 1.5
                            }
                            LineSeries {
                                id: paidLine
                                color: Theme.overlay0
                                width: 1.5
                                pointDelegate: Component { ChartPoint { seriesName: qsTr("Without the interest to come") } }
                            }
                            LineSeries {
                                id: forecastLine
                                color: page.lineColor
                                width: 2
                                pointDelegate: Component { ChartPoint { seriesName: qsTr("Forecast") } }
                            }
                            LineSeries {
                                id: pastLine
                                color: page.lineColor
                                width: 3
                                pointDelegate: Component { ChartPoint { seriesName: qsTr("Balance") } }
                            }
                        }
                    }
                }
            }

            ChartCard {
                visible: controller.accountRows.length > 0
                Layout.fillWidth: true
                implicitHeight: accountTable.implicitHeight + (Theme.flatCards ? 48 : 68)
                title: qsTr("Account by account")

                DataTable {
                    id: accountTable
                    objectName: "savingsForecastAccounts"
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    rows: controller.accountRows
                    clickable: true
                    onRowClicked: (index, row) => controller.accountIndex = row.accountIndex
                    columns: [
                        { title: qsTr("Account"), role: "name", width: 0 },
                        { title: qsTr("Rate"), role: "rateText", width: 80, align: "right" },
                        { title: qsTr("Payment a month"), role: "monthlyText", width: 130, align: "right" },
                        { title: qsTr("Ceiling reached"), role: "fullText", width: 130, align: "right" },
                        { title: qsTr("Interest"), role: "interestText", width: 110, align: "right" },
                        { title: qsTr("Balance at the end"), role: "valueText", width: 130, align: "right", bold: true }
                    ]
                }
            }

            ChartCard {
                visible: controller.yearRows.length > 0
                Layout.fillWidth: true
                implicitHeight: yearColumn.implicitHeight + (Theme.flatCards ? 48 : 68)
                title: qsTr("Year by year")

                ColumnLayout {
                    id: yearColumn
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    spacing: 10
                    DataTable {
                        objectName: "savingsForecastYears"
                        Layout.fillWidth: true
                        rows: controller.yearRows
                        fillMinimum: 150
                        columns: [
                            { title: qsTr("Year"), role: "yearText", width: 0 },
                            { title: qsTr("Your payments"), role: "paidText", width: 130, align: "right" },
                            { title: qsTr("Interest"), role: "interestText", width: 110, align: "right" },
                            { title: qsTr("Balance at the end"), role: "valueText", width: 140, align: "right", bold: true }
                        ]
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("The app counts the interest as for a Livret A: by fortnight, paid on 31 December. The rate "
                            + "stays the last one that you gave, but your bank can change it. The interest is before taxes: "
                            + "a Livret A, an LDDS, an LEP and a Livret Jeune pay none.")
                        font.pixelSize: 13
                        color: Theme.overlay0
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
