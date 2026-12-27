import QtQuick
import QtQuick.Layouts

// ── SectionCard ──────────────────────────────────────────────────────────────
// A card with a title, as high as its content: the children go in a column.
// Same look as ChartCard, which has a fixed height.
//   hint: a small text under the title. trailing: a text at the right of it
Rectangle {
    id: root

    property string title: ""
    property string hint: ""
    property string trailing: ""
    default property alias content: column.data

    color: Theme.flatCards ? "transparent" : Theme.base
    radius: Theme.cardRadius
    border.width: Theme.flatCards ? 0 : 1
    border.color: Theme.surface0
    implicitHeight: outer.implicitHeight + (Theme.flatCards ? 16 : 32)

    Rectangle {
        visible: Theme.flatCards
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.sectionRule
    }

    ColumnLayout {
        id: outer
        anchors {
            left: parent.left; right: parent.right; top: parent.top
            margins: Theme.flatCards ? 0 : 16
            topMargin: Theme.flatCards ? 12 : 16
        }
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: root.title
                font.pixelSize: 17
                font.bold: true
                font.family: Theme.displayFamily
                color: Theme.text
            }
            Text {
                visible: text.length > 0
                Layout.alignment: Qt.AlignBaseline
                text: root.trailing
                textFormat: Text.PlainText
                font.pixelSize: 14
                color: Theme.subtext0
            }
        }
        Text {
            visible: text.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.hint
            font.pixelSize: 13
            color: Theme.overlay0
        }
        ColumnLayout {
            id: column
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10
        }
    }
}
