import QtQuick
import QtQuick.Layouts

// ── NoteBox ──────────────────────────────────────────────────────────────────
// A text on a soft background. tone: 1 good (green), -1 to correct (red), 0 to
// know (grey).
Rectangle {
    id: root

    property string text: ""
    property int tone: 0

    Layout.fillWidth: true
    implicitHeight: label.implicitHeight + 18
    radius: Theme.radiusControl
    color: root.tone > 0 ? Theme.successBg : (root.tone < 0 ? Theme.dangerBg : Theme.mantle)

    Text {
        id: label
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 12 }
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: root.text
        font.pixelSize: 14
        color: root.tone > 0 ? Theme.green : (root.tone < 0 ? Theme.red : Theme.subtext0)
    }
}
