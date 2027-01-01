pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtGraphs

// ── WaterfallChart ───────────────────────────────────────────────────────────
// Changes in a row (one a month) as floating bars: each bar starts at the
// level that the bar before it reached, and ends at the new level. The colour
// gives the direction: green up, red down. The first bar starts at 0.
//
//   WaterfallChart {
//       anchors.fill: parent
//       labels: controller.monthLabels
//       values: controller.changes
//   }
//
// With `compounded`, the values are percentages that apply one after the
// other (a performance): +10 % then +10 % reaches +21 %, not +20 %.
//
// The start of a bar of a BarSeries depends on the version of Qt: the bottom of
// the plot area in Qt Graphs 6.10, the level 0 in 6.11. So the delegate does not
// use its own height: it places the floating part in the plot area, from the
// levels and the axis. tests/qml/tst_waterfallchart.qml checks it. CustomSeries,
// made for such charts, needs Qt 6.11, and the app also builds with 6.10.
Item {
    id: root

    property var labels: []
    property var values: []
    property bool compounded: false
    property string suffix: " €"
    property int decimals: 0
    // The name of the level in the tooltip.
    property string totalLabel: qsTr("Since the start")
    // The same months of the period before: a line through the level that each of
    // them reached, and a line in the tooltip. Empty: no comparison.
    property var comparedValues: []
    property string comparedLabel: ""
    // The label format and the label delegate of the value axis.
    property string axisLabelFormat: "%.0f"
    property Component axisLabelDelegate: null

    // [{ from, to }] for each value.
    readonly property var levels: root.computeLevels(root.values, root.compounded)
    readonly property var comparedLevels: root.computeLevels(root.comparedValues, root.compounded)
    readonly property var range: root.computeRange(root.levels.concat(root.comparedLevels))
    readonly property real slotWidth: root.values.length > 0 ? graph.plotArea.width / root.values.length : 0
    // One label out of `labelStep`, so that the labels do not overlap.
    readonly property int labelStep: root.computeLabelStep(root.slotWidth)
    // The value of each bar next to it, when there is room for the text.
    readonly property bool barLabelsVisible: root.slotWidth >= 60

    function computeLevels(values, compounded) {
        const result = []
        let level = 0
        for (let i = 0; i < values.length; i++) {
            const change = Number(values[i])
            const next = compounded ? ((1 + level / 100) * (1 + change / 100) - 1) * 100 : level + change
            result.push({ from: level, to: next })
            level = next
        }
        return result
    }

    // The axis bounds: 0 and all the levels, with room for the bar labels.
    // The minimum is below the lowest level: a bar has always a height.
    function computeRange(levels) {
        let low = 0
        let high = 0
        for (const level of levels) {
            low = Math.min(low, level.to)
            high = Math.max(high, level.to)
        }
        const span = high - low
        const padding = span > 0 ? span * 0.12 : 1
        return { min: low - padding, max: high + padding }
    }

    function computeLabelStep(slotWidth) {
        const labelWidth = 56
        for (const step of [1, 2, 3, 6, 12]) {
            if (slotWidth * step >= labelWidth)
                return step
        }
        return slotWidth > 0 ? 12 * Math.ceil(labelWidth / (slotWidth * 12)) : 1
    }

    function changeText(value) {
        return (value > 0 ? "+" : "") + Number(value).toLocaleString(Qt.locale(), 'f', root.decimals) + root.suffix
    }

    // An XYPoint bound to the number of bars does not move the drawn line: the
    // points are set again.
    function fillZeroLine() {
        zeroLine.clear()
        zeroLine.append(0, 0)
        zeroLine.append(Math.max(1, root.values.length), 0)
    }

    // In the middle of each bar.
    function fillComparedLine() {
        comparedLine.clear()
        root.comparedLevels.forEach((level, i) => comparedLine.append(i + 0.5, level.to))
    }

    onValuesChanged: root.fillZeroLine()
    onComparedLevelsChanged: root.fillComparedLine()
    Component.onCompleted: {
        root.fillZeroLine()
        root.fillComparedLine()
    }

    GraphsView {
        id: graph
        objectName: "waterfallGraph"
        anchors.fill: parent
        theme: ChartTheme {}

        axisX: BarCategoryAxis {
            // The index of each bar, not its label: the axis drops a category
            // that it already has (a hidden label, the same month twice).
            categories: Array.from(root.values).map((value, i) => String(i))
            labelDelegate: Component {
                Item {
                    objectName: "waterfallLabel"

                    // Set by the axis: the category.
                    property string text
                    readonly property int index: text.length > 0 ? Number(text) : -1

                    Text {
                        objectName: "waterfallLabelText"
                        anchors.centerIn: parent
                        text: parent.index >= 0 && parent.index < root.labels.length
                              && parent.index % root.labelStep === 0 ? root.labels[parent.index] : ""
                        font.pixelSize: 12
                        color: Theme.overlay0
                    }
                }
            }
            gridVisible: false
            subGridVisible: false
        }
        axisY: ValueAxis {
            subGridVisible: false
            lineVisible: false
            min: root.range.min
            max: root.range.max
            tickInterval: root.axisLabelFormat.startsWith("%.0f") ? ChartFill.wholeStep(min, max) : 0
            labelFormat: root.axisLabelFormat
            labelDelegate: root.axisLabelDelegate
        }

        // The level 0, where the first bar starts. A BarCategoryAxis goes from
        // 0 to the number of bars.
        LineSeries {
            id: zeroLine
            objectName: "waterfallZeroLine"
            color: Theme.overlay0
            width: 1
        }

        BarSeries {
            barWidth: 0.7
            barDelegate: Component {
                Item {
                    id: bar
                    objectName: "waterfallBar"

                    // Set by the series (names of the Qt Graphs documentation).
                    property real barValue
                    property int barIndex: -1

                    readonly property var level: barIndex >= 0 && barIndex < root.levels.length
                                                 ? root.levels[barIndex] : { from: 0, to: 0 }
                    readonly property real change: barIndex >= 0 && barIndex < root.values.length
                                                   ? Number(root.values[barIndex]) : 0
                    readonly property color tone: change > 0 ? Theme.green : change < 0 ? Theme.red : Theme.overlay0
                    readonly property real pixelsPerUnit: graph.plotArea.height / (root.range.max - root.range.min)

                    Rectangle {
                        id: body
                        objectName: "waterfallBody"
                        // The parent of the bar covers the plot area.
                        y: (root.range.max - Math.max(bar.level.from, bar.level.to)) * bar.pixelsPerUnit - bar.y
                        width: parent.width
                        // A month with no change is a thin line.
                        height: Math.max(2, Math.abs(bar.level.to - bar.level.from) * bar.pixelsPerUnit)
                        radius: Math.min(2, width / 4, height / 4)
                        color: hover.hovered ? Qt.lighter(bar.tone, 1.2) : bar.tone
                    }

                    Text {
                        visible: root.barLabelsVisible && bar.change !== 0
                        anchors.horizontalCenter: body.horizontalCenter
                        y: bar.change < 0 ? body.y + body.height + 2 : body.y - height - 2
                        text: root.changeText(bar.change)
                        font.pixelSize: 11
                        color: bar.tone
                    }

                    // On the whole column under the bar too: a thin bar is hard
                    // to reach with the cursor.
                    Item {
                        y: body.y
                        width: parent.width
                        height: graph.plotArea.height - bar.y - body.y

                        HoverHandler { id: hover }
                    }

                    ToolTip {
                        visible: hover.hovered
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
                                text: bar.barIndex >= 0 && bar.barIndex < root.labels.length
                                      ? root.labels[bar.barIndex] : ""
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }
                            Text {
                                text: root.changeText(bar.change)
                                font.pixelSize: 15
                                font.bold: true
                                color: bar.tone
                            }
                            Text {
                                text: root.totalLabel + " " + root.changeText(bar.level.to)
                                font.pixelSize: 13
                                color: Theme.text
                            }
                            Text {
                                objectName: "waterfallComparedText"
                                visible: bar.barIndex >= 0 && bar.barIndex < root.comparedLevels.length
                                text: visible ? qsTr("%1: %2, in all %3").arg(root.comparedLabel)
                                                    .arg(root.changeText(Number(root.comparedValues[bar.barIndex])))
                                                    .arg(root.changeText(root.comparedLevels[bar.barIndex].to))
                                              : ""
                                font.pixelSize: 13
                                color: Theme.compared
                            }
                        }
                    }
                }
            }

            BarSet { values: root.levels.map(level => Math.max(level.from, level.to)) }
        }

        LineSeries {
            id: comparedLine
            objectName: "waterfallComparedLine"
            color: Theme.compared
            width: 1.5
        }
    }
}
