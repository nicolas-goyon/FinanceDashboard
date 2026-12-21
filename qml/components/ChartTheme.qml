import QtQuick
import QtGraphs

// ── ChartTheme ───────────────────────────────────────────────────────────────
// The GraphsTheme of every chart of the app (v0.3.3, light chart style):
// no plot-area background (the chart sits on its card), thin grid lines in
// the border colour, axis labels in the secondary text colour.
//
//   GraphsView {
//       theme: ChartTheme {}
//       axisX: DateTimeAxis { gridVisible: false; subGridVisible: false; … }
//       axisY: ValueAxis { subGridVisible: false; lineVisible: false; … }
//   }
//
// The grid of each axis is turned on or off on the axis (AbstractAxis
// gridVisible / subGridVisible / lineVisible): a line chart keeps only the
// horizontal lines of its value axis.
//
// A change of colorScheme (dark <-> light) puts the grid and axis colours of
// the scheme back: in Qt Graphs 6.10 a colour that was set on `grid`,
// `axisX` or `axisY` did not stay. So apply() sets them again after each
// change of the scheme, and the chart pages set no GraphsLine colour.
//
// Do not give a GraphsLine colour "transparent": Qt Graphs replaces a colour
// with alpha 0 by the colour of the theme (ARCHITECTURE.MD § Charts).
GraphsTheme {
    id: chartTheme

    // The text colour of the axis labels, and of the labels of pie slices.
    property color textColor: Theme.overlay0
    // The grid lines: the border colour of the cards.
    readonly property color gridColor: Theme.surface0
    // The axis line under a bar or date axis: the base line of the chart.
    readonly property color axisColor: Theme.surface0

    function apply() {
        chartTheme.grid.mainColor = chartTheme.gridColor
        chartTheme.grid.subColor = chartTheme.gridColor
        chartTheme.axisX.mainColor = chartTheme.axisColor
        chartTheme.axisX.subColor = chartTheme.axisColor
        chartTheme.axisX.labelTextColor = chartTheme.textColor
        chartTheme.axisY.mainColor = chartTheme.axisColor
        chartTheme.axisY.subColor = chartTheme.axisColor
        chartTheme.axisY.labelTextColor = chartTheme.textColor
        chartTheme.labelTextColor = chartTheme.textColor
    }

    colorScheme: Theme.dark ? GraphsTheme.ColorScheme.Dark : GraphsTheme.ColorScheme.Light

    backgroundVisible: false
    plotAreaBackgroundVisible: false
    gridVisible: true
    grid.mainWidth: 1
    grid.subWidth: 1
    axisX.mainWidth: 1
    axisY.mainWidth: 1
    labelBackgroundVisible: false
    labelBorderVisible: false
    labelFont.pixelSize: 12
    axisXLabelFont.pixelSize: 12
    axisYLabelFont.pixelSize: 12

    onColorSchemeChanged: apply()
    onTextColorChanged: apply()
    onGridColorChanged: apply()
    onAxisColorChanged: apply()
    Component.onCompleted: apply()
}
