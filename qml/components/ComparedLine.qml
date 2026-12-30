pragma ComponentBehavior: Bound

import QtQuick
import QtGraphs

// ── ComparedLine ─────────────────────────────────────────────────────────────
// The line of the period before, on the axis of the period shown: each point is
// at the place of the day it is compared with, and its tooltip gives the real
// day. CompareChip is its legend.
//
//   ComparedLine { id: earlier; label: controller.comparedText }
//   …
//   earlier.fill(controller.comparedPoints(), "value")
//
// points: [{ t, realT, <role> }]. An empty list hides the line.
LineSeries {
    id: root

    property string label: ""
    property string suffix: " €"
    property int decimals: 0
    property string dateFormat: "MMM yyyy"
    property var realTimes: []

    function fill(points, role) {
        root.clear()
        root.realTimes = points.map(point => point.realT)
        for (const point of points)
            root.append(point.t, point[role])
    }

    color: Theme.compared
    width: 1.5
    pointDelegate: Component {
        HoverPoint {
            seriesName: root.label
            suffix: root.suffix
            decimals: root.decimals
            dateFormat: root.dateFormat
            overrideTimes: root.realTimes
        }
    }
}
