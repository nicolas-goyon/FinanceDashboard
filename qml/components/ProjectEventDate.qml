import QtQuick
import QtQuick.Layouts

// ── ProjectEventDate ─────────────────────────────────────────────────────────
// When a purchase or a sale is: a month, or a delay after another purchase.
//   event: an entry of ProjectController.events
ColumnLayout {
    id: root

    required property ProjectController project
    required property int step
    property var event: ({})
    readonly property bool relative: (root.event.after || "").length > 0

    spacing: 3

    MonthField {
        objectName: "projectDate_" + root.step
        visible: !root.relative
        Layout.fillWidth: true
        Layout.maximumWidth: 256
        year: root.event.year || 0
        month: root.event.monthNumber || 1
        onPicked: (year, month) => root.project.setEventDate(root.step, year, month)
    }
    ProjectField {
        objectName: "projectDelay_" + root.step
        visible: root.relative
        Layout.fillWidth: true
        Layout.maximumWidth: 256
        formula: true
        value: root.event.delay || ""
        onCommitted: (text) => root.project.setEventDelay(root.step, text)
    }
    Text {
        visible: root.relative
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: qsTr("%1, in %2").arg(root.event.after || "").arg(root.event.month || "")
        font.pixelSize: 13
        color: Theme.overlay0
    }
}
