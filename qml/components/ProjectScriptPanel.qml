pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── ProjectScriptPanel ───────────────────────────────────────────────────────
// Beside the script editor: what a script can use, by category, with its type and
// its explanation. A click gives the text to insert. The second tab has the names of
// this script, with their results.
//   library, names: the lists of ProjectScriptChecker (ProjectLibrary.h)
//   inserted(text, alone): `alone` is for a line of its own. lineRequested(line)
ColumnLayout {
    id: root

    property var library: []
    property var names: []
    property string codeFont: "monospace"

    signal inserted(string text, bool alone)
    signal lineRequested(int line)

    property string tab: "library"
    property string openId // the category that is open, or empty
    readonly property string wanted: root.plain(search.text.trim())

    // Without case and accents.
    function plain(text) {
        return text.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase()
    }
    function found(entries) {
        return root.wanted.length === 0 ? entries
            : entries.filter((entry) => root.plain(entry.label + " " + entry.text).indexOf(root.wanted) >= 0)
    }

    spacing: 8

    SectionTabs {
        Layout.fillWidth: true
        views: [{ id: "library", label: qsTr("Insert") }, { id: "names", label: qsTr("This project") }]
        currentViewId: root.tab
        onViewSelected: (viewId) => {
            root.tab = viewId
            root.openId = ""
        }
    }
    TextField {
        id: search
        objectName: "scriptSearch"
        Layout.fillWidth: true
        placeholderText: qsTr("Search: rate, before, MIN…")
        font.pixelSize: 14
        color: Theme.text
        placeholderTextColor: Theme.overlay0
        background: Rectangle {
            radius: Theme.radiusControl
            color: Theme.inputBg
            border.color: search.activeFocus ? Theme.blue : Theme.surface1
        }
        Keys.onEscapePressed: {
            search.text = ""
            search.focus = false
        }
    }
    ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 0
            Repeater {
                model: root.tab === "names" ? root.names : root.library
                delegate: ColumnLayout {
                    id: group
                    required property var modelData
                    readonly property var entries: root.found(group.modelData.entries)
                    readonly property bool open: root.wanted.length > 0 || root.openId === group.modelData.id
                    visible: group.entries.length > 0
                    Layout.fillWidth: true
                    spacing: 0

                    Rectangle {
                        objectName: "scriptGroup_" + group.modelData.id
                        Layout.fillWidth: true
                        implicitHeight: 34
                        color: groupHover.hovered ? Theme.surfaceHover : "transparent"
                        Text {
                            anchors { left: parent.left; right: count.left; verticalCenter: parent.verticalCenter; leftMargin: 6; rightMargin: 6 }
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: (group.open ? "▾  " : "▸  ") + group.modelData.title
                            font.pixelSize: 14
                            font.bold: true
                            color: Theme.text
                        }
                        Text {
                            id: count
                            anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: 10 }
                            text: group.entries.length
                            font.pixelSize: 13
                            color: Theme.overlay0
                        }
                        HoverHandler { id: groupHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: root.openId = group.open ? "" : group.modelData.id }
                    }
                    Repeater {
                        model: group.open ? group.entries : []
                        delegate: Rectangle {
                            id: entry
                            required property var modelData
                            objectName: "scriptEntry"
                            Layout.fillWidth: true
                            implicitHeight: words.implicitHeight + 14
                            radius: Theme.radiusControl
                            color: entryHover.hovered ? Theme.surfaceHover : "transparent"

                            HoverHandler { id: entryHover; cursorShape: Qt.PointingHandCursor }
                            // One handler: a click on the number of the line inserts nothing.
                            TapHandler {
                                gesturePolicy: TapHandler.ReleaseWithinBounds
                                onTapped: (point) => {
                                    if (lineText.visible && lineText.contains(lineText.mapFromItem(entry, point.position)))
                                        root.lineRequested(entry.modelData.line)
                                    else
                                        root.inserted(entry.modelData.insert, entry.modelData.alone)
                                }
                            }

                            ColumnLayout {
                                id: words
                                anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 12; rightMargin: 10; topMargin: 7 }
                                spacing: 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                        textFormat: Text.PlainText
                                        text: entry.modelData.label
                                        font.family: root.codeFont
                                        font.pixelSize: 13
                                        color: Theme.blue
                                    }
                                    Text {
                                        Layout.alignment: Qt.AlignTop
                                        text: entry.modelData.value.length > 0 ? entry.modelData.value : entry.modelData.type
                                        font.pixelSize: 13
                                        font.bold: entry.modelData.value.length > 0
                                        color: entry.modelData.value.length > 0 ? Theme.text : Theme.overlay0
                                    }
                                }
                                RowLayout {
                                    visible: entry.modelData.text.length > 0 || entry.modelData.line > 0
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        textFormat: Text.PlainText
                                        text: entry.modelData.text
                                        font.pixelSize: 13
                                        color: Theme.subtext0
                                    }
                                    Text {
                                        id: lineText
                                        objectName: "scriptEntryLine"
                                        visible: entry.modelData.line > 0
                                        Layout.alignment: Qt.AlignTop
                                        text: qsTr("line %1").arg(entry.modelData.line)
                                        font.pixelSize: 13
                                        font.underline: lineHover.hovered
                                        color: Theme.overlay0
                                        HoverHandler { id: lineHover }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            Text {
                visible: root.wanted.length > 0 && (root.tab === "names" ? root.names : root.library).every((group) => root.found(group.entries).length === 0)
                Layout.fillWidth: true
                Layout.margins: 8
                wrapMode: Text.WordWrap
                text: qsTr("Nothing has this name.")
                font.pixelSize: 13
                color: Theme.overlay0
            }
            Text {
                visible: root.tab === "names" && root.names.length === 0
                Layout.fillWidth: true
                Layout.margins: 8
                wrapMode: Text.WordWrap
                text: qsTr("The lines, the purchases and the loans of the script show here, with their results.")
                font.pixelSize: 13
                color: Theme.overlay0
            }
        }
    }
}
