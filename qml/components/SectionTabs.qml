pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models

// ── SectionTabs ──────────────────────────────────────────────────────────────
// The pages of the current section, as pills under the top bar (Orbite). The
// current page is filled. A section with one page shows no tabs (Main.qml
// hides this row). A long name (an account) is cut.
//
// When the window is too narrow for all the tabs, the last ones go to the menu
// of a round "⋯" button at the right end. The current tab always stays in the
// row: it takes the place of the last tabs that fit.
//
//   views: [{ id, label }]; currentViewId; viewSelected(id)
//   A view can also have `outline`, the colour of the outline of its tab (a
//   savings account: the colour of its type), and `hasMenu: true`: a right
//   click on its tab then sends viewMenuRequested(id).
//   badges: { <view id>: number }: a number after the label (0: none), the
//   prices to type on the Update tab of Investments. In the menu, the number is
//   in parentheses, and the "⋯" button has a dot.
Item {
    id: root

    property var views: []
    property string currentViewId: ""
    property var badges: ({})
    // The views in the menu of the "⋯" button, in the order of `views`.
    property var overflowViews: []

    signal viewSelected(string viewId)
    signal viewMenuRequested(string viewId)

    implicitHeight: 36
    clip: true

    onWidthChanged: root.updateOverflow()

    // Shows the tabs that fit, and puts the others in the menu.
    function updateOverflow() {
        const tabs = []
        for (let i = 0; i < tabRepeater.count; ++i) {
            const tab = tabRepeater.itemAt(i) as Tab
            // Called again when the last tab is made.
            if (!tab)
                return
            tabs.push(tab)
        }
        const total = tabs.reduce((sum, tab) => sum + tab.width + tabRow.spacing, -tabRow.spacing)
        const allFit = total <= root.width
        // The width left, with the current tab and the button in the row.
        const currentTab = tabs.find((tab) => tab.current)
        let left = root.width - moreButton.width - (currentTab ? currentTab.width + tabRow.spacing : 0)
        let full = false
        const overflow = []
        for (const tab of tabs) {
            if (!allFit && !tab.current) {
                left -= tab.width + tabRow.spacing
                full = full || left < 0
            }
            tab.inRow = allFit || tab.current || !full
            if (!tab.inRow)
                overflow.push(tab.modelData)
        }
        // The same list keeps the menu as it is.
        if (overflow.map((view) => view.id + view.label).join("\n")
                !== root.overflowViews.map((view) => view.id + view.label).join("\n"))
            root.overflowViews = overflow
    }

    Row {
        id: tabRow
        spacing: 4
        height: root.height

        Repeater {
            id: tabRepeater
            model: root.views
            onItemAdded: Qt.callLater(root.updateOverflow)
            onItemRemoved: Qt.callLater(root.updateOverflow)
            delegate: Tab { }
        }
    }

    RowActionsMenu {
        id: moreButton
        objectName: "sectionTabsMore"
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        visible: root.overflowViews.length > 0
        implicitWidth: 32
        implicitHeight: 32
        radius: height / 2
        border.color: Theme.surface0
        menuWidth: 260
        toolTipText: qsTr("Other pages")
    }
    // One of the hidden tabs has a number.
    Rectangle {
        objectName: "sectionTabsMoreDot"
        visible: root.overflowViews.some((view) => (root.badges[view.id] || 0) > 0)
        anchors { top: moreButton.top; right: moreButton.right }
        width: 8
        height: 8
        radius: 4
        color: Theme.peach
    }
    // The entries of the menu ("Dynamically Generating Menu Items":
    // https://doc.qt.io/qt-6/qml-qtquick-controls-menu.html).
    Instantiator {
        model: root.overflowViews
        delegate: MenuAction {
            required property var modelData
            readonly property int badge: root.badges[modelData.id] || 0
            objectName: "sectionTabsMenu_" + modelData.id
            text: badge > 0 ? modelData.label + " (" + badge + ")" : modelData.label
            onTriggered: root.viewSelected(modelData.id)
        }
        onObjectAdded: (index, object) => moreButton.menu.insertItem(index, object)
        onObjectRemoved: (index, object) => moreButton.menu.removeItem(object)
    }

    component Tab: Rectangle {
        id: tab
        required property var modelData
        readonly property bool current: modelData.id === root.currentViewId

        objectName: "sectionTab_" + modelData.id
        anchors.verticalCenter: parent.verticalCenter
        readonly property int badge: root.badges[modelData.id] || 0
        width: tabLabel.width + 28 + (tab.badge > 0 ? badgeBox.width + 6 : 0)
        height: 32
        // False: the tab is in the menu of the "⋯" button.
        property bool inRow: true
        visible: tab.inRow
        // Later: once for all the tabs that change.
        onCurrentChanged: Qt.callLater(root.updateOverflow)
        onWidthChanged: Qt.callLater(root.updateOverflow)
        radius: height / 2
        readonly property bool outlined: tab.modelData.outline !== undefined
        color: tab.outlined ? "transparent" : tab.fill
        readonly property color fill: tab.current ? Theme.accent : tabHover.hovered ? Theme.surfaceHover : "transparent"
        border.width: tab.outlined ? 2 : 0
        border.color: tab.outlined ? tab.modelData.outline : "transparent"

        // A gap between the outline and the fill of the current tab: the
        // colour of the outline shows next to any accent.
        Rectangle {
            visible: tab.outlined
            anchors.fill: parent
            anchors.margins: 4
            radius: height / 2
            color: tab.fill
        }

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
        TapHandler {
            enabled: tab.modelData.hasMenu === true
            acceptedButtons: Qt.RightButton
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: root.viewMenuRequested(tab.modelData.id)
        }
    }
}
