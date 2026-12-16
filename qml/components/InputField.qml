import QtQuick
import QtQuick.Controls

// ── InputField ───────────────────────────────────────────────────────────────
// A TextField with the style of FormRow, without its label: the search field
// and the number filters of the market explorer.
TextField {
    id: field
    placeholderTextColor: Theme.surface1
    color: Theme.text
    font.pixelSize: 14
    implicitHeight: 34
    background: Rectangle {
        color: Theme.inputBg
        radius: 4
        border.color: field.activeFocus ? Theme.blue : Theme.surface0
    }
}
