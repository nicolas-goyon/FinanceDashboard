pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

// ── AccountOrderDialog ───────────────────────────────────────────────────────
// The order of some accounts: one line for each, with a button to move it up
// and one to move it down. Nothing changes before Save.
//
//   openFor([{ id, name, color }]); orderChosen(ids)
FormDialog {
    id: root
    dialogTitle: qsTr("Rearrange the accounts")
    preferredWidth: 420

    property var entries: []

    signal orderChosen(var ids)

    function openFor(entries) {
        root.entries = entries
        root.open()
    }

    function move(from, to) {
        const list = root.entries.slice()
        list.splice(to, 0, list.splice(from, 1)[0])
        root.entries = list
    }

    onSaveClicked: {
        root.orderChosen(root.entries.map((entry) => entry.id))
        root.close()
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 6

        Repeater {
            model: root.entries
            delegate: Rectangle {
                id: line
                required property var modelData
                required property int index
                objectName: "accountOrder_" + index
                Layout.fillWidth: true
                implicitHeight: 40
                radius: Theme.radiusControl
                color: Theme.mantle
                border.color: Theme.surface0

                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 8 }
                    spacing: 10
                    Rectangle {
                        Layout.preferredWidth: 12; Layout.preferredHeight: 12; radius: 6
                        color: line.modelData.color
                    }
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: line.modelData.name
                        font.pixelSize: 14
                        color: Theme.text
                    }
                    GhostButton {
                        objectName: "accountOrderUp_" + line.index
                        text: "↑"
                        enabled: line.index > 0
                        opacity: enabled ? 1 : 0.35
                        onClicked: root.move(line.index, line.index - 1)
                    }
                    GhostButton {
                        objectName: "accountOrderDown_" + line.index
                        text: "↓"
                        enabled: line.index < root.entries.length - 1
                        opacity: enabled ? 1 : 0.35
                        onClicked: root.move(line.index, line.index + 1)
                    }
                }
            }
        }
    }
}
