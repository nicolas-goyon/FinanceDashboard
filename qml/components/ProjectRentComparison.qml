pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtGraphs

// ── ProjectRentComparison ────────────────────────────────────────────────────
// Buying then selling, against the other solution: the answer, what costs the most, and the
// two costs for each duration.
SectionCard {
    id: root

    required property ProjectController project
    readonly property var comparison: root.project.comparison

    function fill() {
        const chart = root.project.comparisonChart()
        buyLine.clear()
        rentLine.clear()
        for (const point of (chart.buy || []))
            buyLine.append(point.x, point.y)
        for (const point of (chart.rent || []))
            rentLine.append(point.x, point.y)
        axisY.max = chart.max || 1
    }

    title: qsTr("Buy, or \"%1\"?").arg(root.comparison.other || "")

    Component.onCompleted: root.fill()
    Connections {
        target: root.project
        function onChanged() { root.fill() }
    }

    NoteBox {
        visible: text.length > 0
        tone: -1
        text: root.comparison.error || ""
    }
    Text {
        objectName: "projectVerdict"
        visible: text.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.comparison.verdict || ""
        font.pixelSize: 20
        font.bold: true
        font.family: Theme.displayFamily
        color: Theme.text
    }
    Text {
        visible: text.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: root.comparison.detail || ""
        font.pixelSize: 14
        color: Theme.subtext0
    }
    GridLayout {
        id: grid
        visible: (root.comparison.bars || []).length > 0
        Layout.fillWidth: true
        columns: width >= 760 ? 2 : 1
        columnSpacing: 28
        rowSpacing: 16

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 6
            Repeater {
                model: root.comparison.bars || []
                delegate: RowLayout {
                    id: bar
                    required property var modelData
                    readonly property bool part: modelData.kind === "part"
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        Layout.preferredWidth: 170
                        Layout.leftMargin: bar.part ? 12 : 0
                        Layout.rightMargin: bar.part ? -12 : 0
                        rightPadding: bar.part ? 12 : 0
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: bar.modelData.label
                        font.pixelSize: bar.part ? 13 : 14
                        font.bold: !bar.part
                        color: bar.part ? Theme.subtext0 : Theme.text
                    }
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: bar.part ? 10 : 18
                        Rectangle {
                            width: Math.max(2, parent.width * bar.modelData.share)
                            height: parent.height
                            radius: 2
                            opacity: bar.part ? 0.6 : 1
                            color: ProjectColors.of(bar.modelData.kind === "rent" ? 1 : 0)
                        }
                    }
                    Text {
                        Layout.preferredWidth: 76
                        horizontalAlignment: Text.AlignRight
                        text: bar.modelData.text
                        font.pixelSize: 13
                        font.bold: !bar.part
                        color: Theme.text
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 6
            SliderField {
                objectName: "projectHolding"
                Layout.fillWidth: true
                label: qsTr("Time before the resale")
                valueText: root.comparison.monthsText || ""
                from: 6; to: 120; stepSize: 1
                value: root.comparison.months || 6
                onMoved: (value) => root.project.setHolding(value)
            }
            ChartLegend {
                Layout.minimumWidth: 0
                entries: [{ label: qsTr("Buy, then sell"), color: ProjectColors.of(0) }, { label: root.comparison.other || "", color: ProjectColors.of(1) }]
            }
            GraphsView {
                Layout.fillWidth: true
                Layout.preferredHeight: 210
                theme: ChartTheme {}
                axisX: ValueAxis {
                    gridVisible: false
                    subGridVisible: false
                    min: 0
                    max: 10
                    tickInterval: 2
                    labelDecimals: 0
                }
                axisY: ValueAxis {
                    id: axisY
                    subGridVisible: false
                    lineVisible: false
                    min: 0
                    labelFormat: "%.0f"
                    labelDelegate: Component { MoneyAxisLabel {} }
                }
                LineSeries { id: buyLine; color: ProjectColors.of(0); width: 2 }
                LineSeries { id: rentLine; color: ProjectColors.of(1); width: 2 }
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("years before the resale")
                font.pixelSize: 12
                color: Theme.overlay0
            }
        }
    }
}
