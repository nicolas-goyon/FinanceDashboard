pragma Singleton

import QtQuick

// ── HistoryTotals ────────────────────────────────────────────────────────────
// The totals of each month of a list of dated rows, for a HistoryBarChart above
// the table of these rows.
//
//   HistoryTotals.compute([{ dateIso: "2026-12-03", first: 120.5, second: 0 }, …])
//   → { periods: ["2026-11-01", …], first: […], second: […], yearly: false }
//
// Oldest first. A month with no row between two others has a total of 0. Over
// `maxMonths` months, the totals are those of the years ("2026-01-01").
QtObject {
    readonly property int maxMonths: 36

    function compute(entries) {
        const dated = entries.filter(entry => /^\d{4}-\d{2}-\d{2}/.test(entry.dateIso))
        const result = { periods: [], first: [], second: [], yearly: false }
        if (dated.length === 0)
            return result

        // Months since year 0.
        const monthOf = entry => Number(entry.dateIso.substring(0, 4)) * 12 + Number(entry.dateIso.substring(5, 7)) - 1
        let from = monthOf(dated[0])
        let to = from
        for (const entry of dated) {
            from = Math.min(from, monthOf(entry))
            to = Math.max(to, monthOf(entry))
        }
        result.yearly = to - from + 1 > maxMonths
        const size = result.yearly ? 12 : 1
        const start = Math.floor(from / size)
        const count = Math.floor(to / size) - start + 1
        for (let i = 0; i < count; i++) {
            const month = (start + i) * size
            result.periods.push(String(Math.floor(month / 12)).padStart(4, "0") + "-"
                                + String(month % 12 + 1).padStart(2, "0") + "-01")
            result.first.push(0)
            result.second.push(0)
        }
        // The sums are in cents: no error of the binary fractions.
        for (const entry of dated) {
            const i = Math.floor(monthOf(entry) / size) - start
            result.first[i] += Math.round(Number(entry.first) * 100)
            result.second[i] += Math.round(Number(entry.second) * 100)
        }
        result.first = result.first.map(cents => cents / 100)
        result.second = result.second.map(cents => cents / 100)
        return result
    }

    // The names of the periods: "dec. 26" (or "2026") under the bars, and
    // "December 2026" with `full`.
    function names(totals, full) {
        return totals.periods.map(period => {
            const parts = period.split("-")
            return totals.yearly ? parts[0]
                : Qt.locale().toString(new Date(Number(parts[0]), Number(parts[1]) - 1, 1), full ? "MMMM yyyy" : "MMM yy")
        })
    }
}
