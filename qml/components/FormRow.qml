import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── FormRow ──────────────────────────────────────────────────────────────────
// One "label + TextField" row, styled identically everywhere a dialog needs
// free-text input (Categories/Subcategories, Accounts, Account Types &
// Categories, the Projects new-project dialog, the add-hash dialog). The
// TextField recipe (input background, strong border, accent border on focus,
// Theme.radiusControl, Theme.controlHeight) is the one of every field.
RowLayout {
    id: root
    spacing: 10

    property string label: ""
    property real labelWidth: 70
    property alias text: field.text
    property alias placeholderText: field.placeholderText
    property alias field: field

    Text {
        Layout.preferredWidth: root.labelWidth
        text: root.label
        font.pixelSize: 15
        color: Theme.overlay0
    }
    TextField {
        id: field
        Layout.fillWidth: true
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
}
