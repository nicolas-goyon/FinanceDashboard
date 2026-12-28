pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtGraphs

// ── ProjectSituations ────────────────────────────────────────────────────────
// The outlook of a project: what each situation of its script leaves after some
// years, in a table and month after month.
SectionCard {
    id: root

    required property ProjectController project
    readonly property var shown: root.project.situations
    readonly property var rows: root.shown.rows || []
    readonly property bool wide: root.width >= 900

    property var names: ["", "", "", "", ""]
    property real minX: 0
    property real maxX: 1
    property real minY: 0
    property real maxY: 1

    function fill() {
        const chart = root.project.situationsChart()
        const series = chart.series || []
        const lines = [line0, line1, line2, line3, line4]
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

    component Situation: LineSeries {
        id: line
        required property int index
        visible: root.names[index].length > 0
        color: ProjectColors.of(index)
        width: 2
        pointDelegate: Component { HoverPoint { seriesName: root.names[line.index] } }
    }

    title: root.shown.title || qsTr("The situations")

    Component.onCompleted: root.fill()
    Connections {
        target: root.project
        function onChanged() { root.fill() }
    }

    NoteBox {
        visible: text.length > 0
        tone: -1
        text: root.shown.error || ""
    }
    Text {
        objectName: "projectSituationsVerdict"
        visible: text.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: root.shown.verdict || ""
        font.pixelSize: 20
        font.bold: true
        font.family: Theme.displayFamily
        color: Theme.text
    }
    ProjectTable {
        visible: root.wide && root.rows.length > 0
        firstShare: 2.2
        header: root.shown.header || []
        rows: root.rows
    }
    // On a narrow window: one block for each situation.
    Repeater {
        model: root.wide ? [] : root.rows
        delegate: ColumnLayout {
            id: block
            required property var modelData
            Layout.fillWidth: true
            Layout.bottomMargin: 8
            spacing: 2
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: block.modelData.cells[0]
                font.pixelSize: 14
                font.bold: true
                color: Theme.text
            }
            Repeater {
                model: block.modelData.cells.slice(1)
                delegate: RowLayout {
                    id: figure
                    required property string modelData
                    required property int index
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: (root.shown.header || [])[figure.index + 1] || ""
                        font.pixelSize: 13
                        color: Theme.subtext0
                    }
                    Text {
                        text: figure.modelData
                        font.pixelSize: 13
                        font.bold: block.modelData.current
                        color: Theme.text
                    }
                }
            }
        }
    }
    Text {
        visible: view.visible
        Layout.fillWidth: true
        Layout.topMargin: 6
        wrapMode: Text.WordWrap
        text: qsTr("Net worth: the savings and the value of the purchases, less the loans")
        font.pixelSize: 13
        color: Theme.subtext0
    }
    GraphsView {
        id: view
        visible: root.names[0].length > 0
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
            labelFormat: "yyyy-MM-dd"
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
        Situation { id: line0; index: 0 }
        Situation { id: line1; index: 1 }
        Situation { id: line2; index: 2 }
        Situation { id: line3; index: 3 }
        Situation { id: line4; index: 4 }
    }
    ChartLegend {
        visible: view.visible
        Layout.minimumWidth: 0
        entries: root.names.map((name, index) => ({ label: name, color: ProjectColors.of(index) })).filter((entry) => entry.label.length > 0)
    }
    Repeater {
        model: root.shown.notes || []
        delegate: NoteBox {
            required property var modelData
            tone: modelData.tone
            text: modelData.text
        }
    }
}
