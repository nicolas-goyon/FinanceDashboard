pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Account Details of a savings account ─────────────────────────────────────
// "How much did I put in, how much did it earn?" The value against the money
// paid in, the deposits and the gains of each year, the valuations and the last
// operations. The figures are those of the tab of the account in Savings
// (SavingsAccountController). An investment account with no line, followed by
// its valuations only, has this dashboard too.
ColumnLayout {
    id: root

    property int accountId: -1
    property color lineColor: Theme.groupSavings
    // With no operation and no valuation.
    property string emptyText: qsTr("No data yet: add a valuation or an operation on the page of this account, in Savings.")

    readonly property bool hasData: controller.operations.length > 0 || controller.valuations.length > 0
    readonly property int shownRows: 10

    spacing: 16

    SavingsAccountController {
        id: controller
        accountId: root.accountId
        onChanged: root.fill()
    }

    function fill() {
        chart.fill(controller.timestamps(), controller.values(), controller.paidInValues(), controller.valuationPoints, controller.comparedPoints())
    }
    Component.onCompleted: root.fill()

    EmptyState {
        visible: !root.hasData
        Layout.fillWidth: true
        message: root.emptyText
    }

    KpiGrid {
        objectName: "savingsDetailsKpis"
        visible: root.hasData
        Layout.fillWidth: true
        maxColumns: controller.kpis.length > 5 ? 3 : 5
        kpis: controller.kpis
    }
    Text {
        visible: root.hasData && text.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: controller.gainNote
        font.pixelSize: 13
        color: Theme.overlay0
    }

    PaidInChart {
        id: chart
        visible: root.hasData
        Layout.fillWidth: true
        title: qsTr("Valuation and money paid in (%1)").arg(controller.currencySymbol)
        lineColor: root.lineColor
        currencySymbol: controller.currencySymbol
        minTimeMs: controller.minTimeMs
        maxTimeMs: controller.maxTimeMs
        valueMin: controller.valueMin
        valueMax: controller.valueMax
        months: controller.months
        onMonthsPicked: (months) => controller.months = months
        comparedText: controller.comparedText
        compare: controller.compare
        onCompareToggled: controller.compare = !controller.compare
    }

    GridLayout {
        id: lower
        visible: root.hasData
        Layout.fillWidth: true
        columns: width > 900 ? 2 : 1
        columnSpacing: 16
        rowSpacing: 16

        ChartCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            implicitHeight: 300
            title: qsTr("Year by year (%1)").arg(controller.currencySymbol)
            info: qsTr("What you added to the account each year, and what it earned. The money already there when its data begins is not in the bars.")
            method: qsTr("added = deposits − withdrawals. Gains = change of the value − added.")

            HistoryBarChart {
                id: yearChart
                anchors.fill: parent
                visible: yearChart.hasFirst || yearChart.hasSecond
                labels: controller.yearLabels
                firstLabel: qsTr("Added")
                firstValues: controller.yearAdded
                firstColor: Theme.overlay0
                secondLabel: qsTr("Gains")
                secondValues: controller.yearGains
                secondColor: root.lineColor
                signedValues: true
                decimals: 2
                suffix: " " + controller.currencySymbol
            }
            EmptyState {
                anchors.centerIn: parent
                visible: !yearChart.visible
                message: qsTr("No deposit and no gain yet.")
            }
        }

        ChartCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            implicitHeight: Math.max(300, valuationTable.implicitHeight + 50)
            title: qsTr("Last valuations")

            EmptyState {
                visible: controller.valuations.length === 0
                message: qsTr("No valuation yet: the value comes from the operations.")
            }
            DataTable {
                id: valuationTable
                visible: controller.valuations.length > 0
                anchors { left: parent.left; right: parent.right; top: parent.top }
                rows: controller.valuations.slice(0, root.shownRows)
                fillMinimum: 90
                columns: [
                    { title: qsTr("Date"), role: "dateText", width: 0 },
                    { title: qsTr("Value"), role: "valueText", width: 120, align: "right", bold: true },
                    { title: qsTr("Gap"), role: "gapText", width: 120, align: "right", toneRole: "gapTone",
                      info: qsTr("The part of the balance that your operations do not explain: interest, or a missing operation."),
                      method: qsTr("this valuation − (the valuation before it + the operations since).") }
                ]
            }
        }
    }

    ChartCard {
        visible: controller.operations.length > 0
        Layout.fillWidth: true
        implicitHeight: operationTable.implicitHeight + 50
        title: qsTr("Last operations")

        DataTable {
            id: operationTable
            anchors { left: parent.left; right: parent.right; top: parent.top }
            rows: controller.operations.slice(0, root.shownRows)
            columns: [
                { title: qsTr("Date"), role: "dateText", width: 90, muted: true },
                { title: qsTr("Name"), role: "name", width: 0 },
                { title: qsTr("Operation"), role: "kindText", width: 100, muted: true },
                { title: qsTr("Amount"), role: "amountText", width: 120, align: "right", bold: true },
                { title: qsTr("Balance after"), role: "balanceText", width: 120, align: "right", muted: true }
            ]
        }
    }
}
