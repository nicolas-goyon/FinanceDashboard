pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import FinanceDashboard

// ProjectScriptPanel: a category opens with a click, an entry gives its text, and the
// number of a line does not insert anything.
Item {
    id: root
    width: 420
    height: 600

    ProjectScriptPanel {
        id: panel
        anchors.fill: parent
        library: [{ id: "functions", title: "Functions", entries: [
            { label: "MIN(a; b)", type: "number", text: "The smallest value.", insert: "MIN({1}; 2)", alone: false, line: 0, value: "" },
            { label: "MAX(a; b)", type: "number", text: "The largest value.", insert: "MAX({1}; 2)", alone: false, line: 0, value: "" }] }]
        names: [{ id: "assumptions", title: "Assumptions", entries: [
            { label: "[Loyer payé]", type: "amount", text: "", insert: "[Loyer payé]", alone: false, line: 7, value: "700 €" }] }]
    }
    SignalSpy { id: inserted; target: panel; signalName: "inserted" }
    SignalSpy { id: line; target: panel; signalName: "lineRequested" }

    TestCase {
        name: "ProjectScriptPanel"
        when: windowShown

        function init() {
            inserted.clear()
            line.clear()
            findChild(panel, "scriptSearch").text = ""
            panel.tab = "library"
            panel.openId = ""
        }
        function test_categoryThenEntry() {
            compare(findChild(panel, "scriptEntry"), null)
            mouseClick(findChild(panel, "scriptGroup_functions"))
            tryVerify(() => findChild(panel, "scriptEntry") !== null)
            waitForRendering(panel)
            mouseClick(findChild(panel, "scriptEntry"))
            compare(inserted.count, 1)
            compare(inserted.signalArguments[0][0], "MIN({1}; 2)")
        }
        function test_searchAndLine() {
            panel.tab = "names"
            findChild(panel, "scriptSearch").text = "PAYE"
            tryVerify(() => findChild(panel, "scriptEntryLine") !== null)
            waitForRendering(panel)
            mouseClick(findChild(panel, "scriptEntryLine"))
            compare(line.count, 1)
            compare(line.signalArguments[0][0], 7)
            compare(inserted.count, 0)
            findChild(panel, "scriptSearch").text = "nothing"
            tryVerify(() => findChild(panel, "scriptEntry") === null)
        }
    }
}
