pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── SavingsTermsDialog ───────────────────────────────────────────────────────
// The rate and the ceiling of a savings account: the rate from a day on, the
// rates before it (to change or remove), and the ceiling (the legal one of the
// type, another amount, or none). Save writes the ceiling, and the rate when
// there is one in the field. Reads and writes with SavingsAccountController.
FormDialog {
    id: root

    required property SavingsAccountController account

    dialogTitle: qsTr("Rate and ceiling")
    preferredWidth: 560

    // The rate in the fields: an id to change it, -1 for a new one.
    property int rateId: -1
    property string ceilingMode: "legal"
    property string message: ""

    function newRate() {
        rateId = -1
        percentRow.text = ""
        // The first rate counts from 1 January, for the interest of this year.
        const today = root.account.todayIso()
        sinceRow.text = root.account.rates.length > 0 ? today : today.slice(0, 4) + "-01-01"
    }
    function openTerms() {
        message = ""
        ceilingMode = root.account.ceilingMode
        ceilingRow.text = root.account.ceilingField
        newRate()
        open()
    }

    onOpened: percentRow.field.forceActiveFocus()

    component SectionTitle: Text {
        Layout.fillWidth: true
        font.pixelSize: 15
        font.bold: true
        color: Theme.text
    }
    component Help: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pixelSize: 13
        color: Theme.overlay0
    }

    SectionTitle { text: root.rateId < 0 ? qsTr("New rate") : qsTr("Change the rate") }
    FormRow { id: percentRow; objectName: "ratePercent"; label: qsTr("Rate (%)"); labelWidth: 90; placeholderText: qsTr("e.g. 1.70") }
    DateField { id: sinceRow; objectName: "rateSince"; label: qsTr("Since"); labelWidth: 90 }
    Help {
        text: qsTr("The rate of a year, as your bank gives it. Add a new one each time it changes: the interest of "
            + "each period keeps its own rate.")
    }

    ColumnLayout {
        visible: root.account.rates.length > 0
        Layout.fillWidth: true
        spacing: 0

        SectionTitle { Layout.bottomMargin: 6; text: qsTr("Rate history") }
        Repeater {
            model: root.account.rates
            delegate: TableRow {
                id: rateRow
                required property var modelData
                required property int index
                objectName: "savingsRateRow"
                rowIndex: index
                Layout.fillWidth: true
                Layout.preferredHeight: 38

                RowLayout {
                    anchors { fill: parent; leftMargin: 10; rightMargin: 4 }
                    spacing: 8
                    Text { Layout.preferredWidth: 64; text: rateRow.modelData.percentText; font.pixelSize: 14; font.bold: true; color: Theme.text }
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: rateRow.modelData.state === "now" ? qsTr("since %1 · today").arg(rateRow.modelData.dateText)
                            : rateRow.modelData.state === "later" ? qsTr("from %1").arg(rateRow.modelData.dateText)
                            : qsTr("since %1").arg(rateRow.modelData.dateText)
                        font.pixelSize: 13
                        color: rateRow.modelData.state === "now" ? Theme.blue : Theme.subtext0
                    }
                    GhostButton {
                        text: qsTr("Edit")
                        onClicked: {
                            root.rateId = rateRow.modelData.id
                            percentRow.text = rateRow.modelData.percentField
                            sinceRow.text = rateRow.modelData.dateIso
                            root.message = ""
                        }
                    }
                    GhostButton {
                        text: qsTr("Remove")
                        variant: "danger"
                        onClicked: removeRateDialog.openFor(rateRow.modelData)
                    }
                }
            }
        }
    }

    SectionTitle { text: qsTr("Ceiling") }
    ChipGroup {
        objectName: "ceilingChips"
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        model: [
            { value: "legal", label: root.account.legalCeilingText.length > 0
                ? qsTr("Of the type: %1").arg(root.account.legalCeilingText) : qsTr("Of the type: none") },
            { value: "own", label: qsTr("Another amount") },
            { value: "none", label: qsTr("No ceiling") }
        ]
        current: root.ceilingMode
        onPicked: (value) => {
            root.ceilingMode = value
            if (value === "own")
                ceilingRow.field.forceActiveFocus()
        }
    }
    FormRow {
        id: ceilingRow
        objectName: "ceilingAmount"
        visible: root.ceilingMode === "own"
        label: qsTr("Amount")
        labelWidth: 90
        placeholderText: qsTr("e.g. 1600 for a Livret Jeune")
    }

    Text {
        visible: root.message.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.message
        font.pixelSize: 13
        color: Theme.red
    }

    // The ceiling first: a second click after a refused rate writes it again,
    // and changes nothing.
    onSaveClicked: {
        const hasRate = root.rateId >= 0 || percentRow.text.trim().length > 0
        if (root.account.saveCeiling(root.ceilingMode, ceilingRow.text)
                && (!hasRate || root.account.saveRate(root.rateId, sinceRow.text, percentRow.text)))
            close()
        else
            message = root.account.error
    }

    ConfirmDialog {
        id: removeRateDialog
        dialogTitle: qsTr("Remove the rate")
        confirmText: qsTr("Remove")

        property int rateId: -1

        function openFor(rate) {
            rateId = rate.id
            message = qsTr("Remove the rate of %1 since %2? The rate before it then counts for this period.")
                .arg(rate.percentText).arg(rate.dateText)
            open()
        }

        onConfirmed: {
            root.message = root.account.removeRate(removeRateDialog.rateId) ? "" : root.account.error
            root.newRate()
        }
    }
}
