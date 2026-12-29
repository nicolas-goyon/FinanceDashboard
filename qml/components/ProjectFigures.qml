pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectFigures ───────────────────────────────────────────────────────────
// Results with their names, as many on a line as there is room for.
//   figures: [{ label, value, note (or not there) }]
Flow {
    id: root

    property var figures: []
    property int valueSize: 18

    Layout.fillWidth: true
    Layout.minimumWidth: 0
    spacing: 20

    Repeater {
        model: root.figures
        delegate: Column {
            id: figure
            required property var modelData
            spacing: 2
            Text {
                width: Math.min(implicitWidth, root.width)
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: figure.modelData.label
                font.pixelSize: 13
                color: Theme.overlay0
            }
            Text {
                text: figure.modelData.value
                font.pixelSize: root.valueSize
                font.bold: true
                font.family: Theme.displayFamily
                color: Theme.text
            }
            Text {
                visible: text.length > 0
                width: Math.min(implicitWidth, root.width, 260)
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: figure.modelData.note || ""
                font.pixelSize: 13
                color: Theme.overlay0
            }
        }
    }
}
