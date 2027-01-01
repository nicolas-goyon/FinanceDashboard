pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtGraphs

// ── ProjectSavingsChart ──────────────────────────────────────────────────────
// The savings of a project month after month, one layer for each account, with a
// line at the date of the purchase.
ColumnLayout {
    id: root

    required property ProjectController project

    // The values of each layer alone, for the tooltips.
    property var ownValues: [[], [], [], [], []]
    property var names: ["", "", "", "", ""]
    property real minX: 0
    property real maxX: 1
    property real maxY: 1

    readonly property var bounds: [bound0, bound1, bound2, bound3, bound4]

    function fill() {
        const chart = root.project.savingsChart()
        const layers = chart.layers || []
        const hovers = [hover0, hover1, hover2, hover3, hover4]
        marker.clear()
        for (let i = 0; i < root.bounds.length; ++i) {
            root.bounds[i].clear()
            hovers[i].clear()
        }
        root.names = root.bounds.map((bound, i) => i < layers.length ? layers[i].name : "")
        root.ownValues = root.bounds.map((bound, i) => i < layers.length ? layers[i].own : [])
        if (layers.length === 0)
            return
        root.minX = chart.min
        root.maxX = chart.maxX
        root.maxY = chart.max
        for (let i = 0; i < layers.length; ++i) {
            for (const point of layers[i].points) {
                root.bounds[i].append(point.x, i === 0 ? ChartFill.areaValue(point.y) : point.y)
                hovers[i].append(point.x, point.y)
            }
        }
        marker.append(chart.markerX, 0)
        marker.append(chart.markerX, chart.markerY)
    }

    Component.onCompleted: root.fill()
    Connections {
        target: root.project
        function onChanged() { root.fill() }
    }

    // Outside the GraphsView: they are never drawn as lines.
    LineSeries { id: bound0 }
    LineSeries { id: bound1 }
    LineSeries { id: bound2 }
    LineSeries { id: bound3 }
    LineSeries { id: bound4 }

    component Layer: AreaSeries {
        required property int index
        visible: root.names[index].length > 0
        name: root.names[index]
        color: Qt.alpha(ProjectColors.of(index), 0.4)
        borderColor: ProjectColors.of(index)
        borderWidth: 1.5
    }
    // The line on top of a layer, for its tooltips (OverviewPage).
    component Hover: LineSeries {
        id: line
        required property int index
        visible: root.names[index].length > 0
        color: ProjectColors.of(index)
        width: 1.5
        pointDelegate: Component {
            HoverPoint {
                seriesName: root.names[line.index]
                overrideValues: root.ownValues[line.index]
            }
        }
    }

    spacing: 6

    Text {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        text: root.project.savings.results[0].label + " · " + root.project.savings.results[0].value
        font.pixelSize: 14
        font.bold: true
        color: Theme.text
    }
    GraphsView {
        id: view
        Layout.fillWidth: true
        Layout.preferredHeight: 230
        theme: ChartTheme {}
        axisX: DateTimeAxis {
            gridVisible: false
            subGridVisible: false
            min: new Date(root.minX)
            max: new Date(root.maxX)
            // The number of dates: no more than there is room for.
            tickInterval: Math.max(2, Math.floor(view.width / 100))
            // Month names in the language of the app (DateAxisLabel).
            labelFormat: "yyyy-MM-dd HH:mm"
            labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
        }
        axisY: ValueAxis {
            subGridVisible: false
            lineVisible: false
            min: 0
            max: root.maxY
            labelFormat: "%.0f"
            labelDelegate: Component { MoneyAxisLabel {} }
        }

        Layer { index: 0; upperSeries: bound0 }
        Layer { index: 1; upperSeries: bound1; lowerSeries: bound0 }
        Layer { index: 2; upperSeries: bound2; lowerSeries: bound1 }
        Layer { index: 3; upperSeries: bound3; lowerSeries: bound2 }
        Layer { index: 4; upperSeries: bound4; lowerSeries: bound3 }
        Hover { id: hover0; index: 0 }
        Hover { id: hover1; index: 1 }
        Hover { id: hover2; index: 2 }
        Hover { id: hover3; index: 3 }
        Hover { id: hover4; index: 4 }
        LineSeries { id: marker; color: Theme.text; width: 1.5 }
    }
    ChartLegend {
        Layout.minimumWidth: 0
        entries: root.names.map((name, index) => ({ label: name, color: ProjectColors.of(index) })).filter((entry) => entry.label.length > 0)
    }
}
