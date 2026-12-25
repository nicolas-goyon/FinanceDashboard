import QtQuick
import QtTest
import FinanceDashboard

// HistoryTotals: the totals of each month of dated rows. HistoryBarChart: a bar
// above 0 goes up from 0 and a bar below 0 goes down, and a second series with
// no value takes no place.
Item {
    id: root
    width: 700
    height: 320

    Component {
        id: chartComponent
        HistoryBarChart {
            anchors.fill: parent
            labels: ["2024", "2025", "2026"]
            firstLabel: "Savings"
            firstValues: [100, -50, 25]
            secondLabel: "Gains"
            secondValues: [40, 80, -20]
        }
    }

    TestCase {
        name: "HistoryBarChart"
        when: windowShown

        function bars(chart) {
            const found = []
            const visit = item => {
                if (item.objectName === "historyBar" && item.visible)
                    found.push(item)
                for (const child of item.children)
                    visit(child)
            }
            visit(chart)
            return found
        }

        function test_months() {
            const totals = HistoryTotals.compute([
                { dateIso: "2026-02-10", first: 0.1, second: 0 },
                { dateIso: "2026-02-28", first: 0.2, second: 5 },
                { dateIso: "2025-12-01", first: 10, second: 0 },
                { dateIso: "", first: 99, second: 99 }
            ])
            compare(totals.yearly, false)
            compare(totals.periods, ["2025-12-01", "2026-01-01", "2026-02-01"])
            compare(totals.first, [10, 0, 0.3])
            compare(totals.second, [0, 0, 5])
        }

        function test_longHistoryIsYearly() {
            const totals = HistoryTotals.compute([
                { dateIso: "2026-02-10", first: 1, second: 0 },
                { dateIso: "2026-12-10", first: 2, second: 0 },
                { dateIso: "2022-05-01", first: 4, second: 3 }
            ])
            compare(totals.yearly, true)
            compare(HistoryTotals.names(totals, false), ["2022", "2023", "2024", "2025", "2026"])
            compare(totals.first, [4, 0, 0, 0, 3])
            compare(totals.second, [3, 0, 0, 0, 0])
        }

        function test_noRow() {
            compare(HistoryTotals.compute([]).periods.length, 0)
        }

        function test_step_data() {
            return [
                { min: 0, max: 41000, step: 10000 },
                { min: -8, max: 27, step: 10 },
                { min: 0, max: 1, step: 0.2 }
            ]
        }
        function test_step(data) {
            const chart = createTemporaryObject(chartComponent, root)
            fuzzyCompare(chart.computeStep({ min: data.min, max: data.max }), data.step, 1e-9)
        }

        function test_barsStartAtZero() {
            const chart = createTemporaryObject(chartComponent, root)
            tryVerify(() => bars(chart).length === 6)
            wait(200)
            const graph = findChild(chart, "historyGraph")
            const pixels = graph.plotArea.height / (chart.range.max - chart.range.min)
            const zero = chart.range.max * pixels
            for (const bar of bars(chart)) {
                const body = findChild(bar, "historyBarBody")
                const top = body.mapToItem(bar.parent, 0, 0).y
                if (bar.barValue > 0)
                    fuzzyCompare(top + body.height, zero, 1)
                else
                    fuzzyCompare(top, zero, 1)
                fuzzyCompare(body.height, Math.abs(bar.barValue) * pixels, 1)
            }
        }

        // The cursor on the column of a bar, also above it: the two values.
        function test_tooltip() {
            const chart = createTemporaryObject(chartComponent, root)
            tryVerify(() => bars(chart).length === 6)
            wait(200)
            const graph = findChild(chart, "historyGraph")
            const place = graph.mapToItem(root, graph.plotArea.x, graph.plotArea.y)
            // The first bar of 2025 (-50), near the top of the plot area.
            mouseMove(root, place.x + graph.plotArea.width * 0.42, place.y + 5)
            tryVerify(() => bars(chart).some(bar => findChild(bar, "historyToolTip").visible))
            const bar = bars(chart).find(bar => findChild(bar, "historyToolTip").visible)
            compare(bar.barIndex, 1)
        }

        function test_secondSeriesWithNoValue() {
            const chart = createTemporaryObject(chartComponent, root, { secondValues: [0, 0, 0] })
            tryVerify(() => bars(chart).length === 3)
            verify(!chart.empty)
            chart.secondValues = [0, 5, 0]
            tryVerify(() => bars(chart).length === 6)
            chart.firstValues = [0, 0, 0]
            chart.secondValues = [0, 0, 0]
            verify(chart.empty)
        }
    }
}
