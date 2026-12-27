import QtQuick

// ── ProjectField ─────────────────────────────────────────────────────────────
// A field that gives its text when it is ready: Enter, Tab, Escape, or a
// click on another field. Then it shows `value` again, so a refused text does not stay.
//   value: the text of the controller
//   committed(text): the user wrote another text
//   formula: the text can be a formula. The page shows what it can use
//            (ProjectFormulaBar) while the field has the focus
//   flat: no border before the mouse or the focus is on it (a line of a table)
//   resting: the colour of the text
InputField {
    id: root

    property string value: ""
    property bool formula: false
    property bool flat: false
    property color resting: Theme.text

    signal committed(string text)

    onValueChanged: {
        if (!root.activeFocus)
            root.showValue()
    }
    onEditingFinished: {
        if (root.text !== root.value)
            root.committed(root.text)
        root.showValue()
    }
    onActiveFocusChanged: {
        if (!root.activeFocus)
            root.showValue()
    }
    Component.onCompleted: root.showValue()
    // Escape leaves the field and keeps the text, as a click on another field.
    Keys.onEscapePressed: root.focus = false

    function showValue() {
        root.text = root.value
        // The start of a long formula, not its end.
        if (!root.activeFocus)
            root.cursorPosition = 0
    }

    implicitHeight: root.flat ? 32 : Theme.controlHeight
    leftPadding: root.flat ? 6 : 10
    rightPadding: root.flat ? 6 : 10
    selectByMouse: true
    color: root.activeFocus ? Theme.text : root.resting
    background: Rectangle {
        radius: Theme.radiusControl
        color: root.flat && !root.activeFocus && !root.hovered ? "transparent" : Theme.inputBg
        border.color: root.activeFocus ? Theme.blue
                    : (root.flat && !root.hovered ? "transparent" : Theme.surface1)
    }
}
