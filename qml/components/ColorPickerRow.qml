import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

// ── ColorPickerRow ───────────────────────────────────────────────────────────
// Color-picker row used by every add/edit dialog with a color field
// (Categories, Subcategories, Account Categories). 32x32 circle swatch +
// "Choose color…" pill + hex text, backed by a native QtQuick.Dialogs
// ColorDialog (verified against doc.qt.io/qt-6/qml-qtquick-dialogs-
// colordialog.html — selectedColor/options properties, inherited
// open()/accepted() from Dialog).
//
// Owns its own ColorDialog instance rather than sharing one — each dialog
// needs an independent in-progress color, and a declarative binding to a
// shared ColorDialog breaks permanently the first time the user picks a
// color, so a fresh instance
// per row is deliberate, not an oversight.
RowLayout {
    id: root
    spacing: 10

    // Text ("#rrggbb"): the value is saved as it is.
    property string selectedColor: root.colorToHex(Theme.blue)
    property string dialogTitle: qsTr("Choose color")

    // color -> "#rrggbb", built from the documented r/g/b real (0..1)
    // properties of the QML color value type (avoids relying on the
    // undocumented format of color.toString()).
    function colorToHex(c) {
        function channel(v) {
            var h = Math.round(Math.max(0, Math.min(1, v)) * 255).toString(16)
            return h.length === 1 ? "0" + h : h
        }
        return "#" + channel(c.r) + channel(c.g) + channel(c.b)
    }

    Rectangle {
        Layout.preferredWidth: 32; Layout.preferredHeight: 32; radius: 16
        color: root.selectedColor
        border.width: 2
        border.color: Theme.surface1
        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: { colorDialog.selectedColor = root.selectedColor; colorDialog.open() }
        }
    }
    Rectangle {
        Layout.preferredWidth: 110; Layout.preferredHeight: 26; radius: 4
        color: swatchHover.hovered ? Theme.surface0 : Theme.base
        border.color: Theme.surface0
        Text { anchors.centerIn: parent; text: qsTr("Choose color…"); font.pixelSize: 14; color: Theme.text }
        HoverHandler { id: swatchHover }
        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: { colorDialog.selectedColor = root.selectedColor; colorDialog.open() }
        }
    }
    Text { text: root.selectedColor; font.pixelSize: 14; color: Theme.overlay0 }

    ColorDialog {
        id: colorDialog
        title: root.dialogTitle
        onAccepted: root.selectedColor = root.colorToHex(selectedColor)
    }
}
