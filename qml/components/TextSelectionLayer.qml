pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import FinanceDashboard

// ── TextSelectionLayer ───────────────────────────────────────────────────────
// Makes every Text of the window selectable, the popups included. Put one in
// the window: a page has nothing to do, and keeps its plain Text items.
//
//   drag          selects a part of one text
//   double click  selects a word, or a whole amount ("1 234,56 €")
//   triple click  selects the whole text
//   Ctrl+C, or a right click and "Copy": the selection, or the whole text
//
// A Text has no selection (https://doc.qt.io/qt-6/qml-qtquick-text.html), so a
// read-only TextEdit goes over the Text during a selection, with the same text
// and font. Its letters are transparent: only the selected ones show. It is a
// child of the Text, so it scrolls and disappears with it.
//
// Click areas: see src/controllers/ui/TextPicker.h. A click still works there,
// and a drag that selects text is not a click.
Item {
    id: root

    // The TextEdit over the text that has the selection, or null.
    property TextEdit editor: null
    readonly property string selectedText: root.editor ? root.editor.selectedText : ""
    // The text under the cursor that can be selected, or null.
    readonly property Item hoveredText: hover.text

    function clear() {
        if (root.editor) {
            const old = root.editor
            root.editor = null
            old.visible = false
            old.destroy()
        }
    }

    // Puts the TextEdit over the Text.
    function edit(text) {
        root.clear()
        if (!text)
            return
        const editor = editorComponent.createObject(text, { source: text }) as TextEdit
        editor.font = text.font
        // The size that the Text really has, when it shrinks to fit.
        if (text.fontSizeMode !== Text.FixedSize)
            editor.font.pixelSize = text.fontInfo.pixelSize
        if (text.lineHeight !== 1 && text.lineHeightMode === Text.ProportionalHeight)
            picker.setLineHeight(editor, text.lineHeight)
        picker.ignoreMouse(editor)
        editor.forceActiveFocus()
        root.editor = editor
    }

    function positionAt(point) {
        const p = overWindow.mapToItem(root.editor, point.x, point.y)
        return root.editor.positionAt(p.x, p.y)
    }

    // The amount around a position, with its sign, its spaces and its unit, or
    // else the word.
    function selectWordAt(position) {
        const text = root.editor.getText(0, root.editor.length)
        const amounts = /(?:[+\-\u2212]\s?)?\d+(?:[\s\u00a0\u202f.,]\d+)*(?:[\s\u00a0\u202f]?[%€$£])?/g
        let match = null
        while ((match = amounts.exec(text)) !== null) {
            const end = match.index + match[0].length
            if (position >= match.index && position <= end) {
                root.editor.select(match.index, end)
                return
            }
        }
        root.editor.cursorPosition = position
        root.editor.selectWord()
    }

    function copy() {
        if (root.selectedText.length > 0)
            picker.copy(root.selectedText)
    }

    TextPicker {
        id: picker
        window: root.Window.window
        surface: overWindow
        onAboutToPress: (button) => {
            // A press ends the selection, but not the press on "Copy", and not
            // the right click on the selected text.
            if (!menu.visible && button === Qt.LeftButton)
                root.clear()
        }
    }

    // On the root item of the window, not on overWindow: Qt gives the hover to
    // the item on top and to its ancestors only. An item over the window with a
    // HoverHandler, even one that does not block, takes the hover from the pages.
    HoverHandler {
        id: hover
        parent: picker.rootItem
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        readonly property Item text: hover.hovered ? picker.textAt(hover.point.scenePosition) as Item : null
        // A click area keeps its own cursor.
        cursorShape: hover.text && !picker.isClickable(hover.text) ? Qt.IBeamCursor : undefined
    }

    // This item stays where it is declared (it gives the window). The handlers
    // are over the whole window, popups included.
    Item {
        id: overWindow
        parent: picker.rootItem
        anchors.fill: parent
        // Over the overlay of the popups (its z is 1000001).
        z: 2000000

        DragHandler {
            id: drag
            // pressedText is set before the press comes here: with no text under
            // the pointer, the drag stays free for a slider, a list or a field.
            enabled: picker.pressedText !== null
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            target: null
            // Short, to select one letter; in a click area, the default of the
            // system, so that a click with a small move stays a click.
            dragThreshold: picker.isClickable(picker.pressedText) ? Application.styleHints.startDragDistance : 3
            property int start: 0
            onActiveChanged: {
                if (!drag.active)
                    return
                root.edit(picker.pressedText)
                drag.start = root.positionAt(drag.centroid.scenePressPosition)
                drag.extend()
            }
            onCentroidChanged: if (drag.active) drag.extend()
            function extend() {
                if (root.editor)
                    root.editor.select(drag.start, root.positionAt(drag.centroid.scenePosition))
            }
        }

        TapHandler {
            enabled: picker.pressedText !== null
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onTapped: (eventPoint) => {
                // In a click area, the first click already did its action.
                if (picker.clickCount < 2 || picker.isClickable(picker.pressedText))
                    return
                root.edit(picker.pressedText)
                if (picker.clickCount === 2)
                    root.selectWordAt(root.positionAt(eventPoint.scenePosition))
                else
                    root.editor.selectAll()
            }
        }

        TapHandler {
            enabled: picker.pressedText !== null
            acceptedButtons: Qt.RightButton
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onTapped: {
                // No selection in this text: the whole text.
                if (root.selectedText.length === 0 || root.editor.parent !== picker.pressedText) {
                    root.edit(picker.pressedText)
                    root.editor.selectAll()
                }
                menu.popup()
            }
        }
    }

    Menu {
        id: menu
        objectName: "textSelectionMenu"
        // A click outside only closes the menu.
        modal: true
        Overlay.modal: Item {}
        padding: 4
        background: Rectangle {
            implicitWidth: 160
            color: Theme.elevatedBg
            border.color: Theme.surface0
            radius: Theme.radiusControl
        }
        MenuAction {
            objectName: "textSelectionCopy"
            text: qsTr("Copy")
            onTriggered: root.copy()
        }
    }

    Component {
        id: editorComponent
        TextEdit {
            id: editor
            required property Text source
            readonly property bool cut: editor.source.truncated

            anchors.fill: parent
            clip: true
            readOnly: true
            // The layer selects; the selection stays when the menu takes the focus.
            selectByMouse: false
            persistentSelection: true
            textFormat: editor.source.textFormat === Text.PlainText ? TextEdit.PlainText
                      : editor.source.textFormat === Text.MarkdownText ? TextEdit.MarkdownText : TextEdit.AutoText
            text: editor.source.text
            // A cut text ("Long na…") starts at the left edge.
            horizontalAlignment: editor.cut ? TextEdit.AlignLeft : editor.source.effectiveHorizontalAlignment
            verticalAlignment: editor.source.verticalAlignment
            wrapMode: editor.source.wrapMode
            renderType: editor.source.renderType
            leftPadding: editor.source.leftPadding
            rightPadding: editor.source.rightPadding
            topPadding: editor.source.topPadding
            bottomPadding: editor.source.bottomPadding
            color: "transparent"
            selectionColor: Theme.accent
            selectedTextColor: Theme.textOnAccent

            Keys.onPressed: (event) => {
                if (event.matches(StandardKey.Copy)) {
                    root.copy()
                    event.accepted = true
                }
            }
            Connections {
                target: editor.source
                // The selection is about the old text.
                function onTextChanged() { root.clear() }
            }
            Component.onDestruction: if (root.editor === editor) root.editor = null
        }
    }
}
