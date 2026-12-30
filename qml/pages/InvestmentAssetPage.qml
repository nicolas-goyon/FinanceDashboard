pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── The page of one line of an investment account ────────────────────────────
// Opened from the My positions tab (a click on a line) and from the History
// tab (the name of an asset). It shows the value of the line, its gains, the
// cost of a unit and its return a year; a chart of the value of the line
// against the money invested, or of the price of a unit against the cost of a
// unit held, with its buys and sells, or of the price alone over the whole
// period (a toggle; AssetPriceController); its share of the account, of
// its category and of the portfolio; the change of its price; its operations
// (to change or remove); a summary. Its prices open in a dialog ("Price
// history"). Read by
// AssetDetailController. The changes go through InvestmentsController, set to
// the account of the line: buy, sell, link, rename, removal.
Item {
    id: page

    // The line to show (investment_assets.id).
    property int assetId: -1
    // Back to the page that opened this one.
    signal backRequested()
    // "Import the history" opens the History tab.
    signal historyRequested()

    AssetDetailController {
        id: detail
        assetId: page.assetId
        onChanged: page.fillChart()
    }

    // The price of a unit alone, for the "Price only" mode of the chart.
    AssetPriceController {
        id: priceOnly
        assetId: page.assetId
        months: detail.months
        compare: detail.compare
        active: page.visible && page.priceOnlyMode
        onChanged: if (page.chartMode === "priceOnly") page.fillChart()
    }

    // For the changes: the account of the line, and the line in it.
    InvestmentsController {
        id: invest
        onChanged: {
            // A change of a line: read it again, and the prices of new dates.
            if (!page.loadingHistory) {
                detail.reload()
                priceOnly.refresh()
                if (page.visible)
                    onlineHistory.refresh()
            }
        }
    }
    readonly property int assetIndex: invest.currentAccountId === detail.accountId ? invest.indexOfAsset(page.assetId) : -1
    property bool loadingHistory: false
    property string message: ""

    OnlineHistoryController {
        id: onlineHistory
        onUpdated: {
            page.loadingHistory = true
            invest.reload()
            detail.reload()
            page.loadingHistory = false
        }
    }

    function selectAccount() {
        const index = invest.indexOfAccount(detail.accountId)
        if (index >= 0 && index !== invest.currentIndex)
            invest.currentIndex = index
    }

    // What the chart shows: "value" (the value of the line and the money
    // invested), "price" (the price of a unit and the cost of a unit held) or
    // "priceOnly" (the price of a unit, with nothing of what the user holds).
    property string chartMode: "value"
    onChartModeChanged: page.fillChart()
    readonly property bool priceOnlyMode: page.chartMode === "priceOnly"
    // The name of the period before. The chip stays when its line is hidden: its
    // name then comes from the period of the line.
    readonly property string comparedText: page.priceOnlyMode && priceOnly.comparedText.length > 0
        ? priceOnly.comparedText : detail.comparedText
    // The axis and the tool tips show a price of a unit.
    readonly property bool priceMode: page.chartMode === "price" || page.priceOnlyMode

    function fillChart() {
        page.selectAccount()
        // From chartMode, not from the properties of the page: they can still
        // have their old value when onChartModeChanged calls this function.
        const priceOnlyMode = page.chartMode === "priceOnly"
        const priceMode = page.chartMode === "price"
        valueLine.clear()
        investedLine.clear()
        buyPoints.clear()
        sellPoints.clear()
        if (priceOnlyMode) {
            for (const p of priceOnly.points)
                valueLine.append(p.t, p.price)
            earlierLine.fill(priceOnly.comparedPoints, "price")
            return
        }
        earlierLine.fill(detail.comparedPoints().filter(p => !priceMode || p.price > 0), priceMode ? "price" : "value")
        const t = detail.timestamps()
        const v = priceMode ? detail.unitPrices() : detail.values()
        const inv = priceMode ? detail.averageCosts() : detail.investedValues()
        for (let i = 0; i < t.length; ++i) {
            // The price mode leaves out the days with no price, and the cost
            // of a unit when no unit is held.
            if (!priceMode || v[i] > 0)
                valueLine.append(t[i], ChartFill.areaValue(v[i]))
            if (!priceMode || inv[i] > 0)
                investedLine.append(t[i], inv[i])
        }
        page.buyRows = detail.trades.filter(function (r) { return !r.sell })
        page.sellRows = detail.trades.filter(function (r) { return r.sell })
        // A marker on the value of the line after the trade, or on the price of the trade.
        for (const r of page.buyRows)
            buyPoints.append(r.t, priceMode ? r.price : r.value)
        for (const r of page.sellRows)
            sellPoints.append(r.t, priceMode ? r.price : r.value)
    }
    property var buyRows: []
    property var sellRows: []

    Component.onCompleted: {
        page.fillChart()
        onlineHistory.refresh()
    }
    onVisibleChanged: {
        if (visible) {
            page.message = ""
            invest.reload()
            detail.reload()
            onlineHistory.refresh()
        }
    }

    // A marker of a buy (green) or a sell (red) on the chart, with its units.
    // The prices of the line, from the newest: behind a button of the
    // side column, as they are not of use every day.
    FormDialog {
        id: pricesDialog
        objectName: "linePricesDialog"
        preferredWidth: 520
        dialogTitle: qsTr("Price history (%1)").arg(detail.prices.length)
        saveText: qsTr("Close")
        cancelVisible: false
        onSaveClicked: pricesDialog.close()

        ColumnLayout {
            id: pricesCol
            Layout.fillWidth: true
            spacing: 0

            Text {
                visible: detail.prices.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("No price yet: link the line, or type a price on the Update page.")
                font.pixelSize: 13
                color: Theme.overlay0
            }
            RowLayout {
                visible: detail.prices.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                Layout.bottomMargin: 4
                spacing: 8
                Text { Layout.preferredWidth: 82; text: qsTr("Date"); font.pixelSize: 12; color: Theme.overlay0 }
                Text { Layout.preferredWidth: 80; text: qsTr("Source"); font.pixelSize: 12; color: Theme.overlay0 }
                Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: qsTr("Price"); font.pixelSize: 12; color: Theme.overlay0 }
                Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: qsTr("Value"); font.pixelSize: 12; color: Theme.overlay0 }
            }
            Repeater {
                model: detail.prices
                delegate: TableRow {
                    id: priceRow
                    required property var modelData
                    required property int index
                    rowIndex: index
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    RowLayout {
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        spacing: 8
                        Text { Layout.preferredWidth: 82; text: priceRow.modelData.dateText; font.pixelSize: 13; color: Theme.text }
                        Text {
                            Layout.preferredWidth: 80
                            text: priceRow.modelData.online ? qsTr("online") : qsTr("by hand")
                            font.pixelSize: 12
                            color: priceRow.modelData.online ? Theme.blue : Theme.peach
                        }
                        Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: priceRow.modelData.priceText; font.pixelSize: 13; color: Theme.text }
                        Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: priceRow.modelData.valueText; font.pixelSize: 13; color: Theme.subtext0 }
                    }
                }
            }
        }
    }

    Component { id: moneyAxisLabel; MoneyAxisLabel {} }
    // The labels of the axis of the unit price: two decimals in the locale of the app.
    Component {
        id: priceAxisLabel
        Item {
            property string text
            implicitWidth: priceLabel.implicitWidth
            implicitHeight: priceLabel.implicitHeight
            Text {
                id: priceLabel
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: {
                    const value = Number(parent.text)
                    return isNaN(value) ? parent.text : value.toLocaleString(Qt.locale(), 'f', 2)
                }
                font.pixelSize: 12
                color: Theme.overlay0
            }
        }
    }

    component TradeMarker: Item {
        id: marker
        property color pointColor
        property real pointValueX
        property real pointValueY
        property int pointIndex: -1
        property bool sell: false
        readonly property var row: {
            const rows = marker.sell ? page.sellRows : page.buyRows
            return marker.pointIndex >= 0 && marker.pointIndex < rows.length ? rows[marker.pointIndex] : null
        }
        width: 22
        height: 22
        Rectangle {
            anchors.centerIn: parent
            width: markerHover.hovered ? 13 : 10
            height: width
            rotation: 45
            color: marker.sell ? Theme.red : Theme.green
            border.color: Theme.base
            border.width: 1.5
        }
        HoverHandler { id: markerHover }
        ToolTip.visible: markerHover.hovered && marker.row !== null
        ToolTip.text: marker.row === null ? ""
            : (marker.sell ? qsTr("Sell of %1 units") : qsTr("Buy of %1 units")).arg(marker.row.unitsText)
              + " · " + Qt.locale().toString(new Date(marker.pointValueX), "d MMM yyyy")
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 16
            width: scroll.availableWidth - 40
            spacing: 18

            PageHeader {
                showBack: true
                onBackClicked: page.backRequested()
                title: detail.exists ? detail.name : qsTr("Line not found")

                PillButton {
                    objectName: "sellLine"
                    visible: detail.exists && page.assetIndex >= 0
                    height: 36
                    text: qsTr("Sell")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: tradeDialog.openFor(true)
                }
                PillButton {
                    objectName: "buyLine"
                    visible: detail.exists && page.assetIndex >= 0
                    height: 36
                    text: qsTr("＋ Buy")
                    fontSize: 14
                    onClicked: tradeDialog.openFor(false)
                }
            }

            Text {
                visible: detail.exists
                Layout.fillWidth: true
                Layout.topMargin: -10
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: {
                    const parts = [qsTr("in %1").arg(detail.accountName)]
                    if (detail.category.length > 0)
                        parts.push(detail.category)
                    parts.push(detail.marketSymbol.length > 0
                        ? qsTr("linked to %1 (%2)").arg(detail.marketSymbol).arg(detail.marketName)
                        : qsTr("not linked: prices typed by hand"))
                    return parts.join(" · ")
                }
                font.pixelSize: 13
                color: Theme.overlay0
            }

            EmptyState {
                visible: !detail.exists
                Layout.fillWidth: true
                message: qsTr("This line is not in your investment accounts any more.")
            }

            Text {
                visible: page.message.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: page.message
                font.pixelSize: 13
                color: Theme.red
            }
            Repeater {
                model: onlineHistory.warnings
                delegate: Text {
                    required property string modelData
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: "⚠ " + modelData
                    font.pixelSize: 13
                    color: Theme.yellow
                }
            }

            KpiGrid {
                visible: detail.exists
                objectName: "lineKpis"
                Layout.fillWidth: true
                maxColumns: 5
                kpis: detail.kpis
            }

            GridLayout {
                id: body
                visible: detail.exists
                Layout.fillWidth: true
                columns: width > 1100 ? 2 : 1
                columnSpacing: 24
                rowSpacing: 20

                // ── Main column ───────────────────────────────────────────
                // The widths in pixels: a side column of 340 px when there are two.
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: body.columns > 1 ? body.width - 340 - body.columnSpacing : body.width
                    Layout.alignment: Qt.AlignTop
                    spacing: 20

                    ChartCard {
                        objectName: "lineChart"
                        Layout.fillWidth: true
                        implicitHeight: 380
                        title: page.priceOnlyMode ? qsTr("Price of a unit (%1)").arg(detail.currencySymbol)
                             : page.priceMode ? qsTr("Price of a unit and cost of a unit held (%1)").arg(detail.currencySymbol)
                                              : qsTr("Value of the line and money invested (%1)").arg(detail.currencySymbol)

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 6

                            Flow {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 14
                                ChipGroup {
                                    objectName: "linePeriodChips"
                                    model: [
                                        { value: -1, label: qsTr("This year") },
                                        { value: -2, label: qsTr("This month") },
                                        { value: 6, label: qsTr("6 M") },
                                        { value: 12, label: qsTr("1 Y") },
                                        { value: 24, label: qsTr("2 Y") },
                                        { value: 0, label: qsTr("Since the first buy") }
                                    ]
                                    current: detail.months
                                    onPicked: (value) => detail.months = value
                                }
                                CompareChip {
                                    objectName: "compareChip"
                                    text: page.comparedText
                                    checked: detail.compare
                                    onToggled: detail.compare = !detail.compare
                                }
                                // The value of the line, or the price of a unit.
                                ChipGroup {
                                    objectName: "lineChartMode"
                                    model: [
                                        { value: "value", label: qsTr("Value") },
                                        { value: "price", label: qsTr("Unit price") },
                                        { value: "priceOnly", label: qsTr("Price only") }
                                    ]
                                    current: page.chartMode
                                    onPicked: (value) => page.chartMode = value
                                }
                                Row {
                                    height: 30
                                    spacing: 14
                                    Row {
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: 6
                                        Rectangle { width: 10; height: 10; radius: 2; anchors.verticalCenter: parent.verticalCenter; color: Theme.blue }
                                        Text { text: page.priceMode ? qsTr("Price of a unit") : qsTr("Value"); font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                    Text {
                                        objectName: "linePriceChange"
                                        visible: page.priceOnlyMode && priceOnly.changeText.length > 0
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: qsTr("%1 over the period").arg(priceOnly.changeText)
                                            + (priceOnly.comparedChangeText.length > 0 ? " · " + priceOnly.comparedChangeText : "")
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: priceOnly.changeTone > 0 ? Theme.green : priceOnly.changeTone < 0 ? Theme.red : Theme.overlay0
                                    }
                                    Row {
                                        visible: !page.priceOnlyMode
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: 6
                                        Rectangle { width: 14; height: 2; anchors.verticalCenter: parent.verticalCenter; color: Theme.overlay0 }
                                        Text { text: page.priceMode ? qsTr("Cost of a unit held") : qsTr("Money invested"); font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                    Row {
                                        visible: !page.priceOnlyMode
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: 6
                                        Rectangle { width: 8; height: 8; rotation: 45; anchors.verticalCenter: parent.verticalCenter; color: Theme.green }
                                        Text { text: qsTr("buy"); font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                    Row {
                                        visible: !page.priceOnlyMode
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: 6
                                        Rectangle { width: 8; height: 8; rotation: 45; anchors.verticalCenter: parent.verticalCenter; color: Theme.red }
                                        Text { text: qsTr("sell"); font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                }
                            }

                            // Why the prices are not those of the source.
                            Text {
                                objectName: "linePriceNote"
                                visible: page.priceOnlyMode && text.length > 0
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                                text: priceOnly.running ? qsTr("Reading the online prices…") : priceOnly.note
                                font.pixelSize: 12
                                color: Theme.overlay0
                            }

                            GraphsView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                theme: ChartTheme {}

                                axisX: DateTimeAxis {
                                    gridVisible: false
                                    subGridVisible: false
                                    min: new Date(page.priceOnlyMode ? priceOnly.minTimeMs : detail.minTimeMs)
                                    max: new Date(page.priceOnlyMode ? priceOnly.maxTimeMs : detail.maxTimeMs)
                                    labelFormat: "yyyy-MM-dd"
                                    labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
                                }
                                axisY: ValueAxis {
                                    subGridVisible: false
                                    lineVisible: false
                                    min: page.priceOnlyMode ? priceOnly.priceMin : page.priceMode ? detail.priceMin : 0
                                    max: page.priceOnlyMode ? priceOnly.priceMax : page.priceMode ? detail.priceMax : detail.valueMax
                                    // A price can be under 10: two decimals.
                                    labelFormat: page.priceMode ? "%.2f" : "%.0f"
                                    labelDelegate: page.priceMode ? priceAxisLabel : moneyAxisLabel
                                }

                                AreaSeries {
                                    visible: !page.priceMode
                                    color: Qt.rgba(Theme.blue.r, Theme.blue.g, Theme.blue.b, 0.12)
                                    borderWidth: 0
                                    upperSeries: valueLine
                                }
                                LineSeries {
                                    id: valueLine
                                    color: Theme.blue
                                    width: 2
                                    pointDelegate: Component {
                                        HoverPoint {
                                            seriesName: page.priceMode ? qsTr("Price of a unit") : qsTr("Value")
                                            suffix: " " + detail.currencySymbol
                                            decimals: page.priceMode ? 2 : 0
                                            dateFormat: "d MMM yyyy"
                                        }
                                    }
                                }
                                LineSeries {
                                    id: investedLine
                                    color: Theme.overlay0
                                    width: 1.5
                                    pointDelegate: Component {
                                        HoverPoint {
                                            seriesName: page.priceMode ? qsTr("Cost of a unit held") : qsTr("Money invested")
                                            suffix: " " + detail.currencySymbol
                                            decimals: page.priceMode ? 2 : 0
                                            dateFormat: "d MMM yyyy"
                                        }
                                    }
                                }
                                ComparedLine {
                                    id: earlierLine
                                    label: page.comparedText
                                    suffix: " " + detail.currencySymbol
                                    decimals: page.priceMode ? 2 : 0
                                    dateFormat: "d MMM yyyy"
                                }
                                ScatterSeries {
                                    id: buyPoints
                                    color: "transparent"
                                    pointDelegate: Component { TradeMarker {} }
                                }
                                ScatterSeries {
                                    id: sellPoints
                                    color: "transparent"
                                    pointDelegate: Component { TradeMarker { sell: true } }
                                }
                            }
                        }
                    }

                    // ── Operations ────────────────────────────────────────
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 1
                        rowSpacing: 20

                        ChartCard {
                            objectName: "lineOperations"
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignTop
                            implicitHeight: operationsCol.implicitHeight + 50
                            title: qsTr("Operations (%1)").arg(detail.operations.length)

                            ColumnLayout {
                                id: operationsCol
                                anchors.fill: parent
                                spacing: 0

                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 8
                                    Layout.rightMargin: 8
                                    Layout.bottomMargin: 4
                                    spacing: 8
                                    Text { Layout.preferredWidth: 82; text: qsTr("Date"); font.pixelSize: 12; color: Theme.overlay0 }
                                    Text { Layout.preferredWidth: 52; text: qsTr("Type"); font.pixelSize: 12; color: Theme.overlay0 }
                                    Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: qsTr("Units"); font.pixelSize: 12; color: Theme.overlay0 }
                                    Text { Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight; text: qsTr("Amount"); font.pixelSize: 12; color: Theme.overlay0 }
                                    Item { Layout.preferredWidth: 56 }
                                }
                                Repeater {
                                    model: detail.operations
                                    delegate: TableRow {
                                        id: opRow
                                        required property var modelData
                                        required property int index
                                        rowIndex: index
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 40
                                        RowLayout {
                                            anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                                            spacing: 8
                                            Text { Layout.preferredWidth: 82; text: opRow.modelData.dateText; font.pixelSize: 13; color: Theme.text }
                                            Rectangle {
                                                Layout.preferredWidth: 52
                                                Layout.preferredHeight: 20
                                                radius: 10
                                                color: Qt.rgba(opRow.modelData.kind === "sell" ? Theme.red.r : Theme.green.r,
                                                               opRow.modelData.kind === "sell" ? Theme.red.g : Theme.green.g,
                                                               opRow.modelData.kind === "sell" ? Theme.red.b : Theme.green.b, 0.16)
                                                Text {
                                                    anchors.centerIn: parent
                                                    text: opRow.modelData.kindText
                                                    font.pixelSize: 11
                                                    color: opRow.modelData.kind === "sell" ? Theme.red : Theme.green
                                                }
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                horizontalAlignment: Text.AlignRight
                                                elide: Text.ElideLeft
                                                text: qsTr("%1 × %2").arg(opRow.modelData.unitsText).arg(opRow.modelData.priceText)
                                                font.pixelSize: 13
                                                color: Theme.subtext0
                                            }
                                            Text { Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight; text: opRow.modelData.amountText; font.pixelSize: 13; font.bold: true; color: Theme.text }
                                            Row {
                                                Layout.preferredWidth: 56
                                                spacing: 0
                                                // The actions show on the line under the cursor.
                                                opacity: opRow.hovered ? 1 : 0
                                                GhostButton {
                                                    objectName: "editLineOperation"
                                                    text: "✎"
                                                    horizontalPadding: 6
                                                    onClicked: editDialog.openFor(opRow.modelData, detail.name)
                                                }
                                                GhostButton {
                                                    objectName: "removeLineOperation"
                                                    text: "✕"
                                                    variant: "danger"
                                                    horizontalPadding: 6
                                                    onClicked: removeOperationDialog.openFor(opRow.modelData)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                    }
                }

                // ── Side column ───────────────────────────────────────────
                ColumnLayout {
                    Layout.fillWidth: body.columns === 1
                    Layout.preferredWidth: body.columns > 1 ? 340 : body.width
                    Layout.alignment: Qt.AlignTop
                    spacing: 20

                    // The online price, or how to get one.
                    Rectangle {
                        objectName: "lineLink"
                        Layout.fillWidth: true
                        implicitHeight: linkCol.implicitHeight + 28
                        radius: 10
                        color: detail.marketSymbol.length > 0 ? Theme.mantle : "transparent"
                        border.color: detail.stalePrice ? Theme.yellow : Theme.surface0

                        ColumnLayout {
                            id: linkCol
                            anchors { fill: parent; margins: 14 }
                            spacing: 6
                            Text {
                                text: detail.marketSymbol.length > 0 ? qsTr("ONLINE PRICE") : qsTr("PRICE TYPED BY HAND")
                                font.pixelSize: 11
                                font.bold: true
                                font.letterSpacing: 0.8
                                color: Theme.overlay0
                            }
                            Text {
                                visible: detail.marketSymbol.length > 0
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                text: detail.marketSymbol
                                font.pixelSize: 17
                                font.bold: true
                                color: Theme.text
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                                text: {
                                    const parts = []
                                    if (detail.marketName.length > 0)
                                        parts.push(detail.marketName)
                                    if (detail.marketCurrency.length > 0)
                                        parts.push(detail.marketCurrency)
                                    parts.push(detail.lastPriceText.length > 0 ? qsTr("last price %1").arg(detail.lastPriceText)
                                                                               : qsTr("no price yet"))
                                    return parts.join(" · ")
                                }
                                font.pixelSize: 13
                                color: detail.stalePrice ? Theme.yellow : Theme.subtext0
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 8
                                PillButton {
                                    visible: detail.marketSymbol.length > 0
                                    height: 32
                                    text: qsTr("Read the prices")
                                    variant: "neutral"
                                    fontSize: 13
                                    onClicked: onlineHistory.refresh()
                                }
                                PillButton {
                                    objectName: "linkLine"
                                    visible: page.assetIndex >= 0
                                    height: 32
                                    text: detail.marketSymbol.length > 0 ? qsTr("Change the link") : qsTr("Link to an online price")
                                    variant: "neutral"
                                    fontSize: 13
                                    onClicked: linkDialog.openFor(invest.assets[page.assetIndex])
                                }
                                PillButton {
                                    objectName: "linePricesButton"
                                    height: 32
                                    text: qsTr("Price history (%1)").arg(detail.prices.length)
                                    variant: "neutral"
                                    fontSize: 13
                                    onClicked: pricesDialog.open()
                                }
                            }
                        }
                    }

                    // Its share of the account, of its category, of the portfolio.
                    SideBlock {
                        title: qsTr("Weight of the line")
                        info: qsTr("How much this line counts in your investments.")
                        method: qsTr("value of the line ÷ value of the account, of the category or of the portfolio (your investment accounts in the same currency).")
                        visible: detail.weights.length > 0
                        Repeater {
                            model: detail.weights
                            delegate: RowLayout {
                                id: weightRow
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 10
                                Text {
                                    Layout.preferredWidth: 150
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    text: weightRow.modelData.label
                                    font.pixelSize: 13
                                    color: Theme.text
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 6
                                    radius: 3
                                    color: Theme.surface0
                                    Rectangle {
                                        width: parent.width * Math.max(0, Math.min(1, weightRow.modelData.share))
                                        height: parent.height
                                        radius: 3
                                        color: Theme.text
                                    }
                                }
                                Text {
                                    Layout.preferredWidth: 52
                                    horizontalAlignment: Text.AlignRight
                                    text: weightRow.modelData.shareText
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: Theme.text
                                }
                            }
                        }
                        Text {
                            visible: detail.weightNote.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: detail.weightNote
                            font.pixelSize: 12
                            color: Theme.overlay0
                        }
                    }

                    // The change of the price over each span.
                    SideBlock {
                        title: qsTr("Change of the price")
                        info: qsTr("How much the price of a unit changed over each span, without your buys and sells.")
                        method: qsTr("(price today − price at the start of the span) ÷ price at the start.")
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 3
                            rowSpacing: 10
                            columnSpacing: 6
                            Repeater {
                                model: detail.pricePerformance
                                delegate: ColumnLayout {
                                    id: perfCell
                                    required property var modelData
                                    // Three columns of the same width.
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    spacing: 2
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: perfCell.modelData.label
                                        font.pixelSize: 11
                                        color: Theme.overlay0
                                    }
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: perfCell.modelData.text
                                        font.pixelSize: 14
                                        font.bold: true
                                        color: perfCell.modelData.tone > 0 ? Theme.green
                                             : perfCell.modelData.tone < 0 ? Theme.red : Theme.subtext0
                                    }
                                }
                            }
                        }
                    }

                    // The changes of the line.
                    SideBlock {
                        title: qsTr("Manage the line")
                        visible: page.assetIndex >= 0
                        GhostButton {
                            objectName: "renameLine"
                            text: qsTr("Rename, change the category")
                            onClicked: renameDialog.openFor()
                        }
                        GhostButton {
                            objectName: "classifyLine"
                            text: qsTr("Location, sector and currency")
                            onClicked: profileDialog.openFor(page.assetId)
                        }
                        GhostButton {
                            text: qsTr("Import a history of operations")
                            onClicked: page.historyRequested()
                        }
                        GhostButton {
                            objectName: "removeLine"
                            text: qsTr("Remove the line")
                            variant: "danger"
                            onClicked: removeLineDialog.open()
                        }
                    }

                    SideBlock {
                        title: qsTr("In short")
                        Repeater {
                            model: detail.summary
                            delegate: RowLayout {
                                id: summaryRow
                                required property var modelData
                                Layout.fillWidth: true
                                InfoLabel {
                                    Layout.fillWidth: true
                                    text: summaryRow.modelData.label
                                    info: summaryRow.modelData.info || ""
                                    method: summaryRow.modelData.method || ""
                                    color: Theme.subtext0
                                }
                                Text {
                                    text: summaryRow.modelData.value
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: summaryRow.modelData.tone > 0 ? Theme.green
                                         : summaryRow.modelData.tone < 0 ? Theme.red : Theme.text
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // A block of the side column: a rule, a title in capitals, its rows.
    component SideBlock: ColumnLayout {
        id: block
        property string title: ""
        property alias info: blockTitle.info
        property alias method: blockTitle.method
        default property alias content: blockBody.data
        Layout.fillWidth: true
        spacing: 10
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.surface0 }
        InfoLabel {
            id: blockTitle
            Layout.fillWidth: true
            text: block.title.toUpperCase()
            font.pixelSize: 11
            font.bold: true
            font.letterSpacing: 0.8
            color: Theme.overlay0
        }
        ColumnLayout {
            id: blockBody
            Layout.fillWidth: true
            spacing: 8
        }
    }

    // ── Buy or sell units of the line ─────────────────────────────────────────
    FormDialog {
        id: tradeDialog
        dialogTitle: sell ? qsTr("Sell") : qsTr("Buy")
        saveText: qsTr("Save")
        preferredWidth: 420
        headerText: tradeFields.totalText.length > 0 ? qsTr("Total: %1").arg(tradeFields.totalText) : ""
        saveEnabled: tradeFields.canSave

        property bool sell: false
        property string message: ""

        function openFor(isSell) {
            sell = isSell
            message = ""
            tradeFields.reset(invest.todayIso())
            open()
        }

        Text {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            elide: Text.ElideRight
            text: detail.name
            font.pixelSize: 15
            font.bold: true
            color: Theme.text
        }
        TradeAmountFields {
            id: tradeFields
            Layout.fillWidth: true
            accountCurrency: invest.currencyCode
            sell: tradeDialog.sell
        }
        Text {
            visible: tradeDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: tradeDialog.message
            font.pixelSize: 13
            color: Theme.red
        }

        onSaveClicked: {
            if (invest.addTrade(page.assetIndex, tradeDialog.sell, tradeFields.dateText,
                                tradeFields.unitsText, tradeFields.price(), tradeFields.fees())) {
                close()
            } else {
                message = invest.error
            }
        }
    }

    OperationEditDialog {
        id: editDialog
        investments: invest
        onSaved: page.message = ""
    }

    ConfirmDialog {
        id: removeOperationDialog
        dialogTitle: qsTr("Remove the operation")
        property int operationId: -1
        function openFor(row) {
            operationId = row.id
            message = qsTr("Remove the operation \"%1\" of %2 on %3? The value of the account changes.")
                .arg(row.kindText).arg(detail.name).arg(row.dateText)
            open()
        }
        onConfirmed: page.message = invest.removeOperation(removeOperationDialog.operationId) ? "" : invest.error
    }

    AssetProfileDialog { id: profileDialog }

    AssetLinkDialog {
        id: linkDialog
        investments: invest
    }

    // ── Rename the line, change its category ─────────────────────────────────
    FormDialog {
        id: renameDialog
        dialogTitle: qsTr("Edit the line")
        preferredWidth: 400

        property string message: ""
        property string keptCategory: ""

        function categoryIndex(name) {
            const categories = AccountController.assetCategories
            for (let i = 0; i < categories.length; ++i)
                if (categories[i].name.toLowerCase() === name.toLowerCase())
                    return i
            return -1
        }

        function openFor() {
            message = ""
            renameRow.text = detail.name
            keptCategory = detail.category
            renameCategoryBox.currentIndex = categoryIndex(detail.category)
            open()
        }

        FormRow { id: renameRow; label: qsTr("Name"); labelWidth: 80 }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 80; text: qsTr("Category"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: renameCategoryBox
                Layout.fillWidth: true
                model: AccountController.assetCategories
                textRole: "name"
                displayText: currentIndex >= 0 ? currentText
                           : (renameDialog.keptCategory.length > 0 ? renameDialog.keptCategory : qsTr("(none)"))
            }
        }
        Text {
            visible: renameDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: renameDialog.message
            font.pixelSize: 13
            color: Theme.red
        }

        onSaveClicked: {
            const ci = renameCategoryBox.currentIndex
            const categories = AccountController.assetCategories
            const category = ci >= 0 && ci < categories.length ? categories[ci].name : renameDialog.keptCategory
            if (invest.renameAsset(page.assetIndex, renameRow.text) && invest.setAssetCategory(page.assetIndex, category))
                close()
            else
                message = invest.error
        }
    }

    ConfirmDialog {
        id: removeLineDialog
        dialogTitle: qsTr("Remove the line")
        message: qsTr("Remove \"%1\" and all its operations? The value of the account changes.").arg(detail.name)
        onConfirmed: {
            if (invest.removeAsset(page.assetIndex))
                page.backRequested()
            else
                page.message = invest.error
        }
    }
}
