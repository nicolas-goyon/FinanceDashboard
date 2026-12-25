import QtQuick
import QtQuick.Layouts

// ── ChartLegend ──────────────────────────────────────────────────────────────
// The names and the colours of the lines of a chart, above it. A Flow: the
// names go to a second line in a narrow place.
//   entries: [{ label, color }]
Flow {
    id: root

    property var entries: []

    Layout.fillWidth: true
    spacing: 16

    Repeater {
        model: root.entries
        delegate: Row {
            id: entry
            required property var modelData
            spacing: 6
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 14; height: 4; radius: 2
                color: entry.modelData.color
            }
            Text { text: entry.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
        }
    }
}
