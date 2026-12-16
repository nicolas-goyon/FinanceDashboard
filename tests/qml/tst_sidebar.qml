import QtQuick
import QtTest
import FinanceDashboard

// Sidebar (#241): one category is open at a time, so the list of the app fits
// in the default window (1280 x 780) and its last entries stay visible. A
// small window shows a scroll bar. Before, each visited category stayed open,
// and "Updates" and "Settings" went below the bottom edge of the window.
// A long label wraps to a second line instead of being cut (v0.3.3).
Item {
    id: root
    width: 264
    height: 780

    // The shape of the list of Main.qml: 5, 4, 4, 3, 3, 4, 2, 0, 0, 0 actions,
    // and a section label on the 7th category.
    function makeCategories() {
        const counts = [5, 4, 4, 3, 3, 4, 2, 0, 0, 0]
        let list = []
        for (let c = 0; c < counts.length; ++c) {
            let actions = []
            for (let a = 0; a < counts[c]; ++a)
                actions.push({ id: "cat" + c + "action" + a, label: "Action " + a })
            let category = { id: "cat" + c, label: "Category " + c, actions: actions }
            if (c === 6)
                category.sectionLabel = "ADMIN"
            list.push(category)
        }
        return list
    }

    Sidebar {
        id: sidebar
        anchors.fill: parent
        categories: root.makeCategories()
        currentViewId: "cat0"
        onCategorySelected: (categoryId) => sidebar.currentViewId = categoryId
    }

    // A narrow sidebar with long labels, out of the way of the main one.
    Sidebar {
        id: narrow
        x: root.width + 20
        width: 200
        height: 300
        categories: [{ id: "long", label: "Gestion de la base de données",
                       actions: [{ id: "longAction", label: "Types et catégories de compte" }] }]
        currentViewId: "long"
    }

    SignalSpy { id: selectedSpy; target: sidebar; signalName: "categorySelected" }
    SignalSpy { id: actionSpy; target: sidebar; signalName: "actionTriggered" }

    TestCase {
        name: "Sidebar"
        when: windowShown

        function category(index) {
            const item = findChild(sidebar, "sidebarCategory_cat" + index)
            verify(item !== null)
            return item
        }

        function openCount() {
            let count = 0
            for (let c = 0; c < sidebar.categories.length; ++c)
                if (category(c).expanded)
                    ++count
            return count
        }

        function init() {
            root.height = 780
            sidebar.currentViewId = "cat0"
            sidebar.expandedCategoryId = "cat0"
            selectedSpy.clear()
            actionSpy.clear()
        }

        function test_currentCategoryIsOpenAtStart() {
            verify(category(0).expanded)
            compare(openCount(), 1)
        }

        // The failure of #241: after three pages the list was 862 px high.
        function test_listFitsInDefaultWindowAfterEachPage() {
            const flick = findChild(sidebar, "sidebarFlickable")
            const bar = findChild(sidebar, "sidebarScrollBar")
            for (let c = 0; c < sidebar.categories.length; ++c) {
                sidebar.currentViewId = "cat" + c
                compare(sidebar.expandedCategoryId, "cat" + c)
                compare(openCount(), 1)
                // The height changes in 120 ms (SidebarCategory).
                tryVerify(() => category(c).height === 40 + 30 * sidebar.categories[c].actions.length)
                tryVerify(() => flick.contentHeight <= flick.height,
                          1000, "the list is higher than the window after category " + c)
                verify(!bar.visible)
            }
        }

        function test_actionOpensItsCategory() {
            sidebar.currentViewId = "cat5action2"
            compare(sidebar.expandedCategoryId, "cat5")
            verify(category(5).current)
            verify(!category(0).expanded)
        }

        function test_viewOutsideTheListKeepsTheOpenCategory() {
            sidebar.currentViewId = "cat2"
            sidebar.currentViewId = "notInTheList"
            compare(sidebar.expandedCategoryId, "cat2")
        }

        function test_clickOnNameSelectsTheCategory() {
            const item = category(1)
            mouseClick(item, 40, 20)
            compare(selectedSpy.count, 1)
            compare(selectedSpy.signalArguments[0][0], "cat1")
            compare(sidebar.currentViewId, "cat1")
            compare(openCount(), 1)
            verify(item.expanded)
        }

        function test_arrowOpensAndClosesWithoutChangeOfView() {
            const item = category(2)
            mouseClick(item, item.width - 18, 20)
            verify(item.expanded)
            verify(!category(0).expanded)
            compare(sidebar.currentViewId, "cat0")
            compare(selectedSpy.count, 0)

            mouseClick(item, item.width - 18, 20)
            compare(openCount(), 0)
            compare(sidebar.currentViewId, "cat0")
        }

        function test_clickOnActionEmitsItsId() {
            const item = category(0)
            tryVerify(() => item.height === 40 + 30 * 5)
            mouseClick(item, 60, 40 + 30 + 15)
            compare(actionSpy.count, 1)
            compare(actionSpy.signalArguments[0][0], "cat0action1")
        }

        function test_smallWindowShowsScrollBar() {
            const flick = findChild(sidebar, "sidebarFlickable")
            const bar = findChild(sidebar, "sidebarScrollBar")
            verify(!bar.visible)
            const fullWidth = category(0).width
            compare(fullWidth, sidebar.width)

            root.height = 400
            tryVerify(() => bar.visible)
            verify(flick.contentHeight > flick.height)
            // The bar has its own strip: the rows do not go under it.
            compare(category(0).width, sidebar.width - bar.width)

            // The last entry is reachable.
            flick.contentY = flick.contentHeight - flick.height
            const last = category(9)
            const bottom = last.mapToItem(sidebar, 0, last.height).y
            verify(bottom <= sidebar.height)
        }

        // "Gestion de la base de données" was cut at the right edge.
        function test_longLabelsWrapInsteadOfBeingCut() {
            const header = findChild(narrow, "sidebarCategoryText")
            const action = findChild(narrow, "sidebarActionText")
            verify(header !== null && action !== null)
            tryVerify(() => header.lineCount === 2, 1000, "the category label is on one line")
            verify(!header.truncated)
            verify(action.lineCount === 2)
            verify(!action.truncated)
            const item = findChild(narrow, "sidebarCategory_long")
            // The rows grow with their text.
            tryVerify(() => item.height > 40 + 30)
            verify(header.width <= item.width)
        }
    }
}
