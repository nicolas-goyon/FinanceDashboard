import QtQuick
import QtTest
import FinanceDashboard

// DateField: the calendar button opens a month calendar on the month of the
// date in the field (or on the current month), a click on a day writes it as
// "yyyy-MM-dd" and closes the calendar, and the calendar stays inside the
// window when the field is near its bottom.
Item {
    id: root
    width: 600
    height: 500

    DateField {
        id: dateField
        x: 20
        y: 20
        width: 400
        label: "Date"
        labelWidth: 90
    }

    // Near the bottom of the window: the calendar does not fit under it.
    DateField {
        id: lowField
        x: 20
        y: root.height - 50
        width: 400
        label: "Date"
        labelWidth: 90
    }

    TestCase {
        name: "DateField"
        when: windowShown

        function cleanup() {
            dateField.picker.close()
            lowField.picker.close()
            tryVerify(() => !dateField.picker.visible && !lowField.picker.visible, 2000)
        }

        // The MonthGrid under `item`: the first item with `month`, `year` and `title`.
        function findGrid(item) {
            for (const child of item.children) {
                if (child.title !== undefined && child.year !== undefined && child.month !== undefined)
                    return child
                const found = findGrid(child)
                if (found)
                    return found
            }
            return null
        }

        // The visible delegate of `grid` for this day of its own month.
        function findDay(grid, day) {
            const cells = grid.contentItem.children
            for (const cell of cells) {
                if (cell.day === day && cell.month === grid.month)
                    return cell
            }
            return null
        }

        function openPicker(field) {
            field.picker.open()
            tryVerify(() => field.picker.opened, 2000, "the calendar did not open")
        }

        function test_opensOnTheMonthOfTheField() {
            dateField.text = "2024-02-10"
            openPicker(dateField)
            const grid = findGrid(dateField.picker.contentItem)
            verify(grid)
            compare(grid.year, 2024)
            compare(grid.month, 1)
        }

        function test_opensOnTheCurrentMonthWithoutADate() {
            dateField.text = "not a date"
            openPicker(dateField)
            const grid = findGrid(dateField.picker.contentItem)
            const today = new Date()
            compare(grid.year, today.getFullYear())
            compare(grid.month, today.getMonth())
        }

        function test_aClickOnADayWritesItAndCloses() {
            dateField.text = "2024-02-10"
            openPicker(dateField)
            const grid = findGrid(dateField.picker.contentItem)
            const cell = findDay(grid, 29)
            verify(cell, "no cell for 29 February 2024")
            // The Grid places its cells at the next polish.
            tryVerify(() => cell.y > 0, 2000, "the cells were not placed")
            mouseClick(cell)
            compare(dateField.text, "2024-02-29")
            tryVerify(() => !dateField.picker.visible, 2000, "the calendar did not close")
        }

        function test_theCalendarStaysInsideTheWindow() {
            openPicker(lowField)
            const bg = lowField.picker.background
            const bottom = bg.mapToItem(root, 0, bg.height).y
            verify(bottom <= root.height, "the calendar goes out of the window: " + bottom)
        }

        function test_isoOf() {
            compare(dateField.isoOf(2026, 0, 5), "2026-01-05")
            compare(dateField.isoOf(2026, 11, 31), "2026-12-31")
        }
    }
}
