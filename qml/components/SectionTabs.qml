pragma ComponentBehavior: Bound

import QtQuick

// ── SectionTabs ──────────────────────────────────────────────────────────────
// The pages of the current section, as pills under the top bar (Orbite). The
// current page is filled. A section with one page shows no tabs (Main.qml
// hides this row). The row scrolls sideways when the window is too narrow, and
// keeps the current tab in view. A long name (an account) is cut.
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
                width: tabLabel.width + 28
                height: 32
                // Later: the tabs before this one get their width first.
                onCurrentChanged: if (tab.current) Qt.callLater(root.showTab, tab)
                Component.onCompleted: if (tab.current) Qt.callLater(root.showTab, tab)
                radius: height / 2
                color: tab.current ? Theme.accent : tabHover.hovered ? Theme.surfaceHover : "transparent"

                Text {
                    id: tabLabel
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, 220)
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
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
