pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// ── ProjectScriptEditor ──────────────────────────────────────────────────────
// The text that defines a project, with its colours, its errors and what the app
// understands. A panel beside it has what a script can use. It saves nothing.
//   value: the text of the project. It shows when the user does not write
//   projectId: the accounts and the income to use, or -1
//   edited(text): a moment after the last key; finished(text): the user leaves it
ColumnLayout {
    id: root

    property string value: ""
    property int projectId: -1
    property alias text: area.text

    signal edited(string text)
    signal finished(string text)

    readonly property bool wide: width >= 860
    readonly property real rowHeight: area.lineCount > 0 ? area.contentHeight / area.lineCount : 18

    function showValue() {
        if (area.activeFocus || area.text === root.value)
            return
        const position = area.cursorPosition
        area.text = root.value
        area.cursorPosition = Math.min(position, area.length)
    }
    function goTo(line) {
        area.cursorPosition = area.text.split("\n").slice(0, line - 1).join("\n").length + (line > 1 ? 1 : 0)
        area.forceActiveFocus()
    }
    function lineStart(position) {
        return position === 0 ? 0 : area.text.lastIndexOf("\n", position - 1) + 1
    }
    // The text of the panel. Its part between { and } is selected.
    function insert(text, alone) {
        area.forceActiveFocus()
        if (area.selectedText.length > 0)
            area.remove(area.selectionStart, area.selectionEnd)
        let at = area.cursorPosition
        if (alone) {
            // On its own line: this one if it is empty, or a new one after it.
            const start = root.lineStart(at)
            const next = area.text.indexOf("\n", at)
            const end = next < 0 ? area.length : next
            const line = area.text.slice(start, end)
            const indent = text.indexOf("\n") < 0 ? line.match(/^\s*/)[0] : ""
            at = end
            text = (line.trim().length > 0 ? "\n" + indent : "") + text
        }
        const open = text.indexOf("{")
        const close = text.indexOf("}")
        const typed = open < 0 ? text : text.slice(0, open) + text.slice(open + 1, close) + text.slice(close + 1)
        area.insert(at, typed)
        if (open < 0)
            area.cursorPosition = at + typed.length
        else
            area.select(at + open, at + close - 1)
    }
    // Puts the lines of the selection in comments, or takes them out.
    function toggleComment() {
        area.forceActiveFocus()
        const from = root.lineStart(area.selectionStart)
        const next = area.text.indexOf("\n", Math.max(from, area.selectionEnd - (area.selectionEnd > area.selectionStart ? 1 : 0)))
        const to = next < 0 ? area.length : next
        const lines = area.text.slice(from, to).split("\n")
        const all = lines.every((line) => line.trim().length === 0 || line.trim().startsWith("#"))
        const changed = lines.map((line) => all ? line.replace(/^(\s*)# ?/, "$1") : line.trim().length === 0 ? line : line.replace(/^(\s*)/, "$1# ")).join("\n")
        if (changed === lines.join("\n"))
            return
        area.remove(from, to)
        area.insert(from, changed)
        if (lines.length > 1)
            area.select(from, from + changed.length)
        else
            area.cursorPosition = from + changed.length
    }
    function copyAll() {
        const position = area.cursorPosition
        area.selectAll()
        area.copy()
        area.deselect()
        area.cursorPosition = position
        copied.restart()
    }

    onValueChanged: root.showValue()
    Component.onCompleted: {
        root.showValue()
        checker.check()
    }

    ProjectScriptChecker {
        id: checker
        script: area.text
        projectId: root.projectId
    }
    ProjectScriptColors {
        target: area.textDocument
        keyword: Theme.blue
        name: Theme.green
        comment: Theme.overlay0
        error: Theme.red
        problems: checker.problems
    }
    Timer {
        id: pause
        interval: 1200
        onTriggered: root.edited(area.text)
    }
    Timer { id: copied; interval: 2000 }

    spacing: 10

    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Text {
            objectName: "scriptState"
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: checker.problems.length === 0 ? checker.summary
                : (checker.problems.length === 1 ? qsTr("1 line to correct") : qsTr("%1 lines to correct").arg(checker.problems.length))
            font.pixelSize: 14
            font.bold: true
            color: checker.problems.length === 0 ? Theme.text : Theme.red
        }
        GhostButton {
            objectName: "scriptGuide"
            text: guide.visible ? qsTr("Close the guide") : qsTr("Guide")
            textColor: Theme.blue
            onClicked: guide.visible = !guide.visible
        }
        GhostButton {
            objectName: "scriptComment"
            text: qsTr("# Comment")
            textColor: Theme.blue
            enabled: area.length > 0
            onClicked: root.toggleComment()
        }
        GhostButton {
            objectName: "scriptOpen"
            text: qsTr("Open a file")
            textColor: Theme.blue
            onClicked: fileDialog.open()
        }
        GhostButton {
            objectName: "scriptCopy"
            text: copied.running ? qsTr("Copied") : qsTr("Copy")
            textColor: Theme.blue
            enabled: area.length > 0
            onClicked: root.copyAll()
        }
    }

    SectionCard {
        id: guide
        visible: false
        Layout.fillWidth: true
        title: qsTr("How to write a script")
        hint: qsTr("Each keyword works in English and in French. The spaces at the start of a line are free.")
        ScrollView {
            Layout.fillWidth: true
            contentWidth: guideText.implicitWidth
            Text {
                id: guideText
                textFormat: Text.PlainText
                text: checker.guide
                font.family: Fonts.monospace
                font.pixelSize: 13
                color: Theme.text
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: root.wide ? 2 : 1
        columnSpacing: 20
        rowSpacing: 14

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1.7
            Layout.alignment: Qt.AlignTop
            spacing: 8

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 540
                radius: Theme.radiusControl
                color: Theme.inputBg
                border.color: area.activeFocus ? Theme.blue : Theme.surface1
                clip: true

                // The number of each line. The font is the one of the text.
                Item {
                    id: numbers
                    anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 1 }
                    width: numberText.implicitWidth + 18
                    clip: true
                    Repeater {
                        model: checker.problems
                        delegate: Rectangle {
                            required property var modelData
                            y: area.topPadding + (modelData.line - 1) * root.rowHeight - scroll.offset
                            width: numbers.width
                            height: root.rowHeight
                            color: Theme.dangerBg
                        }
                    }
                    Text {
                        id: numberText
                        x: 8
                        y: area.topPadding - scroll.offset
                        horizontalAlignment: Text.AlignRight
                        text: Array.from({ length: Math.max(1, area.lineCount) }, (unused, index) => index + 1).join("\n")
                        font: area.font
                        color: Theme.overlay0
                    }
                }
                ScrollView {
                    id: scroll
                    readonly property real offset: (contentItem as Flickable)?.contentY ?? 0
                    anchors { left: numbers.right; right: parent.right; top: parent.top; bottom: parent.bottom; margins: 1 }
                    TextArea {
                        id: area
                        objectName: "projectScript"
                        Accessible.name: qsTr("Script of the project")
                        wrapMode: TextEdit.NoWrap
                        textFormat: TextEdit.PlainText
                        selectByMouse: true
                        persistentSelection: true
                        font.family: Fonts.monospace
                        font.pixelSize: 14
                        color: Theme.text
                        placeholderText: qsTr("Paste or write a script here.")
                        placeholderTextColor: Theme.overlay0
                        selectionColor: Theme.blue
                        selectedTextColor: Theme.base
                        leftPadding: 8
                        topPadding: 10
                        bottomPadding: 10
                        background: null
                        onTextChanged: {
                            if (area.activeFocus)
                                pause.restart()
                        }
                        onActiveFocusChanged: {
                            if (area.activeFocus)
                                return
                            pause.stop()
                            root.finished(area.text)
                            root.showValue()
                        }
                        // As in the fields of the other tabs.
                        Keys.onEscapePressed: area.focus = false
                        // On a French keyboard, "/" is on the key of ":".
                        Keys.onPressed: (event) => {
                            if ((event.modifiers & Qt.ControlModifier) && (event.key === Qt.Key_Slash || event.key === Qt.Key_Colon)) {
                                root.toggleComment()
                                event.accepted = true
                            }
                        }
                    }
                }
            }
            Repeater {
                model: checker.problems
                delegate: Text {
                    id: problem
                    required property var modelData
                    objectName: "scriptProblem"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: qsTr("Line %1: %2").arg(modelData.line).arg(modelData.text)
                    font.pixelSize: 14
                    font.underline: problemHover.hovered
                    color: Theme.red
                    HoverHandler { id: problemHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.goTo(problem.modelData.line) }
                }
            }
        }

        ProjectScriptPanel {
            objectName: "scriptPanel"
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: 540
            Layout.alignment: Qt.AlignTop
            library: checker.library
            names: checker.names
            codeFont: Fonts.monospace
            onInserted: (text, alone) => root.insert(text, alone)
            onLineRequested: (line) => root.goTo(line)
        }
    }

    SectionCard {
        Layout.fillWidth: true
        title: qsTr("What the script gives")
        EmptyState {
            visible: checker.events.length === 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            message: qsTr("The purchases and the sales show here.")
        }
        Repeater {
            model: checker.events
            delegate: ColumnLayout {
                id: event
                required property var modelData
                Layout.fillWidth: true
                spacing: 1
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: event.modelData.title
                        font.pixelSize: 14
                        font.bold: true
                        color: Theme.text
                    }
                    Text { text: event.modelData.value; font.pixelSize: 15; font.bold: true; color: Theme.text }
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: event.modelData.month + (event.modelData.detail.length > 0 ? " · " + event.modelData.detail : "")
                    font.pixelSize: 13
                    color: Theme.overlay0
                }
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose a script")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Text files (*.txt)"), qsTr("All files (*)")]
        onAccepted: {
            const text = checker.readFile(selectedFile)
            if (text.length === 0)
                return
            area.text = text
            root.finished(text)
        }
    }
}
