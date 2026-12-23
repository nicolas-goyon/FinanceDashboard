pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── CommandPalette ───────────────────────────────────────────────────────────
// Ctrl+K (Orbite): type a few letters of a page, then Enter (or a click)
// opens it. The list matches the label of each page and also its id, so a
// script (tools/ui-snapshots) can open a page in any language.
//
//   entries: [{ id, label, section }]; viewChosen(id)
Popup {
    id: root

    property var entries: []

    signal viewChosen(string viewId)

    readonly property var matches: {
        const needle = filter.text.trim().toLowerCase()
        if (needle.length === 0)
            return root.entries
        // A page whose id is the text comes first (a script types the id).
        const byId = root.entries.filter(e => e.id.toLowerCase() === needle)
        const byLabel = root.entries.filter(e => e.id.toLowerCase() !== needle
            && (e.label.toLowerCase().indexOf(needle) !== -1 || e.section.toLowerCase().indexOf(needle) !== -1))
        return byId.concat(byLabel)
    }
    property int highlighted: 0

    function choose(index) {
        if (index < 0 || index >= root.matches.length)
            return
        root.viewChosen(root.matches[index].id)
        root.close()
    }

    modal: true
    focus: true
    padding: 8
    width: Math.min(560, (parent ? parent.width : 560) - 32)
    x: ((parent ? parent.width : width) - width) / 2
    y: 72

    onOpened: { filter.text = ""; root.highlighted = 0; filter.forceActiveFocus() }
    onMatchesChanged: root.highlighted = 0

    background: Rectangle {
        color: Theme.elevatedBg
        border.color: Theme.surface0
        radius: 14
    }

    contentItem: ColumnLayout {
        spacing: 6

        TextField {
            id: filter
            objectName: "commandPaletteField"
            Layout.fillWidth: true
            placeholderText: qsTr("Open a page…")
            placeholderTextColor: Theme.overlay0
            color: Theme.text
            font.pixelSize: 15
            background: Rectangle { color: Theme.inputBg; border.color: Theme.surface1; radius: 8 }
            Keys.onDownPressed: root.highlighted = Math.min(root.highlighted + 1, root.matches.length - 1)
            Keys.onUpPressed: root.highlighted = Math.max(root.highlighted - 1, 0)
            onAccepted: root.choose(root.highlighted)
        }

        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, 360)
            clip: true
            model: root.matches
            currentIndex: root.highlighted
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                height: 36
                radius: 8
                color: row.index === root.highlighted ? Theme.selectedBg : rowHover.hovered ? Theme.surfaceHover : "transparent"
                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                    Text {
                        Layout.fillWidth: true
                        text: row.modelData.label
                        elide: Text.ElideRight
                        font.pixelSize: 14
                        color: Theme.text
                    }
                    Text {
                        text: row.modelData.section
                        font.pixelSize: 12
                        color: Theme.overlay0
                    }
                }
                HoverHandler { id: rowHover }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.choose(row.index) }
            }
        }
    }
}
