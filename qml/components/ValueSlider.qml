import QtQuick
import QtQuick.Controls

// ── ValueSlider ──────────────────────────────────────────────────────────────
// The slider of the app: a Slider drawn with the colours of Theme. Use it as a
// Slider (from, to, stepSize, value, moved()).
//
// Follows "Customizing Slider" of the Qt Quick Controls docs
// (https://doc.qt.io/qt-6/qtquickcontrols-customize.html#customizing-slider):
// background and handle. Horizontal only.
Slider {
    id: control

    implicitHeight: Theme.controlHeight

    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        implicitWidth: 200
        implicitHeight: 6
        width: control.availableWidth
        height: implicitHeight
        radius: 3
        color: Theme.surface0

        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: 3
            color: Theme.blue
        }
    }

    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        implicitWidth: 18
        implicitHeight: 18
        radius: 9
        color: control.pressed || control.hovered ? Theme.blue : Theme.base
        border.width: control.visualFocus ? 3 : 2
        border.color: Theme.blue
    }
}
