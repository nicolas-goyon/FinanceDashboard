import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── Projects → a project → Script ────────────────────────────────────────────
// The text that defines all of the project. The other tabs change the same text.
ColumnLayout {
    id: page

    required property ProjectController project

    spacing: 12

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("The script defines all of the project: what to buy and to sell, the costs, the loans and the calculations. The other tabs change the same text. It has none of your accounts.")
        font.pixelSize: 14
        color: Theme.subtext0
    }
    NoteBox {
        id: refused
        visible: false
        tone: -1
        text: qsTr("This text is not saved: a script cannot be empty or longer than 50 000 characters.")
    }
    ProjectScriptEditor {
        Layout.fillWidth: true
        value: page.project.script
        projectId: page.project.projectId
        onEdited: (text) => refused.visible = !page.project.setScript(text, true)
        onFinished: (text) => refused.visible = !page.project.setScript(text, false)
    }
}
