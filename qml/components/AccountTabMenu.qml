pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── AccountTabMenu ───────────────────────────────────────────────────────────
// The menu of a right click on the tab of an account (SectionTabs, Main.qml):
// the colour of its type, its name, the order of the accounts of its kind, its
// removal. The colour is the one of the type, so every account of the type
// takes it. Written by AccountController.
Item {
    id: root

    // The account of the last right click: { id, name, type, kind, … }.
    property var account: null
    // Its type in the list of the types, -1 with no type or a removed one.
    readonly property int typeIndex: root.account
        ? AccountController.accountTypes.findIndex((type) => type.name === root.account.type) : -1

    signal accountRemoved(int accountId)

    // Opens the menu at the pointer.
    function openFor(accountId) {
        const index = AccountController.indexOfAccount(accountId)
        if (index < 0)
            return
        root.account = AccountController.accounts[index]
        menu.popup()
    }

    ActionMenu {
        id: menu
        objectName: "accountTabMenu"
        menuWidth: 290
        // A click outside only closes the menu.
        modal: true
        Overlay.modal: Item {}

        MenuAction {
            objectName: "accountTabColor"
            enabled: root.typeIndex >= 0
            text: enabled ? qsTr("Color of “%1”…").arg(root.account.type) : qsTr("Color (the account has no type)")
            onTriggered: {
                colorRow.selectedColor = root.account.typeColor
                colorDialog.open()
            }
        }
        MenuAction {
            objectName: "accountTabRename"
            text: qsTr("Rename…")
            onTriggered: {
                nameRow.text = root.account.name
                renameDialog.failed = false
                renameDialog.open()
                nameRow.field.forceActiveFocus()
                nameRow.field.selectAll()
            }
        }
        MenuAction {
            objectName: "accountTabOrder"
            text: qsTr("Rearrange the accounts…")
            onTriggered: orderDialog.openFor(AccountController.accounts
                .filter((account) => account.kind === root.account.kind)
                .map((account) => ({
                    id: account.id, name: account.name,
                    color: account.typeColor.length > 0 ? Theme.adapt(account.typeColor) : Theme.surface1
                })))
        }
        MenuAction {
            objectName: "accountTabDelete"
            text: qsTr("Delete…")
            danger: true
            onTriggered: deleteDialog.open()
        }
    }

    FormDialog {
        id: colorDialog
        focus: true // Escape closes it
        dialogTitle: root.account ? qsTr("Color of “%1”").arg(root.account.type) : ""
        preferredWidth: 420

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.account ? qsTr("Every account of the type “%1” takes this color.").arg(root.account.type) : ""
            textFormat: Text.PlainText
            font.pixelSize: 13
            color: Theme.overlay0
        }
        ColorPickerRow { id: colorRow; dialogTitle: qsTr("Choose the color of the type") }
        GhostButton {
            text: qsTr("Default color")
            onClicked: colorRow.selectedColor = AccountController.defaultAccountTypeColor(root.account.type)
        }

        onSaveClicked: {
            if (AccountController.setAccountTypeColor(root.typeIndex, colorRow.selectedColor))
                close()
        }
    }

    FormDialog {
        id: renameDialog
        focus: true // Escape closes it
        dialogTitle: qsTr("Rename the account")
        saveEnabled: nameRow.text.trim().length > 0

        property bool failed: false

        FormRow {
            id: nameRow
            label: qsTr("Name")
            labelWidth: 50
            field.onAccepted: renameDialog.save()
            field.onTextEdited: renameDialog.failed = false
        }
        Text {
            visible: renameDialog.failed
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Could not rename the account. Another account can have this name already.")
            font.pixelSize: 13
            color: Theme.red
        }

        function save() {
            if (!renameDialog.saveEnabled)
                return
            if (AccountController.renameAccount(root.account.id, nameRow.text))
                renameDialog.close()
            else
                renameDialog.failed = true
        }
        onSaveClicked: renameDialog.save()
    }

    AccountOrderDialog {
        id: orderDialog
        focus: true // Escape closes it
        onOrderChosen: (ids) => AccountController.reorderAccounts(ids)
    }

    ConfirmDialog {
        id: deleteDialog
        focus: true // Escape closes it
        dialogTitle: qsTr("Delete account?")
        message: root.account ? qsTr("This will remove “%1”, all of its stored hash links, "
            + "and all of its saved transactions. This cannot be undone.").arg(root.account.name) : ""
        confirmText: qsTr("Delete")
        onConfirmed: {
            const accountId = root.account.id
            AccountController.removeAccount(AccountController.indexOfAccount(accountId))
            if (AccountController.indexOfAccount(accountId) < 0)
                root.accountRemoved(accountId)
        }
    }
}
