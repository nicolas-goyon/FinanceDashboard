pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── DataTable ────────────────────────────────────────────────────────────────
// A read-only table of rows (a list of maps): a header, one line a row
// (TableRow: odd lines on Theme.mantle, the line under the cursor lit). Used by the pages of the Investments sub-menu and by
// the market explorer. In a narrow window the columns keep their width and
// the table scrolls sideways (TableScrollView: a vertical wheel scrolls the
// page).
//
//   columns: [{ title, role, width, align, toneRole, bold, sortKey, muted, info, method }]
//     width:    the width in px; 0 for the column that takes the free width
//               (one at most, at least `fillMinimum` px)
//     align:    "left" (default) or "right"
//     toneRole: a role whose value is 1 (green), -1 (red) or 0
//     sortKey:  a key for headerClicked(); empty: no sort on the column
//     muted:    the secondary text colour
//     info, method: the texts of the "i" of the header (InfoTip)
//   sortKey / sortDescending: the column of the order, to show an arrow
//   boldRole: a role; a row where it is true is in bold
//   rowDimmed: a function (row) → true for a line to put in the background
//   clickable: a hand cursor and rowClicked(index, row) on a click
Item {
    id: root

    property var columns: []
    property var rows: []
    property string sortKey: ""
    property bool sortDescending: true
    property string boldRole: ""
    property bool clickable: false
    property var rowDimmed: null
    property real rowHeight: 34
    property real fillMinimum: 180
    // The most rows shown; the others are left out (the caller says so).
    property int maxRows: 1000

    signal headerClicked(string key)
    signal rowClicked(int index, var row)

    readonly property real columnsWidth: {
        var w = 20
        for (var i = 0; i < columns.length; ++i)
            w += (columns[i].width > 0 ? columns[i].width : root.fillMinimum) + (i > 0 ? 10 : 0)
        return w
    }

    implicitHeight: scroll.implicitHeight

    function toneColor(tone) {
        return tone > 0 ? Theme.green : (tone < 0 ? Theme.red : Theme.text)
    }

    TableScrollView {
        id: scroll
        anchors.fill: parent
        implicitHeight: table.implicitHeight + (scroll.ScrollBar.horizontal.visible ? scroll.ScrollBar.horizontal.height : 0)
        ScrollBar.vertical.policy: ScrollBar.AlwaysOff
        ScrollBar.horizontal.policy: root.columnsWidth > scroll.availableWidth ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        contentWidth: table.width
        contentHeight: table.implicitHeight

        Column {
            id: table
            // Delayed: the width follows the columns, whose widths follow the table.
            Binding on width { value: Math.max(scroll.availableWidth, root.columnsWidth); delayed: true }

            // Header
            RowLayout {
                width: table.width
                height: 30
                spacing: 10
                Item { Layout.preferredWidth: 0 }
                Repeater {
                    model: root.columns
                    delegate: InfoLabel {
                        id: header
                        required property var modelData
                        readonly property bool sorted: (modelData.sortKey || "") !== "" && modelData.sortKey === root.sortKey
                        Layout.fillWidth: !(modelData.width > 0)
                        Layout.minimumWidth: modelData.width > 0 ? modelData.width : root.fillMinimum
                        Layout.preferredWidth: modelData.width > 0 ? modelData.width : root.fillMinimum
                        Layout.maximumWidth: modelData.width > 0 ? modelData.width : Number.POSITIVE_INFINITY
                        alignRight: modelData.align === "right"
                        info: modelData.info || ""
                        method: modelData.method || ""
                        text: modelData.title + (header.sorted ? (root.sortDescending ? " ↓" : " ↑") : "")
                        font.pixelSize: 13
                        font.bold: header.sorted
                        color: header.sorted ? Theme.blue : Theme.overlay0

                        HoverHandler {
                            enabled: (header.modelData.sortKey || "") !== ""
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            gesturePolicy: TapHandler.ReleaseWithinBounds
                            enabled: (header.modelData.sortKey || "") !== ""
                            onTapped: root.headerClicked(header.modelData.sortKey)
                        }
                    }
                }
                Item { Layout.preferredWidth: 0 }
            }

            Repeater {
                model: root.rows.length > root.maxRows ? root.rows.slice(0, root.maxRows) : root.rows
                delegate: TableRow {
                    id: line
                    required property var modelData
                    required property int index
                    width: table.width
                    height: root.rowHeight
                    rowIndex: line.index
                    opacity: root.rowDimmed !== null && root.rowDimmed(line.modelData) ? 0.35 : 1

                    RowLayout {
                        anchors.fill: parent
                        spacing: 10
                        Item { Layout.preferredWidth: 0 }
                        Repeater {
                            model: root.columns
                            delegate: Text {
                                id: cell
                                required property var modelData
                                Layout.fillWidth: !(modelData.width > 0)
                                Layout.minimumWidth: modelData.width > 0 ? modelData.width : root.fillMinimum
                                Layout.preferredWidth: modelData.width > 0 ? modelData.width : root.fillMinimum
                                horizontalAlignment: modelData.align === "right" ? Text.AlignRight : Text.AlignLeft
                                elide: Text.ElideRight
                                // Texts of the network (names of the market explorer): plain text.
                                textFormat: Text.PlainText
                                text: {
                                    var value = line.modelData[cell.modelData.role]
                                    return value === undefined || value === null ? "" : String(value)
                                }
                                font.pixelSize: 14
                                font.bold: cell.modelData.bold === true || (root.boldRole !== "" && line.modelData[root.boldRole] === true)
                                color: cell.modelData.toneRole ? root.toneColor(line.modelData[cell.modelData.toneRole])
                                     : (cell.modelData.muted === true ? Theme.overlay0 : Theme.text)
                            }
                        }
                        Item { Layout.preferredWidth: 0 }
                    }

                    // The hover colour is TableRow's. This one gives the hand cursor.
                    HoverHandler {
                        enabled: root.clickable
                        cursorShape: Qt.PointingHandCursor
                    }
                    TapHandler {
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        enabled: root.clickable
                        onTapped: root.rowClicked(line.index, line.modelData)
                    }
                }
            }
        }
    }
}
