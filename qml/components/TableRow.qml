import QtQuick

// ── TableRow ─────────────────────────────────────────────────────────────────
// The background of one line of a table. Odd lines are on Theme.mantle (set
// `striped: false` for a table with rules between the lines). Under the
// cursor, the line takes Theme.rowHover and a bar of the accent colour on its
// left edge, so that the eye can follow it across the columns.
//
//   rowIndex: the index of the line in the table (0 for the first)
//   hovered:  true while the cursor is on the line, its children included
Rectangle {
    id: row

    property int rowIndex: 0
    property bool striped: true
    // Its texts can be selected, also when a click on the line opens a page
    // (TextSelectionLayer).
    property bool selectableText: true
    readonly property alias hovered: hover.hovered

    color: hover.hovered ? Theme.rowHover
         : (row.striped && row.rowIndex % 2 === 1 ? Theme.mantle : "transparent")

    HoverHandler { id: hover }

    Rectangle {
        objectName: "rowHoverBar"
        visible: hover.hovered
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: 3
        color: Theme.accent
        z: 1
    }
}
