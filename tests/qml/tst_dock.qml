import QtQuick
import QtTest
import FinanceDashboard

// Dock, DockMenu and SectionTabs (Orbite, v0.3.3): the navigation of the app. The dock
// shows its labels when they fit, and only its icons in a narrow window; a
// click on an entry or a tab names the section or the page to open. A section
// with groups has a menu of its pages, in columns.
Item {
    id: root
    width: 1280
    height: 400

    readonly property var sections: [
        { id: "overview", label: "Home", icon: "home" },
        { id: "savings", label: "Savings", icon: "savings" },
        { id: "investments", label: "Investments", icon: "invest" },
        { id: "projects", label: "Projects", icon: "projects" },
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
        currentSectionId: "savings"
    }

    SectionTabs {
        id: tabs
        y: 160
        width: 600
        height: 36
        views: [{ id: "investments", label: "Portfolio" }, { id: "assetAllocation", label: "Asset Allocation" }]
        currentViewId: "investments"
    }

    // The menu of a section, above a dock at the bottom.
    Dock {
        id: menuDock
        y: 340
        width: implicitWidth
        height: implicitHeight
        availableWidth: 1256
        sections: [{ id: "home", label: "Home", icon: "home" },
                   { id: "invest", label: "Investments", icon: "invest", groups: menu.groups }]
        badges: ({ invest: 4 })
        onSectionSelected: (id) => { if (id === "invest") menu.open() }
        DockMenu {
            id: menu
            groups: [{ id: "direct", label: "Direct access" }, { id: "perf", label: "Performance" }]
            views: [{ id: "all", label: "Overview", group: "direct" },
                    { id: "update", label: "Update", group: "direct" },
                    { id: "month", label: "Monthly", group: "perf" }]
            currentViewId: "all"
            badges: ({ update: 4 })
            roomWidth: 1240
            roomHeight: 320
        }
    }
    SignalSpy { id: menuSpy; target: menu; signalName: "viewSelected" }
    SignalSpy { id: menuDockSpy; target: menuDock; signalName: "sectionSelected" }

    SignalSpy { id: sectionSpy; target: wide; signalName: "sectionSelected" }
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

        // The label of the current entry is bold, so wider: the dock keeps the room
        // for it, and its width is the same on every section.
        function test_the_current_entry_stays_inside_the_dock() {
            const width = wide.width
            for (const section of root.sections) {
                wide.currentSectionId = section.id
                // The layout moves the entries at the next frame.
                wait(50)
                compare(wide.width, width, section.id)
                const last = shownEntry(wide, "admin")
                const right = last.mapToItem(wide, last.width, 0).x
                verify(right <= wide.width - 5, section.id + ": the last entry ends at " + right + " of " + wide.width)
            }
            wide.currentSectionId = "overview"
        }

        function test_click_on_an_entry() {
            const entry = findChild(wide, "dockEntry_savings")
            verify(entry !== null)
            mouseClick(entry)
            compare(sectionSpy.count, 1)
            compare(sectionSpy.signalArguments[0][0], "savings")
        }

        function test_click_on_a_tab() {
            const tab = findChild(tabs, "sectionTab_assetAllocation")
            verify(tab !== null)
            mouseClick(tab)
            compare(tabSpy.count, 1)
            compare(tabSpy.signalArguments[0][0], "assetAllocation")
        }

        // The dock also has hidden copies of its entries, which measure it.
        function shownEntry(dock, id) {
            const find = (item) => {
                for (const child of item.children) {
                    if (!child.visible)
                        continue
                    const found = child.objectName === "dockEntry_" + id ? child : find(child)
                    if (found)
                        return found
                }
                return null
            }
            return find(dock)
        }
        function cleanup() {
            menu.close()
            closed()
        }

        function openMenu(width) {
            menu.roomWidth = width
            mouseClick(shownEntry(menuDock, "invest"))
            tryVerify(() => menu.opened, 2000)
        }
        function entry(id) { return findChild(menu.contentItem, "dockMenu_" + id) }
        function closed() { tryVerify(() => !menu.visible, 2000) }

        function test_menu_in_columns_above_the_dock() {
            openMenu(1240)
            const all = entry("all").mapToItem(root, 0, 0)
            const month = entry("month").mapToItem(root, 0, 0)
            compare(all.y, month.y)
            verify(month.x > all.x)
            verify(menu.y + menu.height < 0, "the menu covers the dock")
            verify(entry("all").current && !entry("month").current)
            compare(findChild(entry("update"), "dockMenuBadge").count, 4)
            menuSpy.clear()
            mouseClick(entry("month"))
            compare(menuSpy.count, 1)
            compare(menuSpy.signalArguments[0][0], "month")
            closed()
        }

        function test_menu_in_one_column_in_a_narrow_window() {
            openMenu(400)
            verify(menu.width <= 400)
            // The layout moves the column at the next frame.
            tryVerify(() => entry("all").mapToItem(root, 0, 0).x === entry("month").mapToItem(root, 0, 0).x, 2000)
            verify(entry("month").mapToItem(root, 0, 0).y > entry("all").mapToItem(root, 0, 0).y)
        }

        // The second click on the entry closes the menu and does not open it again.
        function test_second_click_closes_the_menu() {
            openMenu(1240)
            menuDockSpy.clear()
            mouseClick(shownEntry(menuDock, "invest"))
            closed()
            wait(100)
            verify(!menu.visible)
            compare(menuDockSpy.count, 0)
        }

        function test_badge_on_the_entry() {
            const badge = findChild(shownEntry(menuDock, "invest"), "dockBadge")
            verify(badge.visible)
            compare(badge.count, 4)
            verify(!findChild(shownEntry(menuDock, "home"), "dockBadge").visible)
        }
    }
}
