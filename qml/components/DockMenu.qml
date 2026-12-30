pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── DockMenu ─────────────────────────────────────────────────────────────────
// The menu of a section of the Dock: its pages, in one column for each group.
// Investments has one, in place of the tabs under the top bar. The current page
// is marked. When the window is too narrow for the columns, the groups are one
// under the other, and the menu scrolls when it is higher than its room.
//
// It opens above its parent (the dock), centred on it. A click outside closes
// it and does nothing else.
//
//   groups: [{ id, label }]; views: [{ id, label, group }]
//   currentViewId; viewSelected(id)
//   badges: { <view id>: number }: a number at the end of the entry (0: none)
//   roomWidth, roomHeight: the room that the menu may take
Popup {
    id: root

    property var groups: []
    property var views: []
    property string currentViewId: ""
    property var badges: ({})
    property real roomWidth: 800
    property real roomHeight: 600

    signal viewSelected(string viewId)

    readonly property bool stacked: root.roomWidth < 700

    function choose(viewId) {
        root.close()
        root.viewSelected(viewId)
    }

    modal: true
    focus: true
    padding: 10
    width: Math.min(root.stacked ? 420 : 260 * root.groups.length, root.roomWidth)
    height: Math.min(implicitHeight, root.roomHeight)
    x: ((parent ? parent.width : width) - width) / 2
    y: -height - 8

    // No veil: the page stays readable behind a menu.
    Overlay.modal: Item { }

    background: Rectangle {
        color: Theme.elevatedBg
        border.color: Theme.surface0
        radius: Theme.radiusControl
    }

    contentItem: Flickable {
        implicitHeight: grid.implicitHeight
        contentHeight: grid.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        GridLayout {
            id: grid
            width: parent.width
            columns: root.stacked ? 1 : root.groups.length
            columnSpacing: 12
            rowSpacing: 6
            uniformCellWidths: true

            Repeater {
                model: root.groups
                delegate: ColumnLayout {
                    id: column
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 0

                    Text {
                        Layout.fillWidth: true
                        Layout.leftMargin: 12
                        Layout.topMargin: 6
                        Layout.bottomMargin: 6
                        text: column.modelData.label
                        elide: Text.ElideRight
                        font.pixelSize: 12
                        font.bold: true
                        color: Theme.overlay0
                    }
                    Repeater {
                        model: root.views.filter((view) => view.group === column.modelData.id)
                        delegate: Entry { }
                    }
                }
            }
        }
    }

    // A button, and not a MenuItem: a MenuItem needs a Menu, which has one column.
    component Entry: AbstractButton {
        id: entry
        required property var modelData
        readonly property bool current: modelData.id === root.currentViewId
        readonly property int badge: root.badges[modelData.id] || 0

        objectName: "dockMenu_" + modelData.id
        Layout.fillWidth: true
        implicitHeight: 34
        text: modelData.label
        onClicked: root.choose(entry.modelData.id)
        Keys.onReturnPressed: entry.click()
        Keys.onEnterPressed: entry.click()
        HoverHandler { cursorShape: Qt.PointingHandCursor }

        background: Rectangle {
            radius: Theme.radiusControl - 2
            color: entry.current ? Theme.selectedBg : entry.hovered ? Theme.surfaceHover : "transparent"
            border.width: entry.visualFocus ? 2 : 0
            border.color: Theme.blue
        }
        contentItem: RowLayout {
            spacing: 8
            Text {
                Layout.fillWidth: true
                Layout.leftMargin: 12
                text: entry.text
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 14
                font.bold: entry.current
                color: Theme.text
            }
            CountBadge {
                objectName: "dockMenuBadge"
                Layout.rightMargin: entry.current ? 0 : 12
                visible: entry.badge > 0
                count: entry.badge
            }
            Icon {
                Layout.rightMargin: 12
                visible: entry.current
                name: "check"
                size: 15
                color: Theme.text
            }
        }
    }
}
