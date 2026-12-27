pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── PartsBar ─────────────────────────────────────────────────────────────────
// An amount and its parts: one bar, then the name and the amount of each part.
//   parts: [{ label, value, text, color (an index of ProjectColors) }]
ColumnLayout {
    id: root

    property var parts: []
    readonly property real total: root.parts.reduce((sum, part) => sum + part.value, 0)

    Layout.fillWidth: true
    spacing: 8

    Row {
        id: bar
        Layout.fillWidth: true
        Layout.preferredHeight: 28
        spacing: 2
        Repeater {
            model: root.parts
            delegate: Rectangle {
                required property var modelData
                height: 28
                // A small part keeps a width that shows.
                width: root.total > 0
                    ? Math.max(2, (bar.width - 4 * root.parts.length) * modelData.value / root.total) : 0
                color: ProjectColors.of(modelData.color)
            }
        }
    }
    Flow {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 16
        Repeater {
            model: root.parts
            delegate: Row {
                id: entry
                required property var modelData
                spacing: 6
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 10; height: 10; radius: 3
                    color: ProjectColors.of(entry.modelData.color)
                }
                Text { text: entry.modelData.label; textFormat: Text.PlainText; font.pixelSize: 14; color: Theme.subtext0 }
                Text { text: entry.modelData.text; font.pixelSize: 14; font.bold: true; color: Theme.text }
            }
        }
    }
}
