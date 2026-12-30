pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── Dock ─────────────────────────────────────────────────────────────────────
// The navigation of the app (Orbite, v0.3.3): a floating bar at the bottom of
// the window, with one entry for each section and a round "+" button
// (import a statement). The current section is filled with the accent.
// When the labels do not fit in the window, the entries show their icon only
// (`compact`), with the label as a tooltip.
//
// A section with `groups` opens a menu of its pages (DockMenu, in Main.qml): its
// entry has an arrow.
//
//   sections: [{ id, label, icon, groups }], from Main.qml
//   currentSectionId: the id of the section on screen
//   openMenuId: the id of the section whose menu is open, "" for none
//   badges: { <section id>: number }: a number after the label (0: none), or a
//   dot on the icon in the compact dock
//   sectionSelected(id), addClicked()
Rectangle {
    id: root

    property var sections: []
    property string currentSectionId: ""
    property string openMenuId: ""
    property var badges: ({})
    // The room the dock may take: the width of the window minus its margins.
    property real availableWidth: 800

    signal sectionSelected(string sectionId)
    signal addClicked()

    readonly property bool compact: fullRow.implicitWidth + 16 > root.availableWidth

    implicitWidth: (compact ? compactRow.implicitWidth : fullRow.implicitWidth) + 12
    implicitHeight: 52
    radius: height / 2
    color: Theme.sidebarBg
    border.color: Theme.surface0

    // Measures the dock with its labels, to choose `compact`. Never shown.
    Row {
        id: fullRow
        visible: false
        spacing: 2
        Repeater {
            model: root.sections
            delegate: DockEntry { required property var modelData; section: modelData; showLabel: true }
        }
        Item { width: 52; height: 1 }
    }
    Row {
        id: compactRow
        visible: false
        spacing: 2
        Repeater {
            model: root.sections
            delegate: DockEntry { required property var modelData; section: modelData; showLabel: false }
        }
        Item { width: 52; height: 1 }
    }

    RowLayout {
        anchors { fill: parent; leftMargin: 6; rightMargin: 6 }
        spacing: 2

        Repeater {
            model: root.sections
            delegate: DockEntry {
                required property var modelData
                section: modelData
                showLabel: !root.compact
                current: modelData.id === root.currentSectionId
                onClicked: root.sectionSelected(modelData.id)
            }
        }

        // The round "+" button: import a statement.
        Rectangle {
            objectName: "dockAdd"
            Layout.leftMargin: 6
            Layout.alignment: Qt.AlignVCenter
            width: 40; height: 40; radius: 20
            color: addHover.hovered ? Theme.accentHover : Theme.accent
            Icon { anchors.centerIn: parent; name: "plus"; size: 20; color: Theme.textOnAccent }
            HoverHandler { id: addHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.addClicked() }
            ToolTipText { visible: addHover.hovered; text: qsTr("Import a statement") }
        }
    }

    component DockEntry: Rectangle {
        id: entry

        property var section: ({})
        property bool showLabel: true
        property bool current: false

        readonly property int badge: root.badges[section.id] || 0
        readonly property bool hasMenu: section.groups !== undefined

        signal clicked()

        objectName: "dockEntry_" + (section.id || "")
        implicitWidth: showLabel ? entryRow.implicitWidth + 28 : 40
        implicitHeight: 40
        Layout.alignment: Qt.AlignVCenter
        radius: height / 2
        color: entry.current ? Theme.accent : entryHover.hovered || (entry.hasMenu && root.openMenuId === entry.section.id)
             ? Theme.surfaceHover : "transparent"

        Row {
            id: entryRow
            anchors.centerIn: parent
            spacing: 8
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: entry.section.icon || ""
                size: 18
                color: entry.current ? Theme.textOnAccent : Theme.subtext0
            }
            Text {
                visible: entry.showLabel
                anchors.verticalCenter: parent.verticalCenter
                text: entry.section.label || ""
                font.pixelSize: 14
                font.bold: entry.current
                color: entry.current ? Theme.textOnAccent : Theme.subtext0
            }
            CountBadge {
                objectName: "dockBadge"
                visible: entry.showLabel && entry.badge > 0
                anchors.verticalCenter: parent.verticalCenter
                count: entry.badge
                ringColor: entry.current ? Theme.textOnAccent : Theme.peach
            }
            Chevron {
                visible: entry.showLabel && entry.hasMenu
                anchors.verticalCenter: parent.verticalCenter
                // The menu opens above the dock.
                rotation: 180
                color: entry.current ? Theme.textOnAccent : Theme.subtext0
            }
        }
        Rectangle {
            objectName: "dockBadgeDot"
            visible: !entry.showLabel && entry.badge > 0
            anchors { top: parent.top; right: parent.right; margins: 4 }
            width: 8
            height: 8
            radius: 4
            color: Theme.peach
            border.color: root.color
        }

        HoverHandler { id: entryHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: entry.clicked() }
        ToolTipText { visible: !entry.showLabel && entryHover.hovered; text: entry.section.label || "" }
    }

    // A small label above an entry, for the compact dock.
    component ToolTipText: Rectangle {
        property alias text: tipLabel.text
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.top; bottomMargin: 10 }
        width: tipLabel.implicitWidth + 16
        height: tipLabel.implicitHeight + 8
        radius: 6
        color: Theme.elevatedBg
        border.color: Theme.surface0
        z: 10
        Text {
            id: tipLabel
            anchors.centerIn: parent
            font.pixelSize: 12
            color: Theme.text
        }
    }
}
