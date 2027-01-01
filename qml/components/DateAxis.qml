pragma ComponentBehavior: Bound

import QtQuick
import QtGraphs

// ── DateAxis ─────────────────────────────────────────────────────────────────
// The time axis of a chart, from `fromMs` to `toMs`: days ("31 Dec") for a short
// period, months ("Dec 26") for a long one. It has never more parts than days or
// months: at the start of a year, an automatic axis writes one day ten times.
//
//   axisX: DateAxis { fromMs: controller.minTimeMs; toMs: controller.maxTimeMs }
//
// DateTimeAxis.tickInterval is the number of parts of the axis (Qt Graphs docs:
// "the amount of major ticks"). tests/qml/tst_dateaxis.qml checks the labels.
DateTimeAxis {
    id: axis

    property double fromMs: 0
    property double toMs: 1
    // One point a month: the axis shows months, also for a short period.
    property bool monthly: false
    property int maxParts: 8

    readonly property int dayCount: Math.round((axis.toMs - axis.fromMs) / 86400000)
    readonly property bool showsDays: !axis.monthly && axis.dayCount <= 100
    readonly property string displayFormat: axis.showsDays ? "d MMM" : "MMM yy"

    gridVisible: false
    subGridVisible: false
    min: new Date(axis.fromMs)
    max: new Date(axis.toMs)
    // 31 days or more between two labels: they are never in the same month.
    tickInterval: Math.max(1, Math.min(axis.maxParts, axis.showsDays ? axis.dayCount : Math.floor(axis.dayCount / 31)))
    labelFormat: "yyyy-MM-dd HH:mm"
    labelDelegate: Component { DateAxisLabel { displayFormat: axis.displayFormat } }
}
