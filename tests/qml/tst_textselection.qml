import QtQuick
import QtQuick.Controls
import QtTest
import FinanceDashboard

// TextSelectionLayer: every Text can be selected and copied, and the click
// areas still get their clicks.
Item {
    id: root
    width: 800
    height: 600

    property int rowTaps: 0
    property int passiveTaps: 0
    property int buttonClicks: 0

    TextSelectionLayer { id: layer }

    // Amounts as the app writes them: narrow no-break space, minus sign.
    Text { id: amount; x: 20; y: 20; text: "Total \u22121\u202f234,56\u00a0€ net"; font.pixelSize: 24 }
    Text { id: wide; x: 20; y: 70; width: 400; horizontalAlignment: Text.AlignRight; text: "4 200 €"; font.pixelSize: 20 }
    Text { id: cut; x: 20; y: 110; width: 90; elide: Text.ElideRight; text: "A long name of an asset"; font.pixelSize: 16 }
    Text { id: styled; x: 20; y: 140; textFormat: Text.StyledText; text: "<b>Bold</b> text"; font.pixelSize: 16 }

    TableRow {
        id: line
        x: 20; y: 180; width: 400; height: 40
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.rowTaps++ }
        Text { id: cell; x: 10; y: 10; text: "1 000 EUR"; font.pixelSize: 16 }
    }
    TableRow {
        id: passiveLine
        x: 20; y: 230; width: 400; height: 40
        TapHandler { onTapped: root.passiveTaps++ }
        Text { id: passiveCell; x: 10; y: 10; text: "2 000 EUR"; font.pixelSize: 16 }
    }
    PillButton { id: button; x: 20; y: 280; text: "A button"; onClicked: root.buttonClicks++ }
    TextField { id: field; x: 20; y: 330; width: 200; placeholderText: "Type here" }

    SelectBox { id: selectBox; x: 260; y: 330; width: 200; model: ["First choice", "Second choice"] }

    ToolTip { id: tip; x: 500; y: 300; text: "A tooltip" }
    Menu {
        id: otherMenu
        x: 500; y: 400
        MenuItem { text: "An action" }
    }

    ConfirmDialog {
        id: dialog
        dialogTitle: "Remove"
        message: "Remove the line of the asset ?"
    }

    TestCase {
        name: "TextSelection"
        when: windowShown

        function init() {
            layer.clear()
            testClipboard.clearClipboard()
            root.rowTaps = 0
            root.passiveTaps = 0
            root.buttonClicks = 0
            wait(550) // not a double click with the click of the test before
        }

        // The layer is over the whole window: the items under it keep their hover.
        function test_hoverReachesThePage() {
            mouseMove(root, 700, 580)
            verify(!line.hovered)
            mouseMove(line, 300, 20)
            tryCompare(line, "hovered", true)
            compare(layer.hoveredText, null)
            mouseMove(cell, 5, 5)
            tryCompare(layer, "hoveredText", cell)
            verify(line.hovered)
            mouseMove(amount, 20, 10)
            tryCompare(layer, "hoveredText", amount)
            verify(!line.hovered)
        }
        function test_hoverTextOfADialog() {
            dialog.open()
            tryVerify(() => dialog.opened, 2000)
            const message = findByText(dialog.contentItem, dialog.message)
            verify(message !== null)
            mouseMove(message, 10, 5)
            tryCompare(layer, "hoveredText", message)
            dialog.close()
            tryVerify(() => !dialog.visible, 2000)
        }

        function dragOver(item, fromX, toX) {
            const y = item.height / 2
            mousePress(item, fromX, y)
            for (let i = 1; i <= 8; ++i)
                mouseMove(item, fromX + (toX - fromX) * i / 8, y, 5, Qt.LeftButton)
            mouseRelease(item, toX, y)
        }
        function findByText(item, text) {
            for (const child of item.children) {
                if (child.visible && child.text === text)
                    return child
                const found = findByText(child, text)
                if (found)
                    return found
            }
            return null
        }

        function test_dragSelectsAndCopies() {
            dragOver(amount, 1, amount.width + 20)
            compare(layer.selectedText.length, amount.text.length)
            keySequence(StandardKey.Copy)
            compare(testClipboard.clipboardText(), "Total -1 234,56 € net")
        }
        // A click on the text of a drop-down list opens the list.
        function test_clickOnTheTextOfASelectBox() {
            mouseClick(selectBox, 30, selectBox.height / 2)
            tryVerify(() => selectBox.popup.opened)
            selectBox.popup.close()
            tryVerify(() => !selectBox.popup.visible)
        }
        function test_dragSelectsAPart() {
            dragOver(cut, 1, 40)
            verify(layer.selectedText.length > 0 && layer.selectedText.length < 12, layer.selectedText)
            verify(cut.text.startsWith(layer.selectedText))
        }
        function test_doubleClickSelectsTheAmount() {
            mouseDoubleClickSequence(amount, amount.width / 2, amount.height / 2)
            keySequence(StandardKey.Copy)
            compare(testClipboard.clipboardText(), "-1 234,56 €")
        }
        function test_doubleClickSelectsAWord() {
            mouseDoubleClickSequence(cut, 25, cut.height / 2)
            compare(layer.selectedText, "long")
        }
        function test_doubleClickOnRightAlignedText() {
            mouseDoubleClickSequence(wide, wide.width - 20, wide.height / 2)
            compare(layer.selectedText, "4 200 €")
        }
        function test_pressBesideTheLettersSelectsNothing() {
            dragOver(wide, 10, 100)
            compare(layer.selectedText, "")
        }
        function test_clickEndsTheSelection() {
            dragOver(amount, 1, 100)
            verify(layer.selectedText.length > 0)
            mouseClick(root, 700, 500)
            compare(layer.selectedText, "")
        }
        function test_newTextEndsTheSelection() {
            dragOver(styled, 1, styled.width)
            compare(layer.selectedText, "Bold text")
            styled.text = "<b>Other</b> text"
            compare(layer.selectedText, "")
        }
        function test_rightClickCopiesTheWholeText() {
            mouseClick(cut, 20, cut.height / 2, Qt.RightButton)
            compare(layer.selectedText, cut.text)
            let item = null
            tryVerify(() => (item = findByText(cut.Overlay.overlay, "Copy")) !== null)
            wait(300) // the opening of the menu
            mouseClick(item)
            compare(testClipboard.clipboardText(), cut.text)
        }

        function test_aToolTipDoesNotStopTheSelection() {
            tip.open()
            tryVerify(() => tip.opened, 2000)
            dragOver(amount, 1, 100)
            verify(layer.selectedText.length > 0)
            tip.close()
            tryVerify(() => !tip.visible, 2000)
        }
        // A click outside closes a menu, on a text and beside it. The copy menu
        // also keeps this click from the line under it.
        function test_clickOutsideClosesTheMenus_data() {
            return [ { tag: "text", item: amount }, { tag: "row", item: cell }, { tag: "empty", item: root } ]
        }
        function test_clickOutsideClosesTheMenus(data) {
            const x = data.item === root ? 700 : 20
            const y = data.item === root ? 550 : 10
            otherMenu.open()
            tryVerify(() => otherMenu.opened, 2000)
            mouseClick(data.item, x, y)
            tryVerify(() => !otherMenu.visible, 1000, "the other menu stays open")

            root.rowTaps = 0
            const menu = findChild(layer, "textSelectionMenu")
            mouseClick(cut, 20, cut.height / 2, Qt.RightButton)
            tryVerify(() => menu.opened, 2000)
            mouseClick(data.item, x, y)
            tryVerify(() => !menu.visible, 1000, "the copy menu stays open")
            compare(root.rowTaps, 0)
        }

        function test_rowKeepsItsClick() {
            mouseClick(cell)
            compare(root.rowTaps, 1)
            mouseClick(passiveCell)
            compare(root.passiveTaps, 1)
            compare(layer.selectedText, "")
        }
        function test_smallMoveInARowIsAClick() {
            dragOver(cell, 10, 14)
            dragOver(passiveCell, 10, 14)
            compare(layer.selectedText, "")
            compare(root.rowTaps, 1)
            compare(root.passiveTaps, 1)
        }
        function test_dragInARowSelectsAndIsNotAClick_data() {
            return [ { tag: "long", to: 60 }, { tag: "short", to: 16 } ]
        }
        function test_dragInARowSelectsAndIsNotAClick(data) {
            dragOver(cell, 0, data.to)
            compare(root.rowTaps, 0)
            verify(data.to < 60 || layer.selectedText.length > 0)
            dragOver(passiveCell, 0, data.to)
            compare(root.passiveTaps, 0)
            // The next click works.
            wait(550)
            mouseClick(cell)
            compare(root.rowTaps, 1)
            mouseClick(passiveCell)
            compare(root.passiveTaps, 1)
        }
        function test_buttonIsNotSelectable() {
            dragOver(button, button.width / 2 - 5, button.width / 2 + 5)
            compare(layer.selectedText, "")
            compare(root.buttonClicks, 1)
        }
        function test_fieldKeepsItsOwnSelection() {
            dragOver(field, 12, 60)
            compare(layer.selectedText, "")
            field.text = "typed"
            dragOver(field, 2, 150)
            compare(layer.selectedText, "")
            compare(field.selectedText, "typed")
            field.text = ""
        }
        function test_dialog() {
            dialog.open()
            tryVerify(() => dialog.opened, 2000)
            const text = findByText(dialog.contentItem, dialog.message)
            dragOver(text, 1, text.width)
            verify(layer.selectedText.length > 5, layer.selectedText)
            verify(dialog.opened)
            // The page under the dialog.
            layer.clear()
            dragOver(amount, 1, 100)
            compare(layer.selectedText, "")
            dialog.close()
            tryVerify(() => !dialog.visible, 2000)
        }
    }
}
