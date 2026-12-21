import QtQuick
import QtQuick.Controls

// ── InputField ───────────────────────────────────────────────────────────────
// A TextField with the style of FormRow, without its label: the search field
// and the number filters of the market explorer.
TextField {
    id: field
    placeholderTextColor: Theme.overlay0
    color: Theme.text
    font.pixelSize: 14
    implicitHeight: Theme.controlHeight
    leftPadding: 10
    rightPadding: 10
    background: Rectangle {
        color: Theme.inputBg
        radius: Theme.radiusControl
        border.color: field.activeFocus ? Theme.blue : Theme.surface1
    }
}
