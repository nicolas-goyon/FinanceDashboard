import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── GoalDialog ───────────────────────────────────────────────────────────────
// The form of one goal of the Forecast page: put an amount in each year, have
// an amount at the end of a year, or do better than the index. openNew() adds
// one, openFor(goal) changes an entry of ForecastController.goals.
FormDialog {
    id: root

    required property ForecastController forecast

    dialogTitle: root.goalId < 0 ? qsTr("Add a goal") : qsTr("Change the goal")
    saveText: root.goalId < 0 ? qsTr("Add") : qsTr("Save")
    preferredWidth: 460

    property int goalId: -1
    property string message: ""
    // The kinds of Data::GoalKind, in the order of the list.
    readonly property var kinds: ["value", "payment", "index"]
    readonly property string kind: root.kinds[Math.max(0, kindBox.currentIndex)]

    function openNew() {
        goalId = -1
        message = ""
        kindBox.currentIndex = 0
        amountRow.text = ""
        yearRow.text = forecast.goalYear()
        open()
    }
    function openFor(goal) {
        goalId = goal.id
        message = ""
        kindBox.currentIndex = kinds.indexOf(goal.kind)
        amountRow.text = goal.amountField
        yearRow.text = goal.year > 0 ? goal.year : forecast.goalYear()
        open()
    }

    onOpened: {
        if (amountRow.visible)
            amountRow.field.forceActiveFocus()
    }

    RowLayout {
        spacing: 10
        Text { Layout.preferredWidth: 80; text: qsTr("Goal"); font.pixelSize: 15; color: Theme.overlay0 }
        SelectBox {
            id: kindBox
            objectName: "goalKind"
            Layout.fillWidth: true
            model: [qsTr("Have an amount at the end of a year"), qsTr("Put an amount in each year"),
                    qsTr("Do better than the MSCI World")]
        }
    }
    FormRow {
        id: amountRow
        objectName: "goalAmount"
        visible: root.kind !== "index"
        label: qsTr("Amount")
        labelWidth: 80
        placeholderText: root.kind === "payment" ? qsTr("e.g. 6000") : qsTr("e.g. 75000")
    }
    FormRow {
        id: yearRow
        objectName: "goalYear"
        visible: root.kind === "value"
        label: qsTr("Year")
        labelWidth: 80
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.kind === "value" ? qsTr("The value of all your investment accounts at the end of this year, without a correction for inflation.")
            : root.kind === "payment" ? qsTr("The new money of each calendar year, in all your investment accounts. The money that you take out is subtracted.")
            : qsTr("Your return a year against the same money in the index, at the same dates, as on the Look back page.")
        font.pixelSize: 13
        color: Theme.overlay0
    }
    Text {
        objectName: "goalMessage"
        visible: root.message.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.message
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        if (root.forecast.saveGoal(root.goalId, root.kind, amountRow.text, yearRow.text))
            close()
        else
            message = root.forecast.goalError
    }
}
