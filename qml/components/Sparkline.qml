import QtQuick
import QtQuick.Shapes

// ── Sparkline ────────────────────────────────────────────────────────────────
// A small line of values with no axis: the price of a line over 12 months in
// the table of the positions (InvestmentsPage.qml), the balance of an account
// in its card (OverviewPage.qml). Drawn with
// QtQuick.Shapes (PathPolyline), as Icon: a chart of Qt Graphs in each row
// of a table would be heavy.
//
//   Sparkline { values: [512.4, 514.1, …]; color: Theme.green }
Item {
    id: root

    property var values: []
    property color color: Theme.green
    property real lineWidth: 1.5

    implicitWidth: 72
    implicitHeight: 24

    // The points of the line in the box, with lineWidth of room on each side.
    readonly property var points: {
        const v = root.values || []
        if (v.length < 2 || root.width <= 0 || root.height <= 0)
            return []
        let min = v[0]
        let max = v[0]
        for (let i = 1; i < v.length; i++) {
            min = Math.min(min, v[i])
            max = Math.max(max, v[i])
        }
        const pad = root.lineWidth
        const h = root.height - 2 * pad
        const range = max - min
        const out = []
        for (let j = 0; j < v.length; j++) {
            const x = pad + (root.width - 2 * pad) * j / (v.length - 1)
            // A flat line in the middle.
            const y = range > 0 ? pad + h * (1 - (v[j] - min) / range) : root.height / 2
            out.push(Qt.point(x, y))
        }
        return out
    }

    Shape {
        anchors.fill: parent
        visible: root.points.length > 1
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: root.color
            strokeWidth: root.lineWidth
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathPolyline { path: root.points }
        }
    }
}
