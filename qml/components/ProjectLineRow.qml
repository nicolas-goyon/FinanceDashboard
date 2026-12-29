pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── ProjectLineRow ───────────────────────────────────────────────────────────
// One line of the sheet of a project: its name, its formula and its result. In a
// narrow place the formula goes under the name.
//   line: { name, formula, plain, unit, value, share, note, error }
//   unitVisible: the unit can be changed. If not, the share of the total shows
Item {
    id: root

    required property ProjectController project
    required property int lineId
    property var line: ({})
    property bool unitVisible: false
    readonly property bool wide: width >= 520
    readonly property string error: root.line.error || ""

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 7

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: 3 }
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            GridLayout {
                Layout.fillWidth: true
                columns: root.wide ? 2 : 1
                columnSpacing: 6
                rowSpacing: 0
                ProjectField {
                    objectName: "projectLineName"
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    flat: true
                    value: root.line.name || ""
                    onCommitted: (text) => root.project.setLineName(root.lineId, text)
                }
                ProjectField {
                    objectName: "projectLineFormula"
                    Layout.fillWidth: true
                    Layout.preferredWidth: root.wide ? 1.3 : 1
                    flat: true
                    formula: true
                    value: root.line.formula || ""
                    // A number of the user in the accent colour, a formula in grey.
                    resting: root.line.plain ? Theme.blue : Theme.overlay0
                    onCommitted: (text) => root.project.setLineFormula(root.lineId, text)
                }
            }
            GridLayout {
                columns: root.wide ? 2 : 1
                columnSpacing: 6
                rowSpacing: 0
                Layout.alignment: Qt.AlignVCenter
                Text {
                    Layout.preferredWidth: 96
                    horizontalAlignment: Text.AlignRight
                    text: root.line.value || ""
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 10
                    font.pixelSize: 14
                    font.bold: true
                    color: root.error.length > 0 ? Theme.red : Theme.text
                }
                Text {
                    visible: !root.unitVisible
                    Layout.preferredWidth: root.wide ? 56 : 96
                    horizontalAlignment: Text.AlignRight
                    text: root.line.share || ""
                    font.pixelSize: 13
                    color: Theme.overlay0
                }
                SelectBox {
                    objectName: "projectLineUnit"
                    visible: root.unitVisible
                    Layout.preferredWidth: 96
                    implicitHeight: 30
                    leftPadding: 8
                    font.pixelSize: 13
                    model: ["€", "%", qsTr("months"), qsTr("number")]
                    currentIndex: root.line.unit || 0
                    onActivated: (index) => {
                        root.project.setLineUnit(root.lineId, index)
                        currentIndex = Qt.binding(() => root.line.unit || 0)
                    }
                }
            }
            GhostButton {
                objectName: "projectLineRemove"
                Layout.preferredWidth: 26
                text: "×"
                variant: "danger"
                horizontalPadding: 0
                onClicked: root.project.removeLine(root.lineId)
            }
        }
        // The comment of the script.
        Text {
            objectName: "projectLineNote"
            visible: text.length > 0
            Layout.fillWidth: true
            Layout.leftMargin: 6
            Layout.bottomMargin: 4
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: root.line.note || ""
            font.pixelSize: 13
            color: Theme.overlay0
        }
        Text {
            visible: root.error.length > 0
            Layout.fillWidth: true
            Layout.leftMargin: 6
            Layout.bottomMargin: 4
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: root.error
            font.pixelSize: 13
            color: Theme.red
        }
    }
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Theme.surface0
    }
}
