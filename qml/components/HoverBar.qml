import QtQuick
import QtQuick.Controls

// barDelegate for BarSeries — replaces the default bar rectangle and adds a
// tooltip on hover. Dynamic properties injected by Qt Graphs (documented
// names): barColor, barBorderColor, barBorderWidth, barValue, barLabel, barIndex.

Rectangle {
    id: bar

    // Injected by the series
    property color  barColor
    property color  barBorderColor
    property real   barBorderWidth
    property real   barValue
    property string barLabel
    property int    barIndex: -1

    // Configured per chart
    property string suffix: " €"
    property int    decimals: 0
    // One bar set of signed values (a gain or a loss each month): the bar is
    // green above zero and red below (v0.3.3). Two sets, one of gains and one
    // of losses, put two bars side by side each month, one of them empty.
    property bool   colorBySign: false
    // The name of each category, for the title of the tooltip (a long period
    // shows only some labels on its axis). Empty: the label of the bar set.
    property var    titles: []
    readonly property string title: bar.barIndex >= 0 && bar.barIndex < bar.titles.length ? bar.titles[bar.barIndex] : ""

    readonly property color fillColor: colorBySign ? (barValue < 0 ? Theme.red : Theme.green) : barColor

    // v0.3.3 redesign: rounded bars, as in the finance apps.
    radius: Math.min(4, width / 2)
    color: hh.hovered ? Qt.lighter(fillColor, 1.2) : fillColor
    // The fill colour, not barBorderColor: without a borderColors list on the
    // series, that is the outline colour of the theme on every bar (#71).
    border.color: bar.color
    border.width: barBorderWidth

    HoverHandler { id: hh }

    // A ToolTip is a Popup: it is drawn in the overlay of the window. A plain
    // child Rectangle was drawn under the bars created after this one (each
    // bar is a sibling, and the renderer resets their z), and the plot area
    // clipped it at the top (#59).
    ToolTip {
        visible: hh.hovered && bar.barValue !== 0
        x: (bar.width - width) / 2
        y: -height - 4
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
            spacing: 1

            Text {
                visible: text.length > 0
                text: [bar.title, bar.barLabel].filter(part => part.length > 0).join(" · ")
                font.pixelSize: 13
                font.bold: true
                color: bar.fillColor
            }
            Text {
                text: bar.barValue.toLocaleString(Qt.locale("fr-FR"), 'f', bar.decimals)
                      + bar.suffix
                font.pixelSize: 15
                font.bold: true
                color: Theme.text
            }
        }
    }
}
