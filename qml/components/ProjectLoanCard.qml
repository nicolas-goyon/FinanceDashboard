pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectLoanCard ──────────────────────────────────────────────────────────
// One loan of a project. The user chooses what the app finds (the payment, the
// duration, the rate or the amount), and writes the rest.
//   loan: an entry of ProjectController.loans
SectionCard {
    id: root

    required property ProjectController project
    required property int loanId
    property var loan: ({})

    title: root.loan.name || ""
    trailing: root.loan.forStep || ""

    component LoanField: ColumnLayout {
        id: cell
        required property string name // the key of the field
        required property string label
        // 0 to 3 as in setLoanUnknown, -1 for a field that the app never finds.
        property int unknown: -1
        property string placeholder // what an empty field means
        readonly property bool found: cell.unknown >= 0 && cell.unknown === root.loan.unknown
        readonly property string error: root.loan.errors?.[cell.name] || ""

        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        spacing: 3
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: cell.label
            font.pixelSize: 13
            color: Theme.overlay0
        }
        ProjectField {
            objectName: "projectLoan_" + cell.name
            visible: !cell.found
            Layout.fillWidth: true
            formula: true
            placeholderText: cell.placeholder
            value: root.loan[cell.name] || ""
            onCommitted: (text) => root.project.setLoanField(root.loanId, cell.name, text)
        }
        Rectangle {
            visible: cell.found
            Layout.fillWidth: true
            implicitHeight: Theme.controlHeight
            radius: Theme.radiusControl
            color: Theme.selectedBg
            Text {
                anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                text: root.loan[cell.name] || ""
                font.pixelSize: 14
                font.bold: true
                color: Theme.text
            }
        }
        Text {
            visible: text.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: cell.error || root.loan.hints?.[cell.name] || ""
            font.pixelSize: 12
            color: cell.error.length > 0 ? Theme.red : Theme.overlay0
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Text { text: qsTr("Name"); font.pixelSize: 13; color: Theme.overlay0 }
        ProjectField {
            objectName: "projectLoanName"
            Layout.fillWidth: true
            Layout.maximumWidth: 260
            value: root.loan.name || ""
            onCommitted: (text) => root.project.setLoanName(root.loanId, text)
        }
        Item { Layout.fillWidth: true }
        PillButton {
            text: qsTr("Remove")
            variant: "neutral"
            onClicked: root.project.removeLoan(root.loanId)
        }
    }
    Text { text: qsTr("Find"); font.pixelSize: 13; color: Theme.overlay0 }
    ChipGroup {
        objectName: "projectLoanUnknown"
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        model: [
            { value: 0, label: qsTr("the payment") },
            { value: 1, label: qsTr("the duration") },
            { value: 2, label: qsTr("the rate") },
            { value: 3, label: qsTr("the amount") }
        ]
        current: root.loan.unknown
        onPicked: (value) => {
            root.forceActiveFocus() // the text of the current field first
            root.project.setLoanUnknown(root.loanId, value)
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: root.width >= 480 ? 3 : 2
        columnSpacing: 10
        rowSpacing: 10
        LoanField { name: "amount"; label: qsTr("Amount borrowed"); unknown: 3; placeholder: qsTr("automatic") }
        LoanField { name: "own"; label: qsTr("Own money"); placeholder: qsTr("all the savings") }
        LoanField { name: "rate"; label: qsTr("Rate a year"); unknown: 2 }
        LoanField { name: "insurance"; label: qsTr("Insurance a year") }
        LoanField { name: "months"; label: qsTr("Duration in months"); unknown: 1 }
        LoanField { name: "payment"; label: qsTr("Monthly payment"); unknown: 0 }
        LoanField { name: "fees"; label: qsTr("Fees and guarantee") }
        LoanField { name: "maxPayment"; label: qsTr("Maximum monthly payment") }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 3
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("Finished at the latest"); font.pixelSize: 13; color: Theme.overlay0 }
            MonthField {
                Layout.fillWidth: true
                Layout.maximumWidth: 260
                optional: true
                yearCount: 60
                year: root.loan.endYear || 0
                month: root.loan.endMonth || 1
                onPicked: (year, month) => root.project.setLoanEnd(root.loanId, year, month)
            }
        }
    }
    ProjectFigures { figures: root.loan.results || [] }
    Repeater {
        model: root.loan.notes || []
        delegate: NoteBox {
            required property var modelData
            text: modelData.text
            tone: modelData.tone
        }
    }
}
