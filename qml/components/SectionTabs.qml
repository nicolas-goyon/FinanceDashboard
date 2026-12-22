pragma ComponentBehavior: Bound

import QtQuick

// ── SectionTabs ──────────────────────────────────────────────────────────────
// The pages of the current section, as pills under the top bar (Orbite). The
// current page is filled. A section with one page shows no tabs (Main.qml
// hides this row). The row scrolls sideways when the window is too narrow, and
// keeps the current tab in view. A long name (an account) is cut.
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

    // The tab of the current page, kept in view when the window gets narrower.
    property Item currentTab: null
    onWidthChanged: if (root.currentTab) root.showTab(root.currentTab)

    // Scrolls just enough to show the whole tab.
    function showTab(tab) {
        root.currentTab = tab
        const right = tab.x + tab.width - root.width
        root.contentX = Math.max(0, Math.min(tab.x, Math.max(root.contentX, right)))
    }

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
                width: tabLabel.width + 28 + (tab.badge > 0 ? badgeBox.width + 6 : 0)
                height: 32
                // Later: the tabs before this one get their width first.
                onCurrentChanged: if (tab.current) Qt.callLater(root.showTab, tab)
                Component.onCompleted: if (tab.current) Qt.callLater(root.showTab, tab)
                radius: height / 2
                color: tab.current ? Theme.accent : tabHover.hovered ? Theme.surfaceHover : "transparent"

                Text {
                    id: tabLabel
                    anchors.verticalCenter: parent.verticalCenter
                    x: 14
                    width: Math.min(implicitWidth, 220)
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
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
