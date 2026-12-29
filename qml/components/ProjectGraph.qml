pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectGraph ─────────────────────────────────────────────────────────────
// A graph that the script of a project asks for: curves over time, or bars.
//   graph: an entry of ProjectController.graphs
SectionCard {
    id: root

    required property ProjectController project
    required property var graph

    function fill() {
        curves.show(root.graph.isBars ? ({}) : root.project.graphChart(root.graph.id))
    }

    title: root.graph.name
    Component.onCompleted: root.fill()
    onGraphChanged: root.fill()

    NoteBox { visible: text.length > 0; tone: -1; text: root.graph.error }
    ProjectTimeChart { id: curves }
    Repeater {
        model: root.graph.bars
        delegate: ColumnLayout {
            id: bar
            required property var modelData
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            spacing: 3
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: bar.modelData.label
                    font.pixelSize: 14
                    color: Theme.text
                }
                Text {
                    text: bar.modelData.text
                    font.pixelSize: 14
                    font.bold: true
                    color: bar.modelData.negative ? Theme.red : Theme.text
                }
            }
            Rectangle {
                Layout.preferredWidth: Math.max(2, root.width * 0.9 * bar.modelData.share)
                Layout.maximumWidth: bar.width
                implicitHeight: 12
                radius: 2
                color: bar.modelData.negative ? Theme.red : ProjectColors.curve(0)
            }
            Text {
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: bar.modelData.note
                font.pixelSize: 13
                color: Theme.overlay0
            }
        }
    }
}
