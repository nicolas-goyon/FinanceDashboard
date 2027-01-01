pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtGraphs

// ── ProjectLoansChart ────────────────────────────────────────────────────────
// What is left to pay back on the loans of a project: the first five.
ColumnLayout {
    id: root

    required property ProjectController project

    property var names: ["", "", "", "", ""]
    property real minX: 0
    property real maxX: 1
    property real maxY: 1

    function fill() {
        const chart = root.project.debtChart()
        const loans = chart.loans || []
        const lines = [line0, line1, line2, line3, line4]
        root.names = lines.map((line, i) => i < loans.length ? loans[i].name : "")
        if (loans.length > 0) {
            root.minX = chart.min
            root.maxX = chart.maxX
            root.maxY = chart.max
        }
        for (let i = 0; i < lines.length; ++i) {
            lines[i].clear()
            for (const point of (i < loans.length ? loans[i].points : []))
                lines[i].append(point.x, point.y)
        }
    }

    Component.onCompleted: root.fill()
    Connections {
        target: root.project
        function onChanged() { root.fill() }
    }

    component Loan: LineSeries {
        id: line
        required property int index
        visible: root.names[index].length > 0
        color: ProjectColors.of(index)
        width: 2
        pointDelegate: Component { HoverPoint { seriesName: root.names[line.index] } }
    }

    spacing: 6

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
        Loan { id: line0; index: 0 }
        Loan { id: line1; index: 1 }
        Loan { id: line2; index: 2 }
        Loan { id: line3; index: 3 }
        Loan { id: line4; index: 4 }
    }
    ChartLegend {
        Layout.minimumWidth: 0
        entries: root.names.map((name, index) => ({ label: name, color: ProjectColors.of(index) })).filter((entry) => entry.label.length > 0)
    }
}
