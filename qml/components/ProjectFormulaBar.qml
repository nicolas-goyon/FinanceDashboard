pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── ProjectFormulaBar ────────────────────────────────────────────────────────
// What the formula in the field can use, at the bottom of the page: a click puts
// it in the field, at the cursor. It shows while a formula has the focus.
Rectangle {
    id: root

    required property ProjectController project
    // The field, or null.
    property ProjectField field: null

    function insert(text) {
        root.field.remove(root.field.selectionStart, root.field.selectionEnd)
        root.field.insert(root.field.cursorPosition, text)
    }

    visible: root.field !== null
    implicitHeight: visible ? column.implicitHeight + 20 : 0
    color: Theme.elevatedBg
    border.color: Theme.surface0
    radius: Theme.radiusControl

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
        spacing: 6

        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: qsTr("Insert in the formula. Example: 8 % * [Price]")
            font.pixelSize: 13
            color: Theme.overlay0
        }
        Flickable {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(chips.implicitHeight, 92)
            contentHeight: chips.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollBar { id: scrollBar }

            Flow {
                id: chips
                width: parent.width - scrollBar.width
                spacing: 6
                Repeater {
                    objectName: "projectReferences"
                    // The lines of the project first, then the figures of the app.
                    model: {
                        if (!root.visible)
                            return []
                        const lines = root.project.lines
                        return root.project.costGroups.concat(root.project.otherGroups)
                            .reduce((ids, group) => ids.concat(group.ids), [])
                            .map((id) => ({ label: lines[id].name + " · " + lines[id].value, text: "[" + lines[id].name + "]" }))
                            .concat(root.project.references)
                    }
                    delegate: GhostButton {
                        required property var modelData
                        text: modelData.label
                        onClicked: root.insert(modelData.text)
                    }
                }
            }
        }
    }
}
