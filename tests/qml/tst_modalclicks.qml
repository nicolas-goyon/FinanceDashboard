import QtQuick
import QtTest
import FinanceDashboard

// A click on a button of a dialog must not reach the page under the dialog.
// Before, a click on Cancel over a line of the positions closed the dialog
// and opened the page of the line (a TapHandler of the page took the tap).
Item {
    id: root
    width: 800
    height: 600

    property int pageTaps: 0
    property int pageHovers: 0

    // The page: a line that opens its page on a tap, as TableRow + TapHandler.
    TableRow {
        id: line
        anchors.fill: parent
        TapHandler { onTapped: root.pageTaps++ }
        onHoveredChanged: if (hovered) root.pageHovers++
    }

    // A row of a table that opens a page on a tap, with a button in it (the
    // positions, DataTable): a click on the button is not a tap on the row.
    property int rowTaps: 0
    property int rowButtonClicks: 0
    Rectangle {
        id: rowWithButton
        x: 0; y: 0; width: 300; height: 50
        visible: false
        TapHandler { onTapped: root.rowTaps++ }
        PillButton {
            id: rowButton
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: "Acheter"
            onClicked: root.rowButtonClicks++
        }
    }

    // The page scrolls with the wheel (a ScrollView): not under a dialog.
    Flickable {
        id: scroller
        anchors.fill: parent
        contentHeight: 3000
        z: -1
    }

    FormDialog {
        id: form
        dialogTitle: "Nouvelle ligne"
        FormRow { label: "Nom" }
    }
    ConfirmDialog {
        id: confirm
        dialogTitle: "Supprimer ?"
        message: "Supprimer la ligne ?"
    }

    TestCase {
        name: "ModalClicks"
        when: windowShown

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

        function init() {
            root.pageTaps = 0
            mouseMove(root, 5, 5)
        }

        function clickButtonOf(dialog, text) {
            dialog.open()
            tryVerify(() => dialog.opened, 2000)
            const button = findByText(dialog.contentItem, text)
            verify(button !== null)
            const p = button.mapToItem(root, button.width / 2, button.height / 2)
            root.pageHovers = 0
            mouseMove(root, p.x, p.y)
            mouseClick(root, p.x, p.y)
            tryVerify(() => !dialog.visible, 2000)
            wait(50)
            compare(root.pageTaps, 0, "the click on " + text + " reached the page")
        }

        function test_formCancel() { clickButtonOf(form, "Cancel") }
        function test_formSave() { form.saveClicked.connect(form.close); clickButtonOf(form, "Save") }
        function test_confirmCancel() { clickButtonOf(confirm, "Cancel") }

        function test_clickInsideDialogBody() {
            form.open()
            tryVerify(() => form.opened, 2000)
            const p = form.background.mapToItem(root, 10, 10)
            mouseClick(root, p.x, p.y)
            compare(root.pageTaps, 0, "a click in the dialog reached the page")
            form.close()
            tryVerify(() => !form.visible, 2000)
        }

        function test_buttonInARowIsNotATapOnTheRow() {
            rowWithButton.visible = true
            root.rowTaps = 0
            root.rowButtonClicks = 0
            mouseClick(rowButton)
            compare(root.rowButtonClicks, 1, "the button did not get the click")
            compare(root.rowTaps, 0, "the click on the button opened the row")
            mouseClick(rowWithButton, 20, 25)
            compare(root.rowTaps, 1, "a click on the row does not open it")
            rowWithButton.visible = false
        }

        function test_wheelDoesNotScrollThePage() {
            form.open()
            tryVerify(() => form.opened, 2000)
            scroller.contentY = 0
            mouseWheel(root, 400, 300, 0, -240)
            wait(100)
            compare(scroller.contentY, 0, "the wheel over the dialog scrolled the page")
            form.close()
            tryVerify(() => !form.visible, 2000)
        }

        function test_hoverDoesNotReachThePage() {
            form.open()
            tryVerify(() => form.opened, 2000)
            root.pageHovers = 0
            mouseMove(root, 20, 20)
            mouseMove(root, 400, 300)
            verify(!line.hovered, "the line under the dialog is hovered")
            form.close()
            tryVerify(() => !form.visible, 2000)
        }
    }
}
