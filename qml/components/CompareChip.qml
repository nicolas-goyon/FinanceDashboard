import QtQuick

// ── CompareChip ──────────────────────────────────────────────────────────────
// Shows or hides the period before on a chart ("2025, same dates"), next to the
// chips of the period. It is the legend of the line too (ComparedLine). Hidden
// when there is nothing to compare with (an empty `text`).
//
//   CompareChip {
//       text: controller.comparedText
//       checked: controller.compare
//       onToggled: controller.compare = !controller.compare
//   }
Rectangle {
    id: root

    property string text: ""
    property bool checked: true

    signal toggled()

    visible: root.text.length > 0
    implicitWidth: content.implicitWidth + 20
    implicitHeight: 26
    radius: 13
    color: chipHover.hovered ? Theme.surfaceHover : "transparent"
    border.color: root.checked ? Theme.compared : Theme.surface0

    Accessible.role: Accessible.CheckBox
    Accessible.name: root.text
    Accessible.checked: root.checked

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 6
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 14; height: 3; radius: 1.5
            color: root.checked ? Theme.compared : Theme.surface0
        }
        Text {
            objectName: "compareText"
            text: root.text
            font.pixelSize: 13
            color: root.checked ? Theme.text : Theme.overlay0
        }
    }

    HoverHandler { id: chipHover; cursorShape: Qt.PointingHandCursor }
    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.toggled() }
}
