import QtQuick
import QtTest
import FinanceDashboard

// SectionTabs: the current tab stays in view in a narrow window, a long name
// is cut, and a click sends the id of the tab.
Item {
    width: 400
    height: 100

    SectionTabs {
        id: tabs
        width: 400
        height: 36
        currentViewId: "a"
        views: [
            { id: "a", label: "Overview" },
            { id: "b", label: "A current account with a very long name, longer than a tab" },
            { id: "c", label: "All operations" },
            { id: "d", label: "Internal transfers" },
            { id: "e", label: "Import a statement" }
        ]
    }
    SignalSpy { id: spy; target: tabs; signalName: "viewSelected" }

    TestCase {
        name: "SectionTabs"
        when: windowShown

        function inView(id) {
            const tab = findChild(tabs, "sectionTab_" + id)
            return tab.x >= tabs.contentX && tab.x + tab.width <= tabs.contentX + tabs.width
        }

        function test_currentTabInView() {
            tabs.currentViewId = "e"
            tryVerify(() => inView("e"))
            verify(tabs.contentX > 0)
            tabs.currentViewId = "a"
            tryCompare(tabs, "contentX", 0)
        }

        function test_narrowerWindow() {
            tabs.width = 1000
            tabs.currentViewId = "e"
            tryVerify(() => inView("e"))
            tabs.width = 400
            tryVerify(() => inView("e"))
        }

        function test_longNameIsCut() {
            verify(findChild(tabs, "sectionTab_b").width <= 248)
        }

        function test_click() {
            tabs.currentViewId = "a"
            tryCompare(tabs, "contentX", 0)
            mouseClick(findChild(tabs, "sectionTab_b"))
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], "b")
        }
    }
}
