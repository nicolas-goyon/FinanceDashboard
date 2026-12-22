pragma ComponentBehavior: Bound

import QtQuick

// ── SectionTabs ──────────────────────────────────────────────────────────────
// The pages of the current section, as pills under the top bar (Orbite). The
// current page is filled. A section with one page shows no tabs (Main.qml
// hides this row). The row scrolls sideways when the window is too narrow.
//
//   views: [{ id, label }]; currentViewId; viewSelected(id)
//   badges: { <view id>: number }: a number after the label (0: none), the
//   prices to type on the Update tab of Investments.
Flickable {
    id: root

    property var views: []
    property string currentViewId: ""
    property var badges: ({})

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
                readonly property int badge: root.badges[modelData.id] || 0
                width: tabLabel.implicitWidth + 28 + (tab.badge > 0 ? badgeBox.width + 6 : 0)
                height: 32
                radius: height / 2
                color: tab.current ? Theme.accent : tabHover.hovered ? Theme.surfaceHover : "transparent"

                Text {
                    id: tabLabel
                    anchors.verticalCenter: parent.verticalCenter
                    x: 14
                    text: tab.modelData.label
                    font.pixelSize: 14
                    font.bold: tab.current
                    color: tab.current ? Theme.textOnAccent : Theme.subtext0
                }
                Rectangle {
                    id: badgeBox
                    objectName: "sectionTabBadge"
                    visible: tab.badge > 0
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: tabLabel.right
                    anchors.leftMargin: 6
                    width: Math.max(18, badgeText.implicitWidth + 8)
                    height: 18
                    radius: 9
                    color: "transparent"
                    border.color: tab.current ? Theme.textOnAccent : Theme.peach
                    Text {
                        id: badgeText
                        anchors.centerIn: parent
                        text: tab.badge
                        font.pixelSize: 11
                        font.bold: true
                        color: tab.current ? Theme.textOnAccent : Theme.peach
                    }
                }
                HoverHandler { id: tabHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.viewSelected(tab.modelData.id) }
            }
        }
    }
}
