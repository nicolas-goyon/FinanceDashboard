pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs

// ── PaidInChart ──────────────────────────────────────────────────────────────
// The value of an account over time against the money paid in: the gap between
// the two lines is the gain. Used by the page of a savings account and by the
// dashboards of Account Details.
//
//   PaidInChart {
//       id: chart
//       title: qsTr("Valuation and money paid in (%1)").arg("€")
//       minTimeMs: …; maxTimeMs: …; valueMin: …; valueMax: …
//       months: controller.months
//       onMonthsPicked: (months) => controller.months = months
//   }
//   …
//   chart.fill(times, values, paidIn, marks, compared)
//
// `marks` are the valuations, drawn as diamonds: [{ t, value, dateText,
// valueText }]. An empty list hides their legend. `compared` is the value of
// the period before: [{ t, realT, value }] (ComparedLine).
ChartCard {
    id: root

    property string currencySymbol: "€"
    property color lineColor: Theme.groupSavings
    property string valueLabel: qsTr("Value")
    property string paidInLabel: qsTr("Money paid in")
    property double minTimeMs: 0
    property double maxTimeMs: 1
    property double valueMin: 0
    property double valueMax: 1
    // The period, in months (-1: this year, -2: this month, 0: all;
    // calc/Periods.h), and a click on another one.
    property int months: -1
    signal monthsPicked(int months)
    // The period before: its name (empty: nothing to compare with), and whether
    // its line shows.
    property string comparedText: ""
    property bool compare: true
    signal compareToggled()
    // Shown in place of the lines when it is not empty.
    property string emptyText: ""

    property var marks: []

    implicitHeight: 340

    function fill(times, values, paidIn, marks, compared) {
        comparedLine.fill(compared, "value")
        root.marks = marks
        valueLine.clear()
        paidInLine.clear()
        markSeries.clear()
        for (let i = 0; i < times.length; ++i) {
            valueLine.append(times[i], values[i])
            paidInLine.append(times[i], paidIn[i])
        }
        for (const mark of marks)
            markSeries.append(mark.t, mark.value)
    }

    // A valuation: a diamond, with its day and its balance.
    component ValuationMark: Item {
        id: mark
        property color pointColor
        property real pointValueX
        property real pointValueY
        property int pointIndex: -1
        readonly property var row: mark.pointIndex >= 0 && mark.pointIndex < root.marks.length
            ? root.marks[mark.pointIndex] : null
        width: 22
        height: 22
        Rectangle {
            anchors.centerIn: parent
            width: markHover.hovered ? 13 : 10
            height: width
            rotation: 45
            color: Theme.base
            border.color: root.lineColor
            border.width: 2
        }
        HoverHandler { id: markHover }
        ToolTip.visible: markHover.hovered && mark.row !== null
        ToolTip.text: mark.row === null ? ""
            : qsTr("Valuation of %1: %2").arg(mark.row.dateText).arg(mark.row.valueText)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        Flow {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 14
            ChipGroup {
                objectName: "paidInPeriodChips"
                model: [
                    { value: -1, label: qsTr("This year") },
                    { value: -2, label: qsTr("This month") },
                    { value: 3, label: qsTr("3 M") },
                    { value: 6, label: qsTr("6 M") },
                    { value: 12, label: qsTr("1 Y") },
                    { value: 24, label: qsTr("2 Y") },
                    { value: 60, label: qsTr("5 Y") },
                    { value: 0, label: qsTr("All") }
                ]
                current: root.months
                onPicked: (value) => root.monthsPicked(value)
            }
            CompareChip {
                objectName: "compareChip"
                text: root.comparedText
                checked: root.compare
                onToggled: root.compareToggled()
            }
            Repeater {
                model: [
                    { label: root.valueLabel, color: root.lineColor },
                    { label: root.paidInLabel, color: Theme.overlay0 }
                ]
                delegate: Row {
                    id: legendItem
                    required property var modelData
                    height: 26
                    spacing: 6
                    Rectangle {
                        width: 14; height: 3; radius: 1.5
                        anchors.verticalCenter: parent.verticalCenter
                        color: legendItem.modelData.color
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: legendItem.modelData.label
                        font.pixelSize: 12
                        color: Theme.overlay0
                    }
                }
            }
            Row {
                visible: root.marks.length > 0
                height: 26
                spacing: 6
                Rectangle {
                    width: 8; height: 8; rotation: 45
                    anchors.verticalCenter: parent.verticalCenter
                    color: "transparent"
                    border.color: root.lineColor
                    border.width: 2
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("valuation")
                    font.pixelSize: 12
                    color: Theme.overlay0
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            GraphsView {
                anchors.fill: parent
                visible: root.emptyText.length === 0
                theme: ChartTheme {}

                axisX: DateTimeAxis {
                    gridVisible: false
                    subGridVisible: false
                    min: new Date(root.minTimeMs)
                    max: new Date(root.maxTimeMs)
                    labelFormat: "yyyy-MM-dd"
                    labelDelegate: Component {
                        DateAxisLabel {
                            displayFormat: root.maxTimeMs - root.minTimeMs <= 100 * 86400000 ? "d MMM" : "MMM yy"
                        }
                    }
                }
                axisY: ValueAxis {
                    subGridVisible: false
                    lineVisible: false
                    min: root.valueMin
                    max: root.valueMax
                    labelFormat: "%.0f"
                    labelDelegate: Component { MoneyAxisLabel {} }
                }

                AreaSeries {
                    color: Qt.rgba(root.lineColor.r, root.lineColor.g, root.lineColor.b, 0.12)
                    borderWidth: 0
                    upperSeries: valueLine
                }
                LineSeries {
                    id: paidInLine
                    color: Theme.overlay0
                    width: 1.5
                    pointDelegate: Component {
                        HoverPoint {
                            seriesName: root.paidInLabel
                            suffix: " " + root.currencySymbol
                            decimals: 2
                            dateFormat: "d MMM yyyy"
                        }
                    }
                }
                LineSeries {
                    id: valueLine
                    color: root.lineColor
                    width: 2
                    pointDelegate: Component {
                        HoverPoint {
                            seriesName: root.valueLabel
                            suffix: " " + root.currencySymbol
                            decimals: 2
                            dateFormat: "d MMM yyyy"
                        }
                    }
                }
                ComparedLine {
                    id: comparedLine
                    label: root.comparedText
                    suffix: " " + root.currencySymbol
                    decimals: 2
                    dateFormat: "d MMM yyyy"
                }
                ScatterSeries {
                    id: markSeries
                    color: "transparent"
                    pointDelegate: Component { ValuationMark {} }
                }
            }

            EmptyState {
                anchors.centerIn: parent
                visible: root.emptyText.length > 0
                message: root.emptyText
            }
        }
    }
}
