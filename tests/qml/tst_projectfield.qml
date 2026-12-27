import QtQuick
import QtTest
import FinanceDashboard

// The fields of a project: ProjectField gives its text once, when it is ready, and
// then shows the value of the page. MonthField gives the month that was chosen.
Item {
    width: 500
    height: 300

    Column {
        spacing: 10
        ProjectField {
            id: field
            property string kept: "10"
            width: 200
            value: field.kept
            onCommitted: (text) => {
                if (text !== "wrong")
                    field.kept = text
            }
        }
        ProjectField { id: other; width: 200; value: "x" }
        MonthField {
            id: date
            width: 260
            optional: true
            firstYear: 2026
            yearCount: 5
        }
    }

    SignalSpy { id: committed; target: field; signalName: "committed" }
    SignalSpy { id: picked; target: date; signalName: "picked" }

    TestCase {
        name: "ProjectField"
        when: windowShown

        function init() {
            other.forceActiveFocus()
            field.kept = "10"
            committed.clear()
            date.year = 0
            date.month = 1
        }

        function write(text) {
            field.forceActiveFocus()
            field.selectAll()
            for (const letter of text)
                keyClick(letter)
        }

        function test_enterGivesTheTextOnce() {
            write("25")
            compare(committed.count, 0)
            keyClick(Qt.Key_Return)
            compare(field.kept, "25")
            other.forceActiveFocus()
            compare(committed.count, 1)
        }

        function test_anotherFieldGivesTheText() {
            write("30")
            other.forceActiveFocus()
            compare(field.kept, "30")
            compare(committed.count, 1)
        }

        function test_aRefusedTextDoesNotStay() {
            write("wrong")
            keyClick(Qt.Key_Return)
            compare(field.text, "10")
        }

        function test_escapeGivesTheTextAndLeavesTheField() {
            write("30")
            keyClick(Qt.Key_Escape)
            verify(!field.activeFocus)
            compare(field.kept, "30")
            compare(field.text, "30")
            compare(committed.count, 1)
            // With no new text, it only leaves the field.
            field.forceActiveFocus()
            keyClick(Qt.Key_Escape)
            verify(!field.activeFocus)
            compare(committed.count, 1)
        }

        function test_aNewValueDoesNotReplaceATextBeingWritten() {
            write("3")
            field.kept = "99"
            compare(field.text, "3")
        }

        function test_monthFieldShowsAndGivesTheDate() {
            const months = findChild(date, "monthFieldMonth")
            const years = findChild(date, "monthFieldYear")
            verify(!months.visible)
            compare(years.currentIndex, 0)
            date.year = 2028
            date.month = 12
            verify(months.visible)
            compare(months.currentIndex, 11)
            compare(years.currentText, "2028")
            // A date outside the range is in the list too.
            date.year = 2040
            compare(years.currentText, "2040")
            picked.clear()
            years.activated(1)
            compare(picked.count, 1)
            compare(picked.signalArguments[0][0], 2026)
            compare(picked.signalArguments[0][1], 12)
        }
    }
}
