pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One collapsible sidebar entry.
// - A click on the label (or on the row background) selects the page of the
//   category: `selected()`.
// - A click on the small arrow asks to open or close the action list, with no
//   change of view: `expandToggled()`.
// - The parent (Sidebar.qml) gives `current`, `currentActionId` and
//   `expanded`: this component shows them, and it knows nothing of the
//   routing. `current` is true for the page of the category and for each of
//   its actions, so the header stays highlighted in the whole category.
//   Sidebar.qml keeps one category open at a time (#241).
// - A label never ends cut by the edge (v0.3.3): it wraps to a second line
//   and the row grows. A label longer than two lines ends with "…" and shows
//   in full in a tool tip on hover.
// - The current entry has the `selectedBg` background, the accent bar and
//   the accent text. The actions of an open category hang from a thin
//   vertical line.
Rectangle {
    id: root

    property string categoryLabel: ""
    property var actions: []      // [{ id, label }, ...]
    property bool current: false
    property string currentActionId: ""
    property bool expanded: false

    // The category page itself is on screen (not one of its actions).
    readonly property bool headerActive: root.current
        && !root.actions.some(action => action.id === root.currentActionId)

    signal selected()
    signal expandToggled()
    signal actionTriggered(string actionId)

    color: "transparent"
    implicitHeight: headerRow.height + (expanded ? actionsColumn.implicitHeight : 0)

    Behavior on implicitHeight { NumberAnimation { duration: 120 } }


    ColumnLayout {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        spacing: 0

        // ── Header row: label (selects page) + arrow (expands) ─────────────
        Rectangle {
            id: headerRow
            Layout.fillWidth: true
            // 40 px for one line, higher for a label on two lines.
            Layout.preferredHeight: Math.max(40, categoryText.implicitHeight + 16)
            color: "transparent"

            // v0.3.3 redesign: a rounded pill inside the row, filled for the
            // page on screen (the category page itself, not one of its
            // actions) and grey under the mouse.
            Rectangle {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8; topMargin: 2; bottomMargin: 2 }
                radius: Theme.radiusControl
                color: root.headerActive ? Theme.selectedBg
                     : (labelArea.containsMouse || arrowArea.containsMouse ? Theme.surfaceHover : "transparent")
            }

            RowLayout {
                anchors.fill: parent
                // The width of the label of before the pill: wider margins
                // put a long label on a third line (tst_sidebar.qml).
                anchors.leftMargin: 16
                anchors.rightMargin: 4
                spacing: 4

                MouseArea {
                    id: labelArea
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.selected()

                    Text {
                        id: categoryText
                        objectName: "sidebarCategoryText"
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                        text: root.categoryLabel
                        color: root.current ? Theme.blue : Theme.text
                        font { pixelSize: 15; weight: root.current ? Font.DemiBold : Font.Normal }
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    ToolTip.visible: labelArea.containsMouse && categoryText.truncated
                    ToolTip.text: root.categoryLabel
                    ToolTip.delay: 500
                }

                MouseArea {
                    id: arrowArea
                    Layout.preferredWidth: 28
                    Layout.fillHeight: true
                    visible: root.actions.length > 0
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.expandToggled()

                    Chevron {
                        anchors.centerIn: parent
                        color: Theme.overlay0
                        rotation: root.expanded ? 0 : -90
                        Behavior on rotation { NumberAnimation { duration: 120 } }
                    }
                }
            }
        }

        // ── Actions list — highlights whichever action is currently active
        //    the same way the header does (accent bar + bold + blue text),
        //    so drilling into an overlay page shows exactly where you are,
        //    not just which category you're in. ────────────────────────────
        Column {
            id: actionsColumn
            Layout.fillWidth: true
            visible: root.expanded
            clip: true

            Repeater {
                model: root.actions
                delegate: Rectangle {
                    id: actionRow
                    required property var modelData
                    readonly property bool isActive: modelData.id === root.currentActionId
                    width: actionsColumn.width
                    // 30 px for one line, higher for a label on two lines.
                    height: Math.max(30, actionText.implicitHeight + 10)
                    color: "transparent"

                    // The thin line the actions hang from, then the pill of
                    // the action (filled for the page on screen).
                    Rectangle {
                        anchors { left: parent.left; leftMargin: 26; top: parent.top; bottom: parent.bottom }
                        width: 1
                        color: Theme.surface0
                    }
                    Rectangle {
                        anchors { fill: parent; leftMargin: 32; rightMargin: 6; topMargin: 1; bottomMargin: 1 }
                        radius: Theme.radiusControl - 2
                        color: actionRow.isActive ? Theme.selectedBg
                             : (actionMouse.containsMouse ? Theme.surfaceHover : "transparent")
                    }

                    Text {
                        id: actionText
                        objectName: "sidebarActionText"
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                        // As wide as before the pill (36 + 8 px of margins): a
                        // narrower text put long labels on a third line.
                        anchors.leftMargin: 38
                        anchors.rightMargin: 6
                        text: actionRow.modelData.label
                        color: actionRow.isActive ? Theme.blue : Theme.subtext0
                        font.pixelSize: 14
                        font.weight: actionRow.isActive ? Font.DemiBold : Font.Normal
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    MouseArea {
                        id: actionMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.actionTriggered(actionRow.modelData.id)

                        ToolTip.visible: actionMouse.containsMouse && actionText.truncated
                        ToolTip.text: actionRow.modelData.label
                        ToolTip.delay: 500
                    }
                }
            }
        }
    }
}
