pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import FinanceDashboard

// ── Projects → a project → Presentation ──────────────────────────────────────
// The project on one page, to show to someone: nothing to edit.
ColumnLayout {
    id: page

    required property ProjectController project
    readonly property var shown: page.project.presentation
    readonly property bool ready: page.shown.headline !== undefined
    readonly property bool hasLoan: (page.shown.credits || []).length > 0

    spacing: 18

    NoteBox {
        visible: !page.ready
        tone: -1
        text: qsTr("A line or a loan has an error. Correct it in Calculations to see the presentation.")
    }
    Text {
        objectName: "projectHeadline"
        visible: page.ready
        Layout.fillWidth: true
        Layout.maximumWidth: 760
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: page.shown.headline || ""
        font.pixelSize: page.width >= 700 ? 32 : 24
        font.bold: true
        font.family: Theme.displayFamily
        color: Theme.text
    }
    ProjectSituations {
        visible: page.project.situations.title !== undefined || page.project.situations.error !== undefined
        Layout.fillWidth: true
        project: page.project
    }
    ProjectRentComparison {
        visible: page.project.comparison.verdict !== undefined || page.project.comparison.error !== undefined
        Layout.fillWidth: true
        project: page.project
    }
    GridLayout {
        visible: page.ready
        Layout.fillWidth: true
        columns: width >= 800 ? 2 : 1
        columnSpacing: 24
        rowSpacing: 18

        SectionCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            title: qsTr("Where the money goes")
            PartsBar { parts: page.shown.uses || [] }
        }
        SectionCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            title: qsTr("Where it comes from")
            PartsBar { parts: page.shown.sources || [] }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: page.shown.sourceNote || ""
                font.pixelSize: 13
                color: Theme.overlay0
            }
        }
        SectionCard {
            visible: page.hasLoan
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            title: qsTr("What is left to pay back (€)")
            ProjectLoansChart { Layout.fillWidth: true; project: page.project }
        }
        SectionCard {
            visible: page.hasLoan
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            title: qsTr("The price of the loan")
            Repeater {
                model: page.shown.credits || []
                delegate: ColumnLayout {
                    id: credit
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8
                    spacing: 8
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: credit.modelData.title
                        font.pixelSize: 14
                        font.bold: true
                        color: Theme.text
                    }
                    PartsBar { parts: credit.modelData.parts }
                }
            }
        }
    }
    SectionCard {
        visible: (page.shown.figures || []).length > 0
        Layout.fillWidth: true
        title: qsTr("To remember")
        ProjectFigures { figures: page.shown.figures || []; valueSize: 24; spacing: 32 }
    }
    ProjectCalendar {
        visible: page.ready
        Layout.fillWidth: true
        steps: page.project.calendar
    }
}
