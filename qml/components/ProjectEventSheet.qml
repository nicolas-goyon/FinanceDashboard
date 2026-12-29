pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectEventSheet ────────────────────────────────────────────────────────
// A purchase or a sale in Calculations: its name, its date, its lines, and its
// loans under it.
//   group: an entry of ProjectController.eventGroups
//   events, lines, loans: the maps of the controller, read once by the page
ColumnLayout {
    id: root

    required property ProjectController project
    required property var group
    property var events: ({})
    property var lines: ({})
    property var loans: ({})
    readonly property int step: root.group.step
    readonly property var event: root.events[root.step] ?? ({})
    readonly property bool wide: width >= 760

    spacing: 18
    opacity: root.event.skipped ? 0.6 : 1

    SectionCard {
        Layout.fillWidth: true
        title: root.group.sale ? qsTr("Sale of \"%1\"").arg(root.event.name || "") : root.event.name || ""
        trailing: root.event.total || ""

        GridLayout {
            Layout.fillWidth: true
            columns: root.wide ? 3 : 1
            columnSpacing: 18
            rowSpacing: 10
            ColumnLayout {
                visible: !root.group.sale
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                spacing: 3
                Text { text: qsTr("Name"); font.pixelSize: 13; color: Theme.overlay0 }
                ProjectField {
                    objectName: "projectEventName_" + root.step
                    Layout.fillWidth: true
                    Layout.maximumWidth: 300
                    value: root.event.name || ""
                    onCommitted: (text) => root.project.setEventName(root.step, text)
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1.4
                Layout.alignment: Qt.AlignTop
                spacing: 3
                Text { text: qsTr("Date"); font.pixelSize: 13; color: Theme.overlay0 }
                ProjectEventDate {
                    Layout.fillWidth: true
                    project: root.project
                    step: root.step
                    event: root.event
                }
            }
            Flow {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: root.wide ? Qt.AlignBottom : Qt.AlignLeft
                layoutDirection: root.wide ? Qt.RightToLeft : Qt.LeftToRight
                spacing: 6
                GhostButton {
                    objectName: "projectRemoveEvent_" + root.step
                    text: qsTr("Remove")
                    variant: "danger"
                    onClicked: {
                        root.forceActiveFocus()
                        root.project.removeEvent(root.step)
                    }
                }
                GhostButton {
                    objectName: "projectAddSale_" + root.step
                    visible: root.event.canSell || false
                    text: qsTr("＋  Sale")
                    textColor: Theme.blue
                    onClicked: {
                        root.forceActiveFocus()
                        root.project.addSale(root.step)
                    }
                }
            }
        }
        Repeater {
            model: root.group.sections
            delegate: ColumnLayout {
                id: section
                required property var modelData
                required property int index
                // The first part always shows. The others show with their first line.
                visible: index === 0 || modelData.ids.length > 0
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 0
                Text { text: section.modelData.title; font.pixelSize: 14; font.bold: true; color: Theme.text; Layout.bottomMargin: 4 }
                Repeater {
                    model: section.modelData.ids
                    delegate: ProjectLineRow {
                        required property int modelData
                        project: root.project
                        lineId: modelData
                        line: root.lines[modelData] ?? ({})
                    }
                }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: root.group.sections
                delegate: GhostButton {
                    required property var modelData
                    objectName: "projectAddLine_" + root.step + "_" + (modelData.part || modelData.section)
                    text: "＋  " + (root.group.sale ? qsTr("Cost") : modelData.title)
                    textColor: Theme.blue
                    onClicked: {
                        root.forceActiveFocus()
                        if (modelData.part > 0)
                            root.project.addLineTo(modelData.part)
                        else
                            root.project.addLine(modelData.section, modelData.step)
                    }
                }
            }
            GhostButton {
                objectName: "projectAddLoan_" + root.step
                visible: !root.group.sale
                text: qsTr("＋  Loan")
                textColor: Theme.blue
                onClicked: {
                    root.forceActiveFocus()
                    root.project.addLoan(root.step)
                }
            }
        }
        ProjectFigures { figures: root.event.figures || [] }
        Repeater {
            model: root.event.notes || []
            delegate: NoteBox {
                required property var modelData
                text: modelData.text
                tone: modelData.tone
            }
        }
    }
    GridLayout {
        visible: root.group.loanIds.length > 0
        Layout.fillWidth: true
        columns: root.width >= 900 && root.group.loanIds.length > 1 ? 2 : 1
        columnSpacing: 24
        rowSpacing: 18
        Repeater {
            model: root.group.loanIds
            delegate: ProjectLoanCard {
                required property int modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                project: root.project
                loanId: modelData
                loan: root.loans[modelData] ?? ({})
            }
        }
    }
}
