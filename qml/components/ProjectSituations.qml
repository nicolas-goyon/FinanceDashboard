pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectSituations ────────────────────────────────────────────────────────
// The outlook of a project: what each situation of its script leaves after some
// years, in a table and month after month.
SectionCard {
    id: root

    required property ProjectController project
    readonly property var shown: root.project.situations
    readonly property var rows: root.shown.rows || []
    readonly property bool wide: root.width >= 900

    title: root.shown.title || qsTr("The situations")

    Component.onCompleted: curves.show(root.project.situationsChart())
    Connections {
        target: root.project
        function onChanged() { curves.show(root.project.situationsChart()) }
    }

    NoteBox {
        visible: text.length > 0
        tone: -1
        text: root.shown.error || ""
    }
    Text {
        objectName: "projectSituationsVerdict"
        visible: text.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: root.shown.verdict || ""
        font.pixelSize: 20
        font.bold: true
        font.family: Theme.displayFamily
        color: Theme.text
    }
    ProjectTable {
        visible: root.wide && root.rows.length > 0
        firstShare: 1.8
        header: root.shown.header || []
        rows: root.rows
    }
    // On a narrow window: one block for each situation.
    Repeater {
        model: root.wide ? [] : root.rows
        delegate: ColumnLayout {
            id: block
            required property var modelData
            Layout.fillWidth: true
            Layout.bottomMargin: 8
            spacing: 2
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: block.modelData.cells[0]
                font.pixelSize: 14
                font.bold: true
                color: Theme.text
            }
            Repeater {
                model: block.modelData.cells.slice(1)
                delegate: RowLayout {
                    id: figure
                    required property string modelData
                    required property int index
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: (root.shown.header || [])[figure.index + 1] || ""
                        font.pixelSize: 13
                        color: Theme.subtext0
                    }
                    Text {
                        text: figure.modelData
                        font.pixelSize: 13
                        font.bold: block.modelData.current
                        color: Theme.text
                    }
                }
            }
        }
    }
    Text {
        visible: curves.visible
        Layout.fillWidth: true
        Layout.topMargin: 6
        wrapMode: Text.WordWrap
        text: qsTr("Net worth: the savings and the value of the purchases, less the loans")
        font.pixelSize: 13
        color: Theme.subtext0
    }
    ProjectTimeChart { id: curves }
    Repeater {
        model: root.shown.notes || []
        delegate: NoteBox {
            required property var modelData
            tone: modelData.tone
            text: modelData.text
        }
    }
}
