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
//   sections: [{ id, label, icon }], from Main.qml
//   currentSectionId: the id of the section on screen
//   sectionSelected(id), addClicked()
Rectangle {
    id: root

    property var sections: []
    property string currentSectionId: ""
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

        signal clicked()

        objectName: "dockEntry_" + (section.id || "")
        implicitWidth: showLabel ? entryRow.implicitWidth + 28 : 40
        implicitHeight: 40
        Layout.alignment: Qt.AlignVCenter
        radius: height / 2
        color: entry.current ? Theme.accent : entryHover.hovered ? Theme.surfaceHover : "transparent"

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
