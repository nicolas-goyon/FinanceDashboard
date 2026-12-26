pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── CategoryUpgradeDialog ────────────────────────────────────────────────────
// What the move to the shorter default categories changes, before the user
// accepts it: openWith(CategoryController.upgradePreview()). Save calls
// CategoryController.upgradeToNewDefaults().
FormDialog {
    id: root

    property var plan: ({ moves: [], otherNames: 0, transactions: 0, undecidedTransfers: 0, ownCategories: [] })
    property string message: ""

    dialogTitle: qsTr("Use the new categories?")
    saveText: qsTr("Use the new categories")
    preferredWidth: 620

    function openWith(preview) {
        plan = preview
        message = ""
        transferBox.checked = false
        open()
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.plan.transactions > 0
            ? qsTr("%1 operation(s) change category. No operation loses its category.").arg(root.plan.transactions)
            : qsTr("No saved operation changes category.")
        font.pixelSize: 14
        color: Theme.text
    }

    Repeater {
        model: root.plan.moves
        delegate: RowLayout {
            id: moveRow
            required property var modelData
            Layout.fillWidth: true
            spacing: 8
            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                wrapMode: Text.WordWrap
                text: moveRow.modelData.from
                font.pixelSize: 13
                color: Theme.subtext0
            }
            Text { text: "→"; font.pixelSize: 13; color: Theme.overlay0 }
            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                wrapMode: Text.WordWrap
                text: moveRow.modelData.to
                font.pixelSize: 13
                color: Theme.text
            }
            Text {
                Layout.preferredWidth: 44
                horizontalAlignment: Text.AlignRight
                text: moveRow.modelData.transactions
                font.pixelSize: 13
                color: Theme.overlay0
            }
        }
    }

    Text {
        visible: root.plan.otherNames > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("%1 other name(s) with no operation change too.").arg(root.plan.otherNames)
        font.pixelSize: 13
        color: Theme.overlay0
    }
    Text {
        visible: root.plan.ownCategories.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("Your own categories stay: %1.").arg(root.plan.ownCategories.join(", "))
        font.pixelSize: 13
        color: Theme.overlay0
    }

    CheckBox {
        id: transferBox
        objectName: "upgradeTransfers"
        visible: root.plan.undecidedTransfers > 0
        text: qsTr("Also mark %1 past operation(s) as internal transfers").arg(root.plan.undecidedTransfers)
        palette.windowText: Theme.text
    }
    Text {
        visible: transferBox.visible
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("These are the operations of Savings and Investments. They then leave your income and your "
            + "spending, also in the past months.")
        font.pixelSize: 12
        color: Theme.overlay0
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("This cannot be undone.")
        font.pixelSize: 13
        color: Theme.yellow
    }
    Text {
        visible: root.message.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.message
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        if (CategoryController.upgradeToNewDefaults(transferBox.visible && transferBox.checked))
            close()
        else
            message = CategoryController.statusText
    }
}
