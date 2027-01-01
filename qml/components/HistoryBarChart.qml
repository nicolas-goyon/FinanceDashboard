pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs

// ── HistoryBarChart ──────────────────────────────────────────────────────────
// The history of a table as bars: one or two bars for each period, and their
// legend. The values can be below 0.
//
//   HistoryBarChart {
//       Layout.fillWidth: true
//       labels: ["2025", "2026"]
//       firstLabel: qsTr("Savings"); firstValues: [1200, -300]
//       secondLabel: qsTr("Gains"); secondValues: [250, 80]
//   }
//
// A second series with only zeros takes no place next to the first one. The
// tooltip of a period gives its two values.
//
// The start of a bar depends on the version of Qt (ARCHITECTURE.MD § Known Qt
// Graphs behaviour). So the delegate places its bar from the value and the
// axis, as in WaterfallChart. tests/qml/tst_historybarchart.qml checks it.
Item {
    id: root

    // Under the bars, and in the tooltip (empty: the same names).
    property var labels: []
    property var titles: []
    property string firstLabel: ""
    property var firstValues: []
    property color firstColor: Theme.blue
    property string secondLabel: ""
    property var secondValues: []
    property color secondColor: Theme.peach

    property string suffix: " €"
    property int decimals: 0
    // A "+" before a value above 0 (a gain, a percentage).
    property bool signedValues: false
    // The label format and the label delegate of the value axis.
    property string axisLabelFormat: "%.0f"
    property Component axisLabelDelegate: Component { MoneyAxisLabel {} }

    readonly property bool hasFirst: Array.from(root.firstValues).some(value => Number(value) !== 0)
    readonly property bool hasSecond: Array.from(root.secondValues).some(value => Number(value) !== 0)
    readonly property bool empty: !root.hasFirst && !root.hasSecond
    readonly property var range: root.computeRange(Array.from(root.firstValues).concat(Array.from(root.secondValues)))
    // One label out of `labelStep`, counted from the last period.
    readonly property int labelStep: root.labels.length > 0 && graph.plotArea.width > 0
        ? Math.max(1, Math.ceil(root.labels.length * 60 / graph.plotArea.width)) : 1

    implicitHeight: 220

    // The axis bounds: 0 and all the values, with some room.
    function computeRange(values) {
        let low = 0
        let high = 0
        for (const value of values) {
            low = Math.min(low, Number(value))
            high = Math.max(high, Number(value))
        }
        const padding = high > low ? (high - low) * 0.08 : 1
        return { min: low < 0 ? low - padding : 0, max: high > 0 || low === 0 ? high + padding : 0 }
    }

    // A round step (1, 2 or 5 × a power of 10) that gives 3 to 6 grid lines.
    function computeStep(range) {
        const raw = (range.max - range.min) / 6
        const power = Math.pow(10, Math.floor(Math.log10(raw)))
        for (const factor of [1, 2, 5]) {
            if (raw <= factor * power)
                return factor * power
        }
        return 10 * power
    }

    function valueText(value) {
        return (root.signedValues && value > 0 ? "+" : "")
            + Number(value).toLocaleString(Qt.locale(), 'f', root.decimals) + root.suffix
    }

    function fill() {
        firstSet.values = Array.from(root.firstValues).map(Number)
        secondSet.values = Array.from(root.secondValues).map(Number)
        // No empty place next to each bar for a series with no value.
        if (root.hasSecond && bars.count === 1)
            bars.append(secondSet)
        else if (!root.hasSecond && bars.count === 2)
            bars.take(secondSet)
        zeroLine.clear()
        zeroLine.append(0, 0)
        zeroLine.append(Math.max(1, root.labels.length), 0)
    }

    onLabelsChanged: root.fill()
    onFirstValuesChanged: root.fill()
    onSecondValuesChanged: root.fill()
    // After the values: the property is computed again after their handler.
    onHasSecondChanged: root.fill()
    Component.onCompleted: root.fill()

    ColumnLayout {
        anchors.fill: parent
        spacing: 4

        Flow {
            Layout.fillWidth: true
            spacing: 16
            Repeater {
                model: [
                    { label: root.firstLabel, color: root.firstColor, shown: root.hasFirst },
                    { label: root.secondLabel, color: root.secondColor, shown: root.hasSecond }
                ]
                delegate: Row {
                    id: legendItem
                    required property var modelData
                    visible: legendItem.modelData.shown
                    spacing: 6
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 10; height: 10; radius: 3
                        color: legendItem.modelData.color
                    }
                    Text { text: legendItem.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
                }
            }
        }

        GraphsView {
            id: graph
            objectName: "historyGraph"
            Layout.fillWidth: true
            Layout.fillHeight: true
            theme: ChartTheme {}

            axisX: BarCategoryAxis {
                // The index of each period, not its label: the axis drops a
                // category that it already has.
                categories: Array.from(root.labels).map((label, i) => String(i))
                gridVisible: false
                subGridVisible: false
                labelDelegate: Component {
                    Item {
                        // Set by the axis: the category.
                        property string text
                        readonly property int index: text.length > 0 ? Number(text) : -1
                        Text {
                            anchors.centerIn: parent
                            text: parent.index >= 0 && parent.index < root.labels.length
                                  && (root.labels.length - 1 - parent.index) % root.labelStep === 0
                                ? root.labels[parent.index] : ""
                            font.pixelSize: 12
                            color: Theme.overlay0
                        }
                    }
                }
            }
            axisY: ValueAxis {
                subGridVisible: false
                lineVisible: false
                min: root.range.min
                max: root.range.max
                // A whole step when the labels have no decimals, or a label shows twice.
                tickInterval: Math.max(root.computeStep(root.range), root.axisLabelFormat.startsWith("%.0f") ? 1 : 0)
                labelFormat: root.axisLabelFormat
                labelDelegate: root.axisLabelDelegate
            }

            // The level 0. A BarCategoryAxis goes from 0 to the number of periods.
            LineSeries {
                id: zeroLine
                color: Theme.surface0
                width: 1
            }

            BarSeries {
                id: bars
                barWidth: 0.7
                barDelegate: Component {
                    Item {
                        id: bar
                        objectName: "historyBar"

                        // Set by the series (names of the Qt Graphs documentation).
                        property color barColor
                        property real barValue
                        property int barIndex: -1

                        readonly property real pixelsPerUnit: graph.plotArea.height / (root.range.max - root.range.min)

                        Rectangle {
                            id: body
                            objectName: "historyBarBody"
                            // The parent of the bar covers the plot area.
                            y: (root.range.max - Math.max(0, bar.barValue)) * bar.pixelsPerUnit - bar.y
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Math.min(parent.width, 48)
                            height: Math.abs(bar.barValue) * bar.pixelsPerUnit
                            radius: Math.min(4, width / 2, height / 2)
                            color: hover.hovered ? Qt.lighter(bar.barColor, 1.2) : bar.barColor
                        }

                        // The whole column: a small bar is hard to reach.
                        Item {
                            y: -bar.y
                            width: parent.width
                            height: graph.plotArea.height
                            HoverHandler { id: hover }
                        }

                        ToolTip {
                            objectName: "historyToolTip"
                            visible: hover.hovered && bar.barIndex >= 0
                            x: (bar.width - width) / 2
                            y: body.y - height - 4
                            padding: 0
                            topPadding: 5
                            bottomPadding: 5
                            leftPadding: 8
                            rightPadding: 8

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.elevatedBg
                                border.color: Theme.surface0
                            }

                            contentItem: Column {
                                spacing: 1
                                Text {
                                    text: root.titles[bar.barIndex] ?? root.labels[bar.barIndex] ?? ""
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: Theme.text
                                }
                                Text {
                                    text: root.firstLabel + " : " + root.valueText(root.firstValues[bar.barIndex] ?? 0)
                                    font.pixelSize: 13
                                    color: root.firstColor
                                }
                                Text {
                                    visible: root.hasSecond
                                    text: root.secondLabel + " : " + root.valueText(root.secondValues[bar.barIndex] ?? 0)
                                    font.pixelSize: 13
                                    color: root.secondColor
                                }
                            }
                        }
                    }
                }
                BarSet { id: firstSet; label: root.firstLabel; color: root.firstColor }
                BarSet { id: secondSet; label: root.secondLabel; color: root.secondColor }
            }
        }
    }
}
