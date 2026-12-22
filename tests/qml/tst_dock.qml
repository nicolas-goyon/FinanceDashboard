import QtQuick
import QtTest
import FinanceDashboard

// Dock and SectionTabs (Orbite, v0.3.3): the navigation of the app. The dock
// shows its labels when they fit, and only its icons in a narrow window; a
// click on an entry or a tab names the section or the page to open.
Item {
    id: root
    width: 1280
    height: 400

    readonly property var sections: [
        { id: "overview", label: "Home", icon: "home" },
        { id: "cashflow", label: "Cash Flow", icon: "flow" },
        { id: "savings", label: "Savings", icon: "savings" },
        { id: "investments", label: "Investments", icon: "invest" },
        { id: "projects", label: "Projects", icon: "projects" },
        { id: "transactions", label: "Transactions", icon: "list" },
        { id: "accounts", label: "Accounts", icon: "wallet" },
        { id: "admin", label: "Settings", icon: "settings" }
    ]

    Dock {
        id: wide
        y: 10
        width: implicitWidth
        height: implicitHeight
        availableWidth: 1256
        sections: root.sections
        currentSectionId: "overview"
    }

    Dock {
        id: narrow
        y: 80
        width: implicitWidth
        height: implicitHeight
        availableWidth: 400
        sections: root.sections
        currentSectionId: "cashflow"
    }

    SectionTabs {
        id: tabs
        y: 160
        width: 600
        height: 36
        views: [{ id: "investments", label: "Portfolio" }, { id: "assetAllocation", label: "Asset Allocation" }]
        currentViewId: "investments"
    }

    SignalSpy { id: sectionSpy; target: wide; signalName: "sectionSelected" }
    SignalSpy { id: addSpy; target: wide; signalName: "addClicked" }
    SignalSpy { id: tabSpy; target: tabs; signalName: "viewSelected" }

    TestCase {
        name: "Dock"
        when: windowShown

        function test_labels_when_they_fit() {
            compare(wide.compact, false)
            verify(wide.width <= wide.availableWidth)
        }

        function test_icons_only_in_a_narrow_window() {
            compare(narrow.compact, true)
            verify(narrow.width <= narrow.availableWidth, "the compact dock fits in 400 px: " + narrow.width)
        }

        function test_click_on_an_entry() {
            const entry = findChild(wide, "dockEntry_savings")
            verify(entry !== null)
            mouseClick(entry)
            compare(sectionSpy.count, 1)
            compare(sectionSpy.signalArguments[0][0], "savings")
        }

        function test_click_on_plus() {
            const add = findChild(wide, "dockAdd")
            verify(add !== null)
            mouseClick(add)
            compare(addSpy.count, 1)
        }

        function test_click_on_a_tab() {
            const tab = findChild(tabs, "sectionTab_assetAllocation")
            verify(tab !== null)
            mouseClick(tab)
            compare(tabSpy.count, 1)
            compare(tabSpy.signalArguments[0][0], "assetAllocation")
        }
    }
}
