import QtQuick
import QtTest
import FinanceDashboard

// SectionTabs: the tabs that do not fit go to the menu of the "⋯" button, the
// current tab stays in the row, a long name is cut, and a click (on a tab or
// in the menu) sends the id of the page.
Item {
    width: 1000
    height: 300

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
    SignalSpy { id: menuSpy; target: tabs; signalName: "viewMenuRequested" }

    TestCase {
        name: "SectionTabs"
        when: windowShown

        function inView(id) {
            const tab = findChild(tabs, "sectionTab_" + id)
            const more = findChild(tabs, "sectionTabsMore")
            return tab.visible && tab.x + tab.width <= (more.visible ? more.x : tabs.width)
        }
        // The ids of the pages in the menu.
        function menuIds() { return tabs.overflowViews.map((view) => view.id).join() }

        function init() {
            tabs.width = 400
            tabs.badges = {}
            tabs.currentViewId = "a"
            spy.clear()
        }

        function test_allTabsFit() {
            tabs.width = 1000
            tryVerify(() => menuIds() === "")
            verify(!findChild(tabs, "sectionTabsMore").visible)
            verify(["a", "b", "c", "d", "e"].every(inView))
        }

        function test_lastTabsInTheMenu() {
            tryVerify(() => menuIds() === "c,d,e")
            verify(findChild(tabs, "sectionTabsMore").visible)
            verify(inView("a") && inView("b"))
            verify(!findChild(tabs, "sectionTab_c").visible)
        }

        function test_currentTabStaysInTheRow() {
            tabs.currentViewId = "e"
            tryVerify(() => menuIds() === "b,c,d")
            tryVerify(() => inView("a") && inView("e"))
        }

        function test_narrowerWindow() {
            tabs.width = 1000
            tabs.currentViewId = "e"
            tryVerify(() => menuIds() === "" && inView("e"))
            tabs.width = 400
            tryVerify(() => menuIds() === "b,c,d" && inView("e"))
        }

        function test_otherSection() {
            const views = tabs.views
            tabs.views = [{ id: "x", label: "One" }, { id: "y", label: "Two" }]
            tryVerify(() => menuIds() === "")
            tabs.views = views
            tryVerify(() => menuIds() === "c,d,e")
        }

        function test_badgeInTheMenu() {
            const dot = findChild(tabs, "sectionTabsMoreDot")
            tryVerify(() => menuIds() === "c,d,e")
            verify(!dot.visible)
            tabs.badges = { d: 3 }
            verify(dot.visible)
            compare(findChild(tabs, "sectionTabsMore").menu.itemAt(1).text, "Internal transfers (3)")
        }

        function test_menu() {
            const more = findChild(tabs, "sectionTabsMore")
            tryVerify(() => menuIds() === "c,d,e")
            mouseClick(more)
            tryVerify(() => more.menu.opened)
            compare(more.menu.count, 3)
            // A second click on the button closes the menu.
            mouseClick(more)
            tryVerify(() => !more.menu.visible)
            mouseClick(more)
            tryVerify(() => more.menu.opened)
            // The entry gets a click only when the menu is drawn.
            const entry = more.menu.itemAt(1)
            waitForRendering(entry)
            mouseClick(entry)
            tryCompare(spy, "count", 1)
            compare(spy.signalArguments[0][0], "d")
            tryVerify(() => !more.menu.visible)
        }

        // A right click opens the menu of a view that has one, and does not
        // open its page.
        function test_rightClick() {
            const views = tabs.views
            tabs.views = [{ id: "x", label: "One", outline: "#112233", hasMenu: true }, { id: "y", label: "Two" }]
            const one = findChild(tabs, "sectionTab_x")
            tryVerify(() => findChild(tabs, "sectionTab_y").x > one.x)
            compare(one.border.color, "#112233")
            compare(findChild(tabs, "sectionTab_y").border.width, 0)
            mouseClick(one, one.width / 2, one.height / 2, Qt.RightButton)
            mouseClick(findChild(tabs, "sectionTab_y"), 10, 10, Qt.RightButton)
            compare(menuSpy.count, 1)
            compare(menuSpy.signalArguments[0][0], "x")
            compare(spy.count, 0)
            tabs.views = views
        }

        function test_longNameIsCut() {
            verify(findChild(tabs, "sectionTab_b").width <= 248)
        }

        function test_click() {
            tryVerify(() => inView("b"))
            mouseClick(findChild(tabs, "sectionTab_b"))
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], "b")
        }
    }
}
