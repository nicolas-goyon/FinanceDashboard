pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── Sidebar ──────────────────────────────────────────────────────────────────
// The left navigation of Main.qml: the list of categories, each with its
// actions (SidebarCategory).
//
// One category is open at a time (#241). The category of the current view
// opens, and the others close. The arrow of a category opens or closes it
// without a change of view. Before, each visited category stayed open: after
// three pages the list was higher than the default window, and the last
// entries ("Updates", "Settings") were below its bottom edge.
//
// When the list is higher than the sidebar (a small window), a scroll bar
// shows on the right. The Basic style hides an "as needed" scroll bar while
// the list does not move, so the policy here is "always on" or "always off".
//
// `categories`: [{ id, label, actions: [{ id, label }], sectionLabel? }]. A
// category with `sectionLabel` has a divider and that label above it.
// `currentViewId` is the id of a category or of an action.
Rectangle {
    id: root

    property var categories: []
    property string currentViewId: ""
    // The id of the open category, or "" when all are closed.
    property string expandedCategoryId: ""

    // A click on the name of a category.
    signal categorySelected(string categoryId)
    // A click on an action of a category.
    signal actionTriggered(string actionId)

    color: Theme.sidebarBg

    // True when `viewId` is the page of this category or one of its actions.
    function categoryHolds(category, viewId) {
        if (category.id === viewId)
            return true
        for (var i = 0; i < category.actions.length; ++i)
            if (category.actions[i].id === viewId)
                return true
        return false
    }

    // Opens the category of the current view. A view that is in no category
    // keeps the open category.
    function openCurrentCategory() {
        for (var i = 0; i < root.categories.length; ++i) {
            if (root.categoryHolds(root.categories[i], root.currentViewId)) {
                root.expandedCategoryId = root.categories[i].id
                return
            }
        }
    }

    onCurrentViewIdChanged: root.openCurrentCategory()
    onCategoriesChanged: root.openCurrentCategory()
    Component.onCompleted: root.openCurrentCategory()

    Flickable {
        id: flick
        objectName: "sidebarFlickable"
        anchors.fill: parent
        contentHeight: sidebarColumn.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        ScrollBar.vertical: ScrollBar {
            id: scrollBar
            objectName: "sidebarScrollBar"
            policy: flick.contentHeight > flick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        }

        ColumnLayout {
            id: sidebarColumn
            // The scroll bar has its own strip: it does not cover the arrows.
            width: flick.width - (scrollBar.visible ? scrollBar.width : 0)
            spacing: 0

            // The brand (v0.3.3 redesign): a small accent tile and the
            // name of the app. 28 px high, as the text it replaces with its
            // margins: snap.py clicks the entries below at fixed points.
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 18
                Layout.rightMargin: 16
                Layout.topMargin: 14
                Layout.bottomMargin: 6
                spacing: 10

                Rectangle {
                    implicitWidth: 26
                    implicitHeight: 26
                    radius: Theme.radiusControl
                    color: Theme.accent
                    Text {
                        anchors.centerIn: parent
                        text: "€"
                        color: Theme.textOnAccent
                        font { pixelSize: 15; bold: true }
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: "Finance Dashboard"
                    elide: Text.ElideRight
                    color: Theme.text
                    font { pixelSize: 15; weight: Font.DemiBold }
                }
            }

            Repeater {
                model: root.categories
                // The delegate is a ColumnLayout, not a bare SidebarCategory:
                // a category with `sectionLabel` has a divider above it.
                delegate: ColumnLayout {
                    id: sidebarEntry
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 0

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 12
                        Layout.bottomMargin: 4
                        visible: sidebarEntry.modelData.sectionLabel !== undefined
                        spacing: 4

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.leftMargin: 16
                            Layout.rightMargin: 16
                            Layout.preferredHeight: 1
                            color: Theme.surface0
                        }
                        Text {
                            Layout.leftMargin: 16
                            text: sidebarEntry.modelData.sectionLabel !== undefined ? sidebarEntry.modelData.sectionLabel : ""
                            color: Theme.overlay0
                            font { pixelSize: 11; bold: true; letterSpacing: 1 }
                        }
                    }

                    SidebarCategory {
                        id: entryCategory
                        objectName: "sidebarCategory_" + sidebarEntry.modelData.id
                        Layout.fillWidth: true
                        categoryLabel: sidebarEntry.modelData.label
                        actions: sidebarEntry.modelData.actions
                        current: root.categoryHolds(sidebarEntry.modelData, root.currentViewId)
                        currentActionId: root.currentViewId
                        expanded: root.expandedCategoryId === sidebarEntry.modelData.id
                        onSelected: root.categorySelected(sidebarEntry.modelData.id)
                        onExpandToggled: root.expandedCategoryId = entryCategory.expanded ? "" : sidebarEntry.modelData.id
                        onActionTriggered: (actionId) => root.actionTriggered(actionId)
                    }
                }
            }
        }
    }
}
