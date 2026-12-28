pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectEventCard ─────────────────────────────────────────────────────────
// A purchase or a sale on the Home page of a project: when, how much, and what is
// left after.
//   event: an entry of ProjectController.events
SectionCard {
    id: root

    required property ProjectController project
    required property int step
    property var event: ({})

    title: root.event.sale ? qsTr("Sale of \"%1\"").arg(root.event.name) : root.event.name || ""

    Text {
        text: root.event.total || ""
        font.pixelSize: 24
        font.bold: true
        font.family: Theme.displayFamily
        color: Theme.text
    }
    ProjectEventDate {
        Layout.fillWidth: true
        project: root.project
        step: root.step
        event: root.event
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: root.event.figures || []
            delegate: RowLayout {
                id: figure
                required property var modelData
                Layout.fillWidth: true
                spacing: 8
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: figure.modelData.label; font.pixelSize: 14; color: Theme.subtext0 }
                Text { text: figure.modelData.value; font.pixelSize: 14; font.bold: true; color: Theme.text }
            }
        }
    }
}
