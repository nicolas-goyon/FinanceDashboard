pragma ComponentBehavior: Bound

import QtQuick

// ── ChipGroup ────────────────────────────────────────────────────────────────
// A row of chips, one of them chosen: the period of a chart (6 M, 1 Y…), the
// kind of asset of the market explorer, a filter with a few values. A Flow:
// the chips go to a second line in a narrow window.
//
//   model:   [{ <valueRole>: …, <textRole>: … }]
//   current: the value of the chosen chip
//   picked(value): a click on a chip (the parent sets `current`)
Flow {
    id: root

    property var model: []
    property var current
    property string valueRole: "value"
    property string textRole: "label"
    property real fontSize: 13

    signal picked(var value)

    spacing: 6

    Repeater {
        model: root.model
        delegate: Rectangle {
            id: chip
            required property var modelData
            readonly property bool selected: chip.modelData[root.valueRole] === root.current

            implicitWidth: chipLabel.implicitWidth + 20
            implicitHeight: 26
            radius: 13
            color: chip.selected ? Theme.selectedBg : (chipHover.hovered ? Theme.surfaceHover : "transparent")
            border.color: chip.selected ? Theme.blue : Theme.surface0

            Text {
                id: chipLabel
                anchors.centerIn: parent
                text: chip.modelData[root.textRole]
                font.pixelSize: root.fontSize
                font.bold: chip.selected
                color: chip.selected ? Theme.blue : Theme.subtext0
            }

            HoverHandler { id: chipHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.picked(chip.modelData[root.valueRole]) }
        }
    }
}
