import QtQuick
import QtTest
import FinanceDashboard

// WaterfallChart: each bar floats from the level of the month before to its
// own level, in Qt 6.10 (a bar starts at the bottom of the plot area) and in Qt
// 6.11 (a bar starts at 0).
Item {
    width: 700
    height: 400

    WaterfallChart {
        id: chart
        anchors.fill: parent
        labels: ["a", "b", "c", "d"]
        values: [10, -30, 0, 5]
    }

    TestCase {
        name: "WaterfallChart"
        when: windowShown

        function init() {
            chart.compounded = false
            chart.labels = ["a", "b", "c", "d"]
            chart.values = [10, -30, 0, 5]
            chart.comparedValues = []
        }

        // The period before: a point in the middle of each bar, in the range of
        // the axis; no point with no comparison.
        function test_compared_line() {
            const line = findChild(chart, "waterfallGraph").seriesList.find(s => s.objectName === "waterfallComparedLine")
            compare(line.count, 0)
            chart.comparedValues = [20, 30, -5]
            compare(line.count, 3)
            compare(line.at(1).x, 1.5)
            compare(line.at(1).y, 50)
            verify(chart.range.max > 50)
            chart.comparedValues = []
            compare(line.count, 0)
        }

        function named(item, name, found) {
            for (const child of item.children) {
                if (child.objectName === name)
                    found.push(child)
                named(child, name, found)
            }
            return found
        }

        function bars(item, found) {
            return named(item, "waterfallBar", found)
        }

        // 5 years: some labels are hidden, and each label that shows is under
        // its own bar.
        function test_labels_are_under_their_bars() {
            const labels = []
            const values = []
            for (let i = 0; i < 60; i++) {
                labels.push("m" + i)
                values.push(i % 2 === 0 ? 3 : -2)
            }
            chart.labels = labels
            chart.values = values
            const graph = findChild(chart, "waterfallGraph")
            const shown = () => named(graph, "waterfallLabelText", []).filter(t => t.visible && t.text.length > 0)
            const barAt = index => bars(graph, []).find(b => b.barIndex === index && b.width > 0)
            verify(chart.labelStep > 1)
            tryVerify(() => shown().length === Math.ceil(60 / chart.labelStep) && barAt(59) !== undefined)
            for (const label of shown()) {
                const bar = barAt(Number(label.text.substring(1)))
                fuzzyCompare(label.mapToItem(graph, label.width / 2, 0).x,
                             bar.mapToItem(graph, bar.width / 2, 0).x, 2)
            }
        }

        function test_levels_add_up() {
            compare(chart.levels.map(l => l.from), [0, 10, -20, -20])
            compare(chart.levels.map(l => l.to), [10, -20, -20, -15])
        }

        function test_compounded_levels() {
            chart.compounded = true
            chart.values = [10, 10, -50]
            fuzzyCompare(chart.levels[1].to, 21, 1e-9)
            fuzzyCompare(chart.levels[2].to, -39.5, 1e-9)
        }

        function test_range_has_zero_and_all_levels() {
            verify(chart.range.min < -20)
            verify(chart.range.max > 10)
            chart.values = []
            verify(chart.range.min < chart.range.max)
        }

        function test_zero_line_follows_the_number_of_bars() {
            const line = findChild(chart, "waterfallGraph").seriesList.find(s => s.objectName === "waterfallZeroLine")
            compare(line.count, 2)
            compare(line.at(1).x, 4)
            chart.values = [1, 2, 3, 4, 5, 6]
            compare(line.count, 2)
            compare(line.at(1).x, 6)
        }

        function test_label_step() {
            compare(chart.computeLabelStep(100), 1)
            compare(chart.computeLabelStep(30), 2)
            compare(chart.computeLabelStep(10), 6)
            compare(chart.computeLabelStep(1), 60)
        }

        function test_bars_float_between_the_levels() {
            const graph = findChild(chart, "waterfallGraph")
            tryVerify(() => bars(graph, []).filter(b => b.barIndex >= 0 && b.width > 0).length === 4)
            const plot = graph.plotArea
            const toY = value => plot.y + plot.height * (chart.range.max - value) / (chart.range.max - chart.range.min)
            for (const bar of bars(graph, [])) {
                const body = findChild(bar, "waterfallBody")
                const level = chart.levels[bar.barIndex]
                const top = body.mapToItem(graph, 0, 0).y
                fuzzyCompare(top, toY(Math.max(level.from, level.to)), 1)
                fuzzyCompare(top + body.height, Math.max(top + 2, toY(Math.min(level.from, level.to))), 1)
            }
        }
    }
}
