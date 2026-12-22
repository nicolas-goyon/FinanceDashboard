import QtQuick
import QtTest
import FinanceDashboard

// FormDialog and ConfirmDialog (v0.3.3): on the window (Overlay.overlay), and
// never wider or higher than the window. Before, a dialog had a fixed width
// (340, 380 px…), a title that did not wrap and a row of buttons that went
// past its border, and it was centred on its page, which can be wider than
// the window.
Item {
    id: root
    width: 400
    height: 300

    ConfirmDialog {
        id: confirm
        preferredWidth: 480
        dialogTitle: "Rétablir les catégories de compte par défaut ?"
        message: "Toutes les catégories de compte seront remplacées par celles par défaut. "
                 + "Un compte garde sa catégorie si une catégorie par défaut porte le même nom ; "
                 + "les autres n'ont plus de catégorie. Cette action est irréversible. "
                 + "Toutes les catégories de compte seront remplacées par celles par défaut."
        confirmText: "Rétablir les valeurs par défaut"
    }

    // A page wider than the window, as a wide table makes it.
    Item {
        id: widePage
        width: 1200
        height: 300
        ConfirmDialog {
            id: wideConfirm
            preferredWidth: 480
            dialogTitle: "Supprimer ?"
            message: "Un dialogue déclaré dans une page plus large que la fenêtre."
        }
    }

    FormDialog {
        id: form
        preferredWidth: 440
        dialogTitle: "Nouvel actif"
        Repeater {
            model: 8
            FormRow { label: "Champ " + index }
        }
    }

    TestCase {
        name: "Dialogs"
        when: windowShown

        function cleanup() {
            confirm.close()
            form.close()
            tryVerify(() => !confirm.visible && !form.visible, 2000)
        }

        // The first visible item under `item` with this `text`.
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

        // True when `child` lies inside the box of `dialog` (its background).
        function inside(child, dialog) {
            const p = child.mapToItem(dialog.background, 0, 0)
            return p.x >= 0 && p.y >= 0
                && p.x + child.width <= dialog.background.width + 0.5
                && p.y + child.height <= dialog.background.height + 0.5
        }

        function test_confirmDialogFitsANarrowPage() {
            confirm.open()
            tryVerify(() => confirm.opened, 2000)
            compare(confirm.width, root.Window.window.width - 48)
            verify(confirm.height <= root.Window.window.height - 48)
            const cancel = findByText(confirm.contentItem, "Cancel")
            const ok = findByText(confirm.contentItem, "Rétablir les valeurs par défaut")
            verify(cancel !== null && ok !== null)
            // The Flow places its buttons again once the dialog has its width.
            tryVerify(() => inside(cancel, confirm), 1000, "Cancel is outside the dialog")
            tryVerify(() => inside(ok, confirm), 1000, "the confirm button is outside the dialog")
            const title = findByText(confirm.contentItem, confirm.dialogTitle)
            verify(title.lineCount > 1, "the title does not wrap")
            verify(inside(title, confirm), "the title is outside the dialog")
        }

        // A path has no space: WordWrap could not break it, and it went
        // past the right edge of the dialog.
        function test_longPathWrapsInsideTheDialog() {
            const kept = confirm.message
            confirm.message = "Une copie se trouve dans : C:\\Users\\Nico\\AppData\\Roaming\\DataAnalysis\\"
                + "FinanceDashboardTest\\financedashboard-before-schema-13-2026-12-16.sqlite"
            confirm.open()
            tryVerify(() => confirm.opened, 2000)
            const text = findChild(confirm.contentItem, "confirmMessage")
            verify(text !== null)
            tryVerify(() => text.contentWidth <= text.width + 0.5, 1000, "the path is wider than the dialog")
            confirm.message = kept
        }

        function test_formDialogScrollsInALowPage() {
            form.open()
            tryVerify(() => form.opened, 2000)
            compare(form.width, root.Window.window.width - 48)
            compare(form.height, root.Window.window.height - 48)
            const flick = findChild(form.contentItem, "formDialogFlickable")
            verify(flick !== null)
            verify(flick.contentHeight > flick.height, "the form does not scroll")
            // The buttons stay in view.
            verify(inside(findByText(form.contentItem, "Save"), form))
            verify(inside(findByText(form.contentItem, "Cancel"), form))
        }

        function test_wideEnoughWindowKeepsThePreferredWidth() {
            const win = root.Window.window
            win.width = 800
            win.height = 700
            confirm.open()
            tryVerify(() => confirm.opened, 2000)
            tryCompare(confirm, "width", 480)
            win.width = 400
            win.height = 300
        }

        // A page wider than the window (a wide table) does not move the
        // dialog: it is centred on the window.
        // The dialog is declared in a page of 1200 px (widePage), in a window
        // of 400 px. (Before the fade-in of the dialogs, this test made the
        // whole test item 1200 px wide; the window then followed it while the
        // dialog opened.)
        function test_dialogIsCentredOnTheWindow() {
            wideConfirm.open()
            tryVerify(() => wideConfirm.opened, 2000)
            const win = root.Window.window
            compare(wideConfirm.width, win.width - 48)
            const p = wideConfirm.background.mapToItem(null, 0, 0)
            verify(Math.abs(p.x - 24) <= 1, "x = " + p.x)
            wideConfirm.close()
            tryVerify(() => !wideConfirm.visible, 2000)
        }
    }
}
