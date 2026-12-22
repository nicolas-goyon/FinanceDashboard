pragma ComponentBehavior: Bound

import QtQuick

// ── SectionTabs ──────────────────────────────────────────────────────────────
// The pages of the current section, as pills under the top bar (Orbite). The
// current page is filled. A section with one page shows no tabs (Main.qml
// hides this row). The row scrolls sideways when the window is too narrow.
//
//   views: [{ id, label }]; currentViewId; viewSelected(id)
Flickable {
    id: root

    property var views: []
    property string currentViewId: ""

    signal viewSelected(string viewId)

    implicitHeight: 36
    contentWidth: tabRow.implicitWidth
    contentHeight: height
    flickableDirection: Flickable.HorizontalFlick
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    Row {
        id: tabRow
        spacing: 4
        height: root.height

        Repeater {
            model: root.views
            delegate: Rectangle {
                id: tab
                required property var modelData
                readonly property bool current: modelData.id === root.currentViewId

                objectName: "sectionTab_" + modelData.id
                anchors.verticalCenter: parent.verticalCenter
                width: tabLabel.implicitWidth + 28
                height: 32
                radius: height / 2
                color: tab.current ? Theme.accent : tabHover.hovered ? Theme.surfaceHover : "transparent"

                Text {
                    id: tabLabel
                    anchors.centerIn: parent
                    text: tab.modelData.label
                    font.pixelSize: 14
                    font.bold: tab.current
                    color: tab.current ? Theme.textOnAccent : Theme.subtext0
                }
                HoverHandler { id: tabHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.viewSelected(tab.modelData.id) }
            }
        }
    }
}
