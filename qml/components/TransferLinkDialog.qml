import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── TransferLinkDialog ───────────────────────────────────────────────────────
// Proposes to link what a form or an import just added to the operation of
// another account (an internal transfer, TransferMatcher). The page calls
// begin() before the write and propose() after it: the dialog opens only when
// there is a pair. A pair with no answer stays on the Internal Transfers page.
//
//   linked(): an answer was saved, the page can read its data again
FormDialog {
    id: root

    signal linked()

    function begin() {
        transfers.begin()
    }
    function propose() {
        if (transfers.propose())
            open()
    }

    dialogTitle: qsTr("Link the internal transfers?")
    saveText: qsTr("Later")
    cancelVisible: false
    preferredWidth: 680
    onSaveClicked: close()
    onClosed: root.linked()

    TransfersController {
        id: transfers
        onChanged: {
            if (root.opened && transfers.suggestions.length === 0 && transfers.roundUpPairCount === 0)
                root.close()
        }
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The app found the same money on another account. A linked transfer is not income and not "
            + "spending. The ones that you leave stay in Cash Flow → Internal Transfers.")
        font.pixelSize: 13
        color: Theme.overlay0
    }
    TransferSuggestions {
        Layout.fillWidth: true
        controller: transfers
    }
    PillButton {
        visible: transfers.roundUpPairCount > 0
        text: qsTr("Link the %1 round-ups").arg(transfers.roundUpPairCount)
        variant: "primary"
        onClicked: transfers.linkRoundUps()
    }
    PillButton {
        visible: transfers.exactCount > 1
        text: qsTr("Link the %1 with the same amount").arg(transfers.exactCount)
        variant: "primary"
        onClicked: transfers.confirmAll()
    }
}
