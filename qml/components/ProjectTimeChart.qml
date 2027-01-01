pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtGraphs

// ── ProjectTimeChart ─────────────────────────────────────────────────────────
// Up to 6 curves of amounts, month after month, with their names under them.
//   show(chart): a map of ProjectController.situationsChart() or graphChart()
ColumnLayout {
    id: root

    property var names: ["", "", "", "", "", ""]
    property real minX: 0
    property real maxX: 1
    property real minY: 0
    property real maxY: 1

    function show(chart) {
        const series = chart.series || []
        const lines = [line0, line1, line2, line3, line4, line5]
        root.names = lines.map((line, i) => i < series.length ? series[i].name : "")
        if (series.length > 0) {
            root.minX = chart.min
            root.maxX = chart.maxX
            root.minY = chart.minY
            root.maxY = chart.max
        }
        for (let i = 0; i < lines.length; ++i) {
            lines[i].clear()
            for (const point of (i < series.length ? series[i].points : []))
                lines[i].append(point.x, point.y)
        }
    }

    component Curve: LineSeries {
        id: line
        required property int index
        visible: root.names[index].length > 0
        color: ProjectColors.curve(index)
        width: 2
        pointDelegate: Component { HoverPoint { seriesName: root.names[line.index] } }
    }

    visible: root.names[0].length > 0
    Layout.fillWidth: true
    spacing: 6

    GraphsView {
        Layout.fillWidth: true
        Layout.preferredHeight: 260
        theme: ChartTheme {}
        axisX: DateTimeAxis {
            gridVisible: false
            subGridVisible: false
            min: new Date(root.minX)
            max: new Date(root.maxX)
            // The number of dates: no more than there is room for.
            tickInterval: Math.max(2, Math.floor(root.width / 100))
            // Month names in the language of the app (DateAxisLabel).
            labelFormat: "yyyy-MM-dd HH:mm"
            labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
        }
        axisY: ValueAxis {
            subGridVisible: false
            lineVisible: false
            min: root.minY
            max: root.maxY
            labelFormat: "%.0f"
            labelDelegate: Component { MoneyAxisLabel {} }
        }
        Curve { id: line0; index: 0 }
        Curve { id: line1; index: 1 }
        Curve { id: line2; index: 2 }
        Curve { id: line3; index: 3 }
        Curve { id: line4; index: 4 }
        Curve { id: line5; index: 5 }
    }
    ChartLegend {
        Layout.minimumWidth: 0
        entries: root.names.map((name, index) => ({ label: name, color: ProjectColors.curve(index) })).filter((entry) => entry.label.length > 0)
    }
}
