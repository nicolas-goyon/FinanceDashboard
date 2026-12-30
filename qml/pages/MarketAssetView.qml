pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Explore the markets → one asset ─────────────────────────────────────────
// The price history of an asset of the source (MarketAssetController): a
// range (this year, 1 month to "max"), the price or the change in % since the start of
// the range, the figures of the range, the table of the prices, a star to
// follow the asset, and links to its pages on the source. Shown by
// MarketExplorerPage in place of its list.
Item {
    id: view

    property string symbol: ""
    // The name of the row, shown until the source answers.
    property string initialName: ""

    signal closeRequested()

    MarketAssetController {
        id: asset
        name: view.initialName
        symbol: view.symbol
        onChanged: view.fill()
    }

    function fill() {
        earlierLine.fill(asset.comparedPoints(), "value")
        priceLine.clear()
        var t = asset.times()
        var v = asset.values()
        for (var i = 0; i < t.length; i++)
            priceLine.append(t[i], v[i])
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 14

            PageHeader {
                showBack: true
                title: asset.name.length > 0 ? asset.name : asset.symbol
                onBackClicked: view.closeRequested()

                PillButton {
                    text: asset.watched ? qsTr("★ Followed") : qsTr("☆ Follow")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: asset.toggleWatched()
                }
                PillButton {
                    text: qsTr("Open on %1 ↗").arg(asset.sourceName)
                    variant: "neutral"
                    fontSize: 14
                    onClicked: asset.openAssetPage()
                }
            }

            // Code · kind · market · currency
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: [asset.symbol, asset.kindLabel, asset.exchange, asset.currency]
                    .filter(function (part) { return part.length > 0 }).join("  ·  ")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            // The last price and the change over the range.
            RowLayout {
                visible: asset.hasData
                spacing: 14
                Text {
                    text: asset.priceText
                    font.pixelSize: 28
                    font.bold: true
                    color: Theme.text
                }
                Text {
                    Layout.alignment: Qt.AlignBottom
                    Layout.bottomMargin: 4
                    text: qsTr("%1 over the range").arg(asset.changeText)
                    font.pixelSize: 15
                    color: asset.changeTone > 0 ? Theme.green : (asset.changeTone < 0 ? Theme.red : Theme.text)
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: 14
                ChipGroup {
                    model: asset.ranges
                    valueRole: "key"
                    current: asset.range
                    onPicked: (value) => asset.range = value
                }
                CompareChip {
                    objectName: "compareChip"
                    text: asset.comparedText
                    checked: asset.compare
                    onToggled: asset.compare = !asset.compare
                }
                ChipGroup {
                    model: [
                        { value: false, label: qsTr("Price") },
                        { value: true, label: qsTr("Change %") }
                    ]
                    current: asset.showPercent
                    onPicked: (value) => asset.showPercent = value
                }
            }

            RowLayout {
                visible: asset.loading
                spacing: 10
                BusyIndicator { implicitWidth: 28; implicitHeight: 28; running: asset.loading }
                Text { text: qsTr("Reading %1…").arg(asset.sourceName); font.pixelSize: 14; color: Theme.overlay0 }
            }
            RowLayout {
                visible: asset.error.length > 0 && !asset.loading
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: asset.error
                    font.pixelSize: 14
                    color: Theme.red
                }
                GhostButton { text: qsTr("Try again"); fontSize: 14; implicitHeight: 28; onClicked: asset.reload() }
            }

            ChartCard {
                visible: asset.hasData
                Layout.fillWidth: true
                implicitHeight: 380
                title: asset.showPercent ? qsTr("Change since the start of the range (%)")
                                         : qsTr("Close price (%1)").arg(asset.currency)

                GraphsView {
                    anchors.fill: parent
                    theme: ChartTheme {}

                    axisX: DateTimeAxis {
                        gridVisible: false
                        subGridVisible: false
                        min: new Date(asset.minTimeMs)
                        max: new Date(asset.maxTimeMs)
                        labelFormat: "yyyy-MM-dd"
                        labelDelegate: Component { DateAxisLabel { displayFormat: asset.axisDateFormat } }
                    }
                    axisY: ValueAxis {
                        subGridVisible: false
                        lineVisible: false
                        min: asset.minValue
                        max: asset.maxValue
                        labelFormat: asset.showPercent ? "%.0f %%" : (asset.maxValue >= 100 ? "%.0f" : "%.2f")
                    }

                    // Filled by view.fill().
                    LineSeries {
                        id: priceLine
                        name: asset.showPercent ? qsTr("Change") : qsTr("Close")
                        color: Theme.blue
                        width: 2
                        pointDelegate: Component {
                            HoverPoint {
                                seriesName: asset.showPercent ? qsTr("Change") : qsTr("Close")
                                suffix: asset.showPercent ? " %" : (asset.currency.length > 0 ? " " + asset.currency : "")
                                decimals: 2
                                dateFormat: asset.tipDateFormat
                            }
                        }
                    }
                    ComparedLine {
                        id: earlierLine
                        label: asset.comparedText
                        suffix: asset.showPercent ? " %" : (asset.currency.length > 0 ? " " + asset.currency : "")
                        decimals: 2
                        dateFormat: asset.tipDateFormat
                    }
                }
            }

            KpiGrid {
                visible: asset.hasData
                Layout.fillWidth: true
                maxColumns: 3
                kpis: asset.stats
            }

            ChartCard {
                visible: asset.hasData
                Layout.fillWidth: true
                implicitHeight: historyColumn.implicitHeight + 50
                title: qsTr("History of the range")

                ColumnLayout {
                    id: historyColumn
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    spacing: 8

                    GhostButton {
                        text: qsTr("Full history on %1 ↗").arg(asset.sourceName)
                        fontSize: 13
                        onClicked: asset.openHistoryPage()
                    }
                    DataTable {
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        rows: asset.historyRows
                        columns: [
                            { title: qsTr("Date"), role: "dateText", width: 0 },
                            { title: qsTr("Close"), role: "closeText", width: 140, align: "right", bold: true },
                            { title: qsTr("Change"), role: "changeText", width: 100, align: "right", toneRole: "tone" }
                        ]
                        fillMinimum: 140
                        rowHeight: 30
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Data from %1, delayed and for information only. Not an advice to buy or sell.")
                    .arg(asset.sourceName)
                font.pixelSize: 12
                color: Theme.overlay0
            }

            Item { Layout.preferredHeight: 8 }
        }
    }
}
