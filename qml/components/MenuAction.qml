import QtQuick
import QtQuick.Controls

// ── MenuAction ───────────────────────────────────────────────────────────────
// One entry of a RowActionsMenu (v0.3.3 redesign): a MenuItem with the
// colours of Theme, red for a destructive action (`danger: true`).
// Follows "Customizing Menu" of the Qt Quick Controls docs
// (https://doc.qt.io/qt-6/qtquickcontrols-customize.html#customizing-menu).
MenuItem {
    id: control

    property bool danger: false

    implicitWidth: 200
    implicitHeight: 34
    leftPadding: 12
    rightPadding: 12
    font.pixelSize: 14

    contentItem: Text {
        text: control.text
        font: control.font
        textFormat: Text.PlainText
        color: !control.enabled ? Theme.overlay0 : (control.danger ? Theme.red : Theme.text)
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        radius: Theme.radiusControl - 2
        color: !control.highlighted ? "transparent"
             : (control.danger ? Theme.dangerBg : Theme.surfaceHover)
    }
}
