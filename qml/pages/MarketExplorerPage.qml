pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Investments → Explore the markets ───────────────────────────────────────
// The stocks, ETFs, funds, indices and cryptocurrencies of the source
// (Yahoo Finance): lists, a search on every market, the assets that the user
// follows, filters and an order on the rows read (MarketExplorerController).
// A click on a row opens the asset (MarketAssetView) in this page: "back"
// returns to the list as it was. Every list and every asset has a link to its
// page on the source.
//
// The page calls the network only when it is shown (explorer.start()).
Item {
    id: page

    signal closeRequested()

    // The asset that is open; "" shows the list.
    property string openSymbol: ""
    property string openName: ""
    property bool showFilters: false

    MarketExplorerController { id: explorer }

    Component.onCompleted: explorer.start()

    function toneColor(tone) {
        return tone > 0 ? Theme.green : (tone < 0 ? Theme.red : Theme.text)
    }

    // The columns of the table for the kind of asset and the mode.
    readonly property var tableColumns: {
        var common = [
            { title: "", role: "star", width: 16, muted: true },
            { title: qsTr("Name"), role: "name", width: 0, bold: true, sortKey: "name" },
            { title: qsTr("Code"), role: "symbol", width: 90, muted: true },
            { title: qsTr("Market"), role: "exchange", width: 100, muted: true }
        ]
        var price = [
            { title: qsTr("Price"), role: "priceText", width: 120, align: "right", sortKey: "price" },
            { title: qsTr("Day"), role: "changeText", width: 80, align: "right", toneRole: "changeTone", sortKey: "change" }
        ]
        if (explorer.mode !== "list")
            return common.concat([{ title: qsTr("Kind"), role: "kindLabel", width: 70, muted: true }]).concat(price)
        if (explorer.assetClass === "stock")
            return common.concat(price).concat([
                { title: qsTr("Market cap."), role: "marketCapText", width: 90, align: "right", sortKey: "marketCap" },
                { title: qsTr("P/E"), role: "peText", width: 60, align: "right", sortKey: "pe" },
                { title: qsTr("52 weeks"), role: "weekChangeText", width: 80, align: "right", toneRole: "weekChangeTone", sortKey: "weekChange" }
            ])
        if (explorer.assetClass === "etf" || explorer.assetClass === "fund")
            return common.concat(price).concat([
                { title: qsTr("Fees"), role: "expenseText", width: 70, align: "right", sortKey: "expense" },
                { title: qsTr("Assets"), role: "assetsText", width: 90, align: "right", sortKey: "assets" },
                { title: qsTr("YTD"), role: "ytdText", width: 80, align: "right", toneRole: "ytdTone", sortKey: "ytd" }
            ])
        if (explorer.assetClass === "crypto")
            return common.concat(price).concat([
                { title: qsTr("Market cap."), role: "marketCapText", width: 90, align: "right", sortKey: "marketCap" },
                { title: qsTr("Volume"), role: "volumeText", width: 90, align: "right", sortKey: "volume" },
                { title: qsTr("52 weeks"), role: "weekChangeText", width: 80, align: "right", toneRole: "weekChangeTone", sortKey: "weekChange" }
            ])
        return common.concat(price)
    }

    // The rows of the controller, with the star of the followed assets.
    readonly property var tableRows: {
        var rows = []
        var source = explorer.rows
        for (var i = 0; i < source.length; ++i) {
            var row = Object.assign({}, source[i])
            row.star = row.watched ? "★" : ""
            rows.push(row)
        }
        return rows
    }

    function optionIndex(options, value) {
        for (var i = 0; i < options.length; ++i)
            if (options[i].value === value)
                return i
        return 0
    }

    // ── The list ─────────────────────────────────────────────────────────────
    ScrollView {
        id: listView
        anchors.fill: parent
        visible: page.openSymbol.length === 0
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 14

            PageHeader {
                // No back arrow: the tabs under the top bar lead to the other pages of the section.
                title: qsTr("Explore the markets")
                onBackClicked: page.closeRequested()

                GhostButton {
                    text: qsTr("Refresh")
                    fontSize: 14
                    implicitHeight: 30
                    onClicked: explorer.refresh()
                }
                PillButton {
                    text: qsTr("Open on %1 ↗").arg(explorer.sourceName)
                    variant: "neutral"
                    fontSize: 14
                    onClicked: explorer.openSourcePage()
                }
            }

            // The kind of asset, and the followed assets.
            Flow {
                Layout.fillWidth: true
                spacing: 12

                ChipGroup {
                    model: explorer.assetClasses
                    valueRole: "key"
                    fontSize: 14
                    current: explorer.mode === "list" ? explorer.assetClass : ""
                    onPicked: (value) => explorer.selectAssetClass(value)
                }
                ChipGroup {
                    model: [{ value: "watchlist", label: qsTr("★ Followed") }]
                    fontSize: 14
                    current: explorer.mode
                    onPicked: explorer.showWatchlist()
                }
            }

            // The search: every market and every kind.
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                InputField {
                    id: searchField
                    Layout.fillWidth: true
                    Layout.maximumWidth: 520
                    placeholderText: qsTr("Search a name or a code on every market (e.g. MSCI World, CW8, LVMH)")
                    onAccepted: explorer.search(text)
                }
                PillButton {
                    text: qsTr("Search")
                    enabled: searchField.text.trim().length > 0
                    onClicked: explorer.search(searchField.text)
                }
                Item { Layout.fillWidth: true }
            }

            // The lists of the kind.
            ChipGroup {
                visible: explorer.mode === "list" && explorer.lists.length > 1
                Layout.fillWidth: true
                model: explorer.lists
                valueRole: "id"
                current: explorer.listId
                onPicked: (value) => explorer.selectList(value)
            }

            // ── Filters ───────────────────────────────────────────────────────
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                GhostButton {
                    text: (page.showFilters ? "▾ " : "▸ ") + qsTr("Filters")
                        + (explorer.filtersActive ? "  •" : "")
                    fontSize: 14
                    implicitHeight: 28
                    textColor: explorer.filtersActive ? Theme.blue : Theme.text
                    onClicked: page.showFilters = !page.showFilters
                }
                GhostButton {
                    visible: explorer.filtersActive
                    text: qsTr("Reset the filters")
                    fontSize: 14
                    implicitHeight: 28
                    onClicked: explorer.resetFilters()
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: explorer.rowCount === explorer.loadedCount ? explorer.summary
                        : qsTr("%1 — %2 shown").arg(explorer.summary).arg(explorer.rowCount)
                    font.pixelSize: 13
                    color: Theme.overlay0
                }
            }

            Rectangle {
                visible: page.showFilters
                Layout.fillWidth: true
                implicitHeight: filtersFlow.implicitHeight + 24
                color: Theme.base
                radius: Theme.cardRadius
                border.color: Theme.surface0

                Flow {
                    id: filtersFlow
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 14

                    // Each filter: a label above its control.
                    Column {
                        spacing: 4
                        Text { text: qsTr("Name or code"); font.pixelSize: 12; color: Theme.overlay0 }
                        InputField {
                            width: 180
                            text: explorer.textFilter
                            placeholderText: qsTr("in the rows read")
                            onTextEdited: explorer.textFilter = text
                        }
                    }
                    Column {
                        spacing: 4
                        Text { text: qsTr("Market"); font.pixelSize: 12; color: Theme.overlay0 }
                        SelectBox {
                            width: 170
                            model: explorer.exchangeOptions
                            textRole: "label"
                            valueRole: "value"
                            currentIndex: page.optionIndex(explorer.exchangeOptions, explorer.exchangeFilter)
                            onActivated: explorer.exchangeFilter = currentValue
                        }
                    }
                    Column {
                        spacing: 4
                        Text { text: qsTr("Currency"); font.pixelSize: 12; color: Theme.overlay0 }
                        SelectBox {
                            width: 140
                            model: explorer.currencyOptions
                            textRole: "label"
                            valueRole: "value"
                            currentIndex: page.optionIndex(explorer.currencyOptions, explorer.currencyFilter)
                            onActivated: explorer.currencyFilter = currentValue
                        }
                    }
                    Column {
                        visible: explorer.mode !== "list"
                        spacing: 4
                        Text { text: qsTr("Kind"); font.pixelSize: 12; color: Theme.overlay0 }
                        SelectBox {
                            width: 140
                            model: explorer.kindOptions
                            textRole: "label"
                            valueRole: "value"
                            currentIndex: page.optionIndex(explorer.kindOptions, explorer.kindFilter)
                            onActivated: explorer.kindFilter = currentValue
                        }
                    }
                    Column {
                        spacing: 4
                        Text { text: qsTr("Change of the day"); font.pixelSize: 12; color: Theme.overlay0 }
                        ChipGroup {
                            topPadding: 4
                            model: [
                                { value: "all", label: qsTr("All") },
                                { value: "up", label: qsTr("Up") },
                                { value: "down", label: qsTr("Down") }
                            ]
                            current: explorer.changeFilter
                            onPicked: (value) => explorer.changeFilter = value
                        }
                    }
                    Column {
                        spacing: 4
                        Text { text: qsTr("Price between"); font.pixelSize: 12; color: Theme.overlay0 }
                        Row {
                            spacing: 6
                            InputField {
                                width: 80
                                text: explorer.minPrice
                                placeholderText: qsTr("min")
                                onTextEdited: explorer.minPrice = text
                            }
                            InputField {
                                width: 80
                                text: explorer.maxPrice
                                placeholderText: qsTr("max")
                                onTextEdited: explorer.maxPrice = text
                            }
                        }
                    }
                    Column {
                        visible: explorer.mode === "list" && (explorer.assetClass === "stock" || explorer.assetClass === "crypto")
                        spacing: 4
                        Text { text: qsTr("Market capitalization"); font.pixelSize: 12; color: Theme.overlay0 }
                        ChipGroup {
                            topPadding: 4
                            model: [
                                { value: 0, label: qsTr("All") },
                                { value: 2, label: qsTr("> 2 bn") },
                                { value: 10, label: qsTr("> 10 bn") },
                                { value: 200, label: qsTr("> 200 bn") }
                            ]
                            current: explorer.minSizeBillions
                            onPicked: (value) => explorer.minSizeBillions = value
                        }
                    }
                    Column {
                        visible: explorer.mode === "list" && explorer.assetClass === "stock"
                        spacing: 4
                        Text { text: qsTr("P/E at most"); font.pixelSize: 12; color: Theme.overlay0 }
                        InputField {
                            width: 80
                            text: explorer.maxPe
                            placeholderText: qsTr("e.g. 20")
                            onTextEdited: explorer.maxPe = text
                        }
                    }
                    Column {
                        visible: explorer.mode === "list" && (explorer.assetClass === "etf" || explorer.assetClass === "fund")
                        spacing: 4
                        Text { text: qsTr("Yearly fees at most (%)"); font.pixelSize: 12; color: Theme.overlay0 }
                        InputField {
                            width: 80
                            text: explorer.maxExpense
                            placeholderText: qsTr("e.g. 0.3")
                            onTextEdited: explorer.maxExpense = text
                        }
                    }
                    Column {
                        visible: explorer.mode === "list" && (explorer.assetClass === "etf" || explorer.assetClass === "fund")
                        spacing: 4
                        Text { text: qsTr("Assets of the fund"); font.pixelSize: 12; color: Theme.overlay0 }
                        ChipGroup {
                            topPadding: 4
                            model: [
                                { value: 0, label: qsTr("All") },
                                { value: 0.1, label: qsTr("> 100 M") },
                                { value: 1, label: qsTr("> 1 bn") },
                                { value: 10, label: qsTr("> 10 bn") }
                            ]
                            current: explorer.minSizeBillions
                            onPicked: (value) => explorer.minSizeBillions = value
                        }
                    }
                }
            }

            // ── State ─────────────────────────────────────────────────────────
            RowLayout {
                visible: explorer.loading
                spacing: 10
                BusyIndicator { implicitWidth: 28; implicitHeight: 28; running: explorer.loading }
                Text { text: qsTr("Reading %1…").arg(explorer.sourceName); font.pixelSize: 14; color: Theme.overlay0 }
            }
            RowLayout {
                visible: explorer.error.length > 0 && !explorer.loading
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: explorer.error
                    font.pixelSize: 14
                    color: Theme.red
                }
                GhostButton { text: qsTr("Try again"); fontSize: 14; implicitHeight: 28; onClicked: explorer.refresh() }
            }
            EmptyState {
                visible: !explorer.loading && explorer.error.length === 0 && explorer.rowCount === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: explorer.mode === "watchlist" && explorer.loadedCount === 0
                    ? qsTr("You follow no asset yet. Open an asset and click \"☆ Follow\".")
                    : explorer.loadedCount > 0 ? qsTr("No asset matches the filters.")
                                               : qsTr("No asset found.")
            }

            // ── Table ─────────────────────────────────────────────────────────
            ChartCard {
                visible: explorer.rowCount > 0
                Layout.fillWidth: true
                implicitHeight: marketTable.implicitHeight + 24

                DataTable {
                    id: marketTable
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    rows: page.tableRows
                    columns: page.tableColumns
                    clickable: true
                    sortKey: explorer.sortKey
                    sortDescending: explorer.sortDescending
                    fillMinimum: 200
                    onHeaderClicked: (key) => explorer.sortBy(key)
                    onRowClicked: (index, row) => {
                        page.openName = row.name
                        page.openSymbol = row.symbol
                    }
                }
            }

            RowLayout {
                visible: explorer.canLoadMore
                Layout.fillWidth: true
                PillButton {
                    text: qsTr("Load 100 more")
                    variant: "neutral"
                    onClicked: explorer.loadMore()
                }
            }

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Data from %1, delayed and for information only. The app sends %1 the texts that you search "
                    + "and the codes of the assets that you open or that you link to yours, never your units or your amounts. "
                    + "Click a row to see the asset.").arg(explorer.sourceName)
                font.pixelSize: 12
                color: Theme.overlay0
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ── One asset ────────────────────────────────────────────────────────────
    Loader {
        anchors.fill: parent
        active: page.openSymbol.length > 0
        visible: active
        sourceComponent: MarketAssetView {
            symbol: page.openSymbol
            initialName: page.openName
            onCloseRequested: {
                page.openSymbol = ""
                // The star of the asset may have changed.
                explorer.refreshWatched()
            }
        }
    }
}
