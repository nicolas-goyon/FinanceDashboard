import QtQuick
import QtTest
import FinanceDashboard

// TableRow (v0.3.3): the background of a line of a table. Odd lines are on
// Theme.mantle, and the line under the cursor takes Theme.rowHover with an
// accent bar on its left edge.
Item {
    id: root
    width: 400
    height: 200

    Column {
        TableRow { id: first; width: 400; height: 36; rowIndex: 0 }
        TableRow { id: second; width: 400; height: 36; rowIndex: 1 }
        TableRow { id: ruled; width: 400; height: 36; rowIndex: 1; striped: false }
    }

    TestCase {
        name: "TableRow"
        when: windowShown

        function cleanup() {
            mouseMove(root, 399, 199)
            Theme.dark = true
        }

        function bar(row) {
            for (let i = 0; i < row.children.length; ++i)
                if (row.children[i].objectName === "rowHoverBar")
                    return row.children[i]
            return null
        }

        function test_stripes() {
            compare(first.color, Qt.color("transparent"))
            compare(second.color, Theme.mantle)
            compare(ruled.color, Qt.color("transparent"))
        }

        function test_hover_lights_the_line() {
            mouseMove(second, 50, 18)
            tryCompare(second, "hovered", true)
            compare(second.color, Theme.rowHover)
            verify(bar(second).visible)
            compare(first.hovered, false)
            verify(!bar(first).visible)
            mouseMove(root, 399, 199)
            tryCompare(second, "hovered", false)
            compare(second.color, Theme.mantle)
        }

        // The hover colour must differ from both backgrounds of a line.
        function test_hover_differs_from_the_stripes() {
            for (const dark of [true, false]) {
                Theme.dark = dark
                verify(Theme.rowHover !== Theme.mantle, "rowHover equals mantle, dark=" + dark)
                verify(Theme.rowHover !== Theme.base, "rowHover equals base, dark=" + dark)
            }
        }
    }
}
