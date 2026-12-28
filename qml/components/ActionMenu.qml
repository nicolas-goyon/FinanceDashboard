import QtQuick
import QtQuick.Controls

// ── ActionMenu ───────────────────────────────────────────────────────────────
// A menu of MenuAction items with the colours of Theme. RowActionsMenu opens it
// from its button. For a right click, call popup(): the menu opens at the pointer.
//
// "Customizing Menu": https://doc.qt.io/qt-6/qtquickcontrols-customize.html#customizing-menu
Menu {
    id: root

    property int menuWidth: 200

    padding: 4
    background: Rectangle {
        implicitWidth: root.menuWidth
        color: Theme.elevatedBg
        radius: Theme.radiusControl
        border.color: Theme.surface0
    }
}
