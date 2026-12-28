pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectTable ─────────────────────────────────────────────────────────────
// A small table of amounts, one line of it current. The columns share the width.
//   header: [text]; rows: [{ current, cells: [text] }]
//   clickable: a click on a line gives rowClicked(row)
ColumnLayout {
    id: root

    property var header: []
    property var rows: []
    property bool clickable: false
    property real firstShare: 1 // the width of the first column, in columns

    signal rowClicked(var row)

    readonly property real cellWidth: Math.max(0, (width - 16) / Math.max(1, root.header.length - 1 + root.firstShare))
    readonly property int fontSize: root.cellWidth < 90 ? 12 : 14

    Layout.fillWidth: true
    spacing: 0

    Row {
        Layout.leftMargin: 8
        Layout.bottomMargin: 4
        Repeater {
            model: root.header
            delegate: Text {
                required property string modelData
                required property int index
                width: root.cellWidth * (index === 0 ? root.firstShare : 1)
                anchors.bottom: parent?.bottom
                leftPadding: index === 0 ? 0 : 8
                horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignRight
                wrapMode: Text.WordWrap
                text: modelData
                font.pixelSize: root.fontSize - 1
                color: Theme.overlay0
            }
        }
    }
    Repeater {
        model: root.rows
        delegate: Rectangle {
            id: row
            required property var modelData
            readonly property bool canClick: root.clickable && !row.modelData.current
            objectName: "projectTableRow"
            Layout.fillWidth: true
            implicitHeight: 32
            color: row.modelData.current ? Theme.selectedBg
                 : (row.canClick && rowHover.hovered ? Theme.surfaceHover : "transparent")

            Row {
                x: 8
                height: parent.height
                Repeater {
                    model: row.modelData.cells
                    delegate: Text {
                        required property string modelData
                        required property int index
                        width: root.cellWidth * (index === 0 ? root.firstShare : 1)
                        height: parent?.height ?? 0
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignRight
                        elide: Text.ElideRight
                        text: modelData
                        font.pixelSize: root.fontSize
                        font.bold: row.modelData.current
                        color: index === 0 && row.canClick ? Theme.blue : Theme.text
                    }
                }
            }
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 1
                color: Theme.surface0
            }
            HoverHandler { id: rowHover; enabled: row.canClick; cursorShape: Qt.PointingHandCursor }
            TapHandler { enabled: row.canClick; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.rowClicked(row.modelData) }
        }
    }
}
