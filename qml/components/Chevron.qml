import QtQuick

// ── Chevron ──────────────────────────────────────────────────────────────────
// A thin "v" arrow (v0.3.3 redesign), drawn on a Canvas so that it takes any
// colour of Theme: the arrow of a SelectBox and of a sidebar category. Turn
// it with `rotation` (-90: points right).
Canvas {
    id: root

    property color color: Theme.overlay0

    implicitWidth: 10
    implicitHeight: 6
    contextType: "2d"

    onColorChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.lineWidth = 1.6
        ctx.strokeStyle = root.color
        ctx.lineCap = "round"
        ctx.lineJoin = "round"
        ctx.beginPath()
        ctx.moveTo(1, 1)
        ctx.lineTo(width / 2, height - 1)
        ctx.lineTo(width - 1, 1)
        ctx.stroke()
    }
}
