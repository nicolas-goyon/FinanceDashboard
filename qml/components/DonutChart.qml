pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtGraphs

// ── DonutChart ───────────────────────────────────────────────────────────────
// A donut with its legend (v0.3.3, light chart style). It replaces the pies
// with a label and an arm on each slice, which overlapped when the slices
// were thin.
//
// - A thin ring, with a gap of the card colour between the slices.
// - The centre of the ring shows the total, or the selected slice (name,
//   value, share).
// - The legend lists the largest slices (colour, name, share), from the
//   largest; the others are summed on one "Others (N)" row.
// - A click on a slice or on a legend row selects it (the slice moves out a
//   little); a second click clears the selection.
//
//   DonutChart {
//       id: allocation
//       suffix: " €"
//   }
//   …
//   allocation.setSlices([{ label: "Food", value: 420, color: "#a6e3a1" }, …])
//
// An item without `color` takes a colour of `palette`. The colours go through
// Theme.adapt(), and the chart builds its slices again when the theme
// changes (a slice colour is a value, not a binding).
Item {
    id: root

    // Appended to the values (" €").
    property string suffix: " €"
    property int decimals: 0
    // The caption under the total, in the centre of the ring.
    property string totalCaption: qsTr("Total")
    // Rows of the legend before the "Others (N)" row.
    property int maxLegendRows: 6
    // Colours of the items without a colour, in this order: Catppuccin Mocha
    // colours, shown through Theme.adapt() as the data colours are.
    property var palette: ["#89b4fa", "#cba6f7", "#fab387", "#a6e3a1", "#f9e2af", "#94e2d5",
                           "#f5c2e7", "#74c7ec", "#eba0ac", "#b4befe", "#f38ba8", "#f2cdcd"]

    // Emitted when a slice is selected (null: no slice is selected).
    signal sliceSelected(var slice)

    readonly property alias series: pie
    readonly property real total: pie.sum
    property var selectedSlice: null

    // The last items of setSlices(), to build the slices again.
    property var _items: []
    // [{ label, value, color, slice }], largest first.
    property var _rows: []

    function format(value) {
        return Number(value).toLocaleString(Qt.locale("fr-FR"), 'f', root.decimals) + root.suffix
    }

    function percentText(share) {
        return Number(share * 100).toLocaleString(Qt.locale(), 'f', 1) + " %"
    }
    function percent(slice) {
        return root.percentText(slice.percentage)
    }

    function setSlices(items) {
        root._items = items
        root._build()
    }

    function _build() {
        root.select(null)
        pie.clear()
        const rows = []
        let paletteIndex = 0
        for (let i = 0; i < root._items.length; i++) {
            const item = root._items[i]
            if (!(item.value > 0))
                continue
            const slice = pie.append(item.label, item.value)
            slice.color = Theme.adapt(item.color ? item.color
                                                 : root.palette[paletteIndex++ % root.palette.length])
            // The gap between the slices. Not "transparent": Qt Graphs replaces
            // a colour with alpha 0 by the theme colour (#71).
            slice.borderColor = Theme.base
            slice.borderWidth = 2
            slice.labelVisible = false
            slice.explodeDistanceFactor = 0.06
            rows.push({ label: item.label, value: item.value, color: slice.color, slice: slice })
        }
        rows.sort(function (a, b) { return b.value - a.value })
        root._rows = rows
    }

    // Selects a slice, or clears the selection (null, or the selected slice).
    function select(slice) {
        if (root.selectedSlice !== null)
            root.selectedSlice.exploded = false
        root.selectedSlice = (slice === root.selectedSlice) ? null : slice
        if (root.selectedSlice !== null)
            root.selectedSlice.exploded = true
        root.sliceSelected(root.selectedSlice)
    }

    Connections {
        target: Theme
        function onDarkChanged() { root._build() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 12

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            GraphsView {
                id: view
                anchors.fill: parent
                theme: ChartTheme {}

                PieSeries {
                    id: pie
                    // Without it the renderer emits no clicked signal (default false).
                    selectable: true
                    pieSize: 0.9
                    holeSize: 0.64
                    onClicked: (slice) => root.select(slice)
                }
            }

            // The centre of the ring.
            Column {
                anchors.centerIn: parent
                // The inner diameter of the ring (pieSize × holeSize of the
                // smaller side), less a margin.
                width: Math.min(view.width, view.height) * pie.pieSize * pie.holeSize - 16
                visible: pie.count > 0 && width > 40
                spacing: 2

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: root.selectedSlice !== null ? root.selectedSlice.label : root.totalCaption
                    font.pixelSize: 12
                    color: Theme.overlay0
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 9
                    text: root.format(root.selectedSlice !== null ? root.selectedSlice.value : root.total)
                    font.pixelSize: 18
                    font.bold: true
                    color: Theme.text
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    visible: root.selectedSlice !== null
                    text: root.selectedSlice !== null ? root.percent(root.selectedSlice) : ""
                    font.pixelSize: 12
                    color: Theme.overlay0
                }
            }
        }

        // The legend.
        // Beside the ring, at most 45 % of the width. A card narrower than
        // 300 px shows the ring alone (the centre still shows a clicked slice).
        Column {
            id: legend
            visible: root.width >= 300
            Layout.preferredWidth: Math.min(240, root.width * 0.45)
            Layout.maximumWidth: Math.min(240, root.width * 0.45)
            Layout.alignment: Qt.AlignVCenter
            spacing: 2

            // The rows that fit in the height, the "Others (N)" row included.
            readonly property int fit: Math.max(1, Math.floor((root.height + spacing) / (26 + spacing)) - 1)
            readonly property int rowsMax: Math.min(root.maxLegendRows, fit)
            readonly property int shown: root._rows.length > rowsMax + 1 ? rowsMax : root._rows.length

            Repeater {
                model: legend.shown

                delegate: Rectangle {
                    id: row
                    property bool selectableText: true // see TextSelectionLayer
                    required property int index
                    readonly property var entry: root._rows[index]
                    readonly property bool selected: root.selectedSlice !== null
                                                     && entry.slice === root.selectedSlice

                    width: legend.width
                    height: 26
                    radius: 4
                    color: selected || rowHover.hovered ? Theme.surfaceHover : "transparent"

                    HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.select(row.entry.slice) }

                    Rectangle {
                        id: swatch
                        anchors { left: parent.left; leftMargin: 6; verticalCenter: parent.verticalCenter }
                        width: 10
                        height: 10
                        radius: 5
                        color: row.entry.color
                    }
                    Text {
                        anchors {
                            left: swatch.right; leftMargin: 8
                            right: share.left; rightMargin: 8
                            verticalCenter: parent.verticalCenter
                        }
                        elide: Text.ElideRight
                        text: row.entry.label
                        font.pixelSize: 13
                        font.bold: row.selected
                        color: Theme.text
                    }
                    Text {
                        id: share
                        anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                        text: root.percent(row.entry.slice)
                        font.pixelSize: 13
                        color: Theme.overlay0
                    }
                }
            }

            // The rows that the legend does not list, summed.
            Item {
                visible: root._rows.length > legend.shown
                width: legend.width
                height: 26

                readonly property real rest: {
                    let sum = 0
                    for (let i = legend.shown; i < root._rows.length; i++)
                        sum += root._rows[i].value
                    return sum
                }

                Text {
                    anchors { left: parent.left; leftMargin: 24; right: restShare.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    elide: Text.ElideRight
                    text: qsTr("Others (%1)").arg(root._rows.length - legend.shown)
                    font.pixelSize: 13
                    color: Theme.overlay0
                }
                Text {
                    id: restShare
                    anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    text: root.total > 0 ? root.percentText(parent.rest / root.total) : ""
                    font.pixelSize: 13
                    color: Theme.overlay0
                }
            }
        }
    }
}
