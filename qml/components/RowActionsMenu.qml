import QtQuick
import QtQuick.Controls

// ── RowActionsMenu ───────────────────────────────────────────────────────────
// The "⋯" button at the end of a table row, which opens the actions of the
// row in a menu. SectionTabs uses it for the tabs that do not fit. Put
// MenuAction items in it:
//
//   RowActionsMenu {
//       MenuAction { text: qsTr("Edit"); onTriggered: … }
//       MenuAction { text: qsTr("Remove"); danger: true; onTriggered: … }
//   }
//
// The menu is a Menu of Qt Quick Controls with the colours of Theme
// ("Customizing Menu": https://doc.qt.io/qt-6/qtquickcontrols-customize.html#customizing-menu).
Rectangle {
    id: root

    // The MenuAction items of the menu.
    default property alias actions: menu.contentData
    // The menu itself, for a list of actions made at run time (SectionTabs).
    readonly property alias menu: menu
    property int menuWidth: 200
    // Text read by a screen reader and shown as a tooltip.
    property string toolTipText: qsTr("Actions")

    implicitWidth: 32
    implicitHeight: 28
    radius: Theme.radiusControl - 2
    color: hover.hovered || menu.visible ? Theme.surfaceHover : "transparent"
    border.color: hover.hovered || menu.visible ? Theme.surface0 : "transparent"

    Accessible.role: Accessible.Button
    Accessible.name: root.toolTipText

    Text {
        anchors.centerIn: parent
        text: "⋯"
        font.pixelSize: 18
        font.bold: true
        color: hover.hovered || menu.visible ? Theme.text : Theme.overlay0
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: menu.visible ? menu.close() : menu.popup(root, root.width - menu.width, root.height + 4) }

    ToolTip.visible: hover.hovered && !menu.visible
    ToolTip.text: root.toolTipText
    ToolTip.delay: 600

    Menu {
        id: menu
        padding: 4
        // Not on a press on the button: its click closes the menu.
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Rectangle {
            implicitWidth: root.menuWidth
            color: Theme.elevatedBg
            radius: Theme.radiusControl
            border.color: Theme.surface0
        }
    }
}
