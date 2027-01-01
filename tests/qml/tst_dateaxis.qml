import QtQuick
import QtTest
import QtGraphs
import FinanceDashboard

// DateAxis: no day and no month twice on the axis of a short period, and the
// local day on each label. Qt Graphs writes the labels in UTC: the test runs in
// Paris (tests/CMakeLists.txt), where midnight is still the day before in UTC.
Item {
    id: root
    width: 900
    height: 200

    GraphsView {
        id: view
        anchors.fill: parent
        axisX: DateAxis { id: axis }
        axisY: ValueAxis { min: 0; max: 1 }
        LineSeries { XYPoint { x: 0; y: 0 } XYPoint { x: 1; y: 1 } }
    }

    TestCase {
        name: "DateAxis"
        when: windowShown

        // The labels drawn, from left to right.
        function labels() {
            const found = []
            const visit = (item) => {
                if (item.visible && item.displayFormat !== undefined && item.children.length > 0 && item.text.length > 0)
                    found.push({ x: item.mapToItem(root, 0, 0).x, text: item.children[0].text })
                for (const child of item.children)
                    visit(child)
            }
            visit(view)
            return found.sort((a, b) => a.x - b.x).map((label) => label.text)
        }
        function test_labels_data() {
            const day = (y, m, d) => new Date(y, m - 1, d).getTime()
            return [
                { tag: "1 January, this year", from: day(2026, 12, 31), to: day(2027, 1, 1), monthly: false, count: 2,
                  first: "31 Dec", last: "1 Jan" },
                { tag: "a week", from: day(2026, 12, 25), to: day(2027, 1, 1), monthly: false, count: 8,
                  first: "25 Dec", last: "1 Jan" },
                { tag: "1 January, by month", from: day(2026, 12, 1), to: day(2027, 1, 1), monthly: true, count: 2,
                  first: "Dec 26", last: "Jan 27" },
                { tag: "over the change of the clocks", from: day(2026, 3, 1), to: day(2026, 7, 1), monthly: false, count: 4,
                  first: "Mar 26", last: "Jul 26" },
                { tag: "a year", from: day(2026, 1, 1), to: day(2027, 1, 1), monthly: false, count: 9,
                  first: "Jan 26", last: "Jan 27" }
            ]
        }
        function test_labels(data) {
            axis.fromMs = data.from
            axis.toMs = data.to
            axis.monthly = data.monthly
            tryVerify(() => labels().length === data.count && labels()[0] === data.first, 2000,
                      "the labels are " + labels().join(", "))
            const shown = labels()
            compare(shown[shown.length - 1], data.last)
            compare(new Set(shown).size, shown.length)
        }
        function test_wholeStep() {
            compare(ChartFill.wholeStep(0, 3.5), 1)
            compare(ChartFill.wholeStep(-5, 6), 2)
            compare(ChartFill.wholeStep(0, 5000), 0)
        }
    }
}
