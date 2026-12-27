pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectCalendar ──────────────────────────────────────────────────────────
// The dates of a project. steps: [{ date, text }]
SectionCard {
    id: root

    property var steps: []

    title: qsTr("Calendar")

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        Repeater {
            model: root.steps
            delegate: Item {
                id: step
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: row.implicitHeight + 16
                RowLayout {
                    id: row
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                    spacing: 12
                    Text {
                        Layout.preferredWidth: 130
                        Layout.alignment: Qt.AlignTop
                        text: step.modelData.date
                        font.pixelSize: 14
                        font.bold: true
                        color: Theme.text
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: step.modelData.text
                        font.pixelSize: 14
                        color: Theme.text
                    }
                }
                Rectangle {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 1
                    color: Theme.surface0
                }
            }
        }
    }
}
