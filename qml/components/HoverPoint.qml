import QtQuick
import QtQuick.Controls

// pointDelegate for LineSeries — small marker dot + tooltip on hover.
// Dynamic properties injected by Qt Graphs (declared with the documented
// names): pointColor, pointValueX, pointValueY, pointIndex (6.9+).
//
// Note: € renders fine in QML Text (the axis-label "?" problem is specific
// to the axis label pipeline), so tooltips keep the symbol.

Item {
    id: root

    // Injected by the series
    property color pointColor
    property real  pointValueX
    property real  pointValueY
    property int   pointIndex: -1

    // Configured per chart
    property string seriesName: ""
    property string suffix: " €"
    property int    decimals: 0
    // pointValueX is a time in ms since the epoch.
    // Format of the date line (Qt date format). Monthly data shows the month;
    // a chart of daily data sets a format with the day (#73).
    property string dateFormat: "MMM yyyy"
    // For stacked charts: the layer's own values (tooltip shows these
    // instead of the cumulative boundary y)
    property var    overrideValues: null
    // The real time of each point, for a line that shows another period
    // (ComparedLine): the date of the tooltip.
    property var    overrideTimes: null
    // The dot shows only under the cursor (v0.3.3, light chart style): a dot
    // on each month made the lines heavy. Set it to true where a series can
    // have a single point (a line of one point is not drawn).
    property bool   markerVisible: false

    readonly property real displayValue:
        overrideValues !== null && pointIndex >= 0 && pointIndex < overrideValues.length
            ? overrideValues[pointIndex]
            : pointValueY

    readonly property real displayTime:
        overrideTimes !== null && pointIndex >= 0 && pointIndex < overrideTimes.length
            ? overrideTimes[pointIndex]
            : pointValueX

    // Hit-box is deliberately bigger than the visible dot (below) — a 26x26
    // target was reported hard to actually land the cursor on for hover
    // (product feedback on AccountHistoryPage.qml's balance chart); the
    // HoverHandler below reacts anywhere in this larger Item, not just over
    // the visible marker itself.
    width: 34
    height: 34

    // Marker dot: under the cursor, or always when markerVisible is set.
    Rectangle {
        anchors.centerIn: parent
        visible: hh.hovered || root.markerVisible
        width: hh.hovered ? 11 : 7
        height: width
        radius: width / 2
        color: root.pointColor
        border.color: Theme.base
        border.width: 2
    }

    HoverHandler { id: hh }

    // A ToolTip is a Popup: it is drawn in the overlay of the window. A child
    // Rectangle was drawn under the markers of the points and series created
    // after this one: each point delegate is a sibling, and the renderer sets
    // their z on each update (PointRenderer, setZ(series->zValue())), so a z
    // on the delegate does not stay (#74, as #59 for the bars). The popup
    // stays inside the window, so it is not cut at the edges of the chart.
    ToolTip {
        id: tooltip
        visible: hh.hovered
        x: (root.width - width) / 2
        y: -height - 2
        padding: 0
        topPadding: 5
        bottomPadding: 5
        leftPadding: 8
        rightPadding: 8

        background: Rectangle {
            radius: Theme.radiusControl
            color: Theme.elevatedBg
            border.color: Theme.surface0
        }

        contentItem: Column {
            id: tipCol
            spacing: 1

            Text {
                visible: root.seriesName.length > 0
                text: root.seriesName
                font.pixelSize: 13
                font.bold: true
                color: root.pointColor
            }
            Text {
                // The default locale: the month names of the language of the app.
                text: Qt.locale().toString(new Date(root.displayTime), root.dateFormat)
                font.pixelSize: 13
                color: Theme.overlay0
            }
            Text {
                text: root.displayValue.toLocaleString(Qt.locale("fr-FR"), 'f', root.decimals)
                      + root.suffix
                font.pixelSize: 15
                font.bold: true
                color: Theme.text
            }
        }
    }
}
