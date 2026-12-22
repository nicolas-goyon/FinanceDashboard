pragma Singleton

import QtQuick

// ── ChartFill ────────────────────────────────────────────────────────────────
// The value of a point of a series that an AreaSeries fills.
//
// In Qt Graphs 6.10, an AreaSeries whose upper series has points at exactly 0
// (its base line) fills wrong: large triangles cross the chart, from the first
// point to the points at 0. A line sold out has a value of 0 for months
// (InvestmentAssetPage). A value of 0.001 instead of 0 draws right, and still
// shows as 0,00 € in the tooltips. tests/qml/tst_chartfill.qml checks it.
QtObject {
    readonly property real zeroValue: 0.001

    function areaValue(value) {
        return value === 0 ? zeroValue : value
    }
}
