pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Investments → History ────────────────────────────────────────────────────
// Every operation of an investment account (buys, sells, price updates),
// newest first, with filters on the kind and the asset. Each row opens a form
// that changes it, or removes it. "Import the history" (many operations from
// a CSV file, AssetHistoryImportDialog) is here too.
//
// The value of a linked asset follows its online prices (OnlineHistoryController,
// read when the page shows and after each change). Its price updates typed by
// hand stay stored, but count only before the first or after the last online
// price: the row tells it.
Item {
    id: page

    // While the page reloads after new online prices: the reload does not ask
    // for them again (see InvestmentsPage.qml).
    property bool loadingHistory: false
    // The filters: "all", "buy", "sell", "price", and the asset (-1: all).
    property string kindFilter: "all"
    property int assetFilter: -1
    // What the last "Import the history" added, and the last error of a row.
    property string importMessage: ""
    property string tableMessage: ""
    // A click on the name of an asset opens its page.
    signal assetRequested(int assetId)

    InvestmentsController {
        id: controller
        onChanged: {
            page.fill()
            // A changed date can need the online prices of earlier days.
            if (page.visible && !page.loadingHistory)
                onlineHistory.refresh()
        }
    }

    OnlineHistoryController {
        id: onlineHistory
        onUpdated: {
            page.loadingHistory = true
            controller.reload()
            page.loadingHistory = false
        }
    }

    // The rows after the filters.
    property var rows: []
    // Their buys and sells, month by month (HistoryTotals).
    readonly property var totals: HistoryTotals.compute(page.rows.filter(row => row.kind !== "price").map(row => ({
        dateIso: row.dateIso,
        first: row.kind === "buy" ? -row.amount : 0,
        second: row.kind === "sell" ? row.amount : 0
    })))

    function fill() {
        if (page.assetFilter >= controller.assets.length)
            page.assetFilter = -1
        page.rows = controller.accountOperations().filter(function (row) {
            return (page.kindFilter === "all" || row.kind === page.kindFilter)
                && (page.assetFilter < 0 || row.assetIndex === page.assetFilter)
        })
    }

    onKindFilterChanged: page.fill()
    onAssetFilterChanged: page.fill()

    Component.onCompleted: {
        page.fill()
        onlineHistory.refresh()
    }
    // A new or changed account (the "＋ … account" buttons): read the data again,
    // so that the new account shows at once.
    Connections {
        target: AccountController
        function onAccountsChanged() {
            if (page.visible) {
                controller.reload()
            }
        }
    }
    onVisibleChanged: {
        if (visible) {
            page.importMessage = ""
            page.tableMessage = ""
            controller.reload()
            onlineHistory.refresh()
        }
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                group: qsTr("Portfolio")
                title: qsTr("History of the operations")

                SelectBox {
                    visible: controller.accountNames.length > 0
                    width: 220
                    model: controller.accountNames
                    currentIndex: controller.currentIndex
                    onActivated: {
                        page.assetFilter = -1
                        page.tableMessage = ""
                        controller.currentIndex = currentIndex
                    }
                }
                PillButton {
                    objectName: "importHistory"
                    visible: controller.accountNames.length > 0
                    height: 36
                    text: qsTr("Import the history")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: {
                        page.importMessage = ""
                        historyImportDialog.openNew()
                    }
                }
            }

            EmptyState {
                visible: controller.accountNames.length === 0
                Layout.fillWidth: true
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts "
                    + "→ Manage Accounts.")
            }

            // The filters: kind of operation, asset.
            Flow {
                visible: controller.accountNames.length > 0
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 10
                ChipGroup {
                    objectName: "kindChips"
                    model: [
                        { value: "all", label: qsTr("All") },
                        { value: "buy", label: qsTr("Buys") },
                        { value: "sell", label: qsTr("Sells") },
                        { value: "price", label: qsTr("Prices") }
                    ]
                    current: page.kindFilter
                    onPicked: (value) => page.kindFilter = value
                }
                SelectBox {
                    objectName: "assetFilter"
                    width: 240
                    model: [qsTr("All assets")].concat(controller.assets.map(function (a) { return a.name }))
                    currentIndex: page.assetFilter + 1
                    onActivated: page.assetFilter = currentIndex - 1
                }
                // A new buy, sell or price, with the account, the asset and
                // the kind of the filters already chosen in the form.
                PillButton {
                    objectName: "addOperation"
                    visible: controller.hasAssets
                    height: 36
                    text: page.kindFilter === "buy" ? qsTr("＋ Buy")
                        : page.kindFilter === "sell" ? qsTr("＋ Sell")
                        : page.kindFilter === "price" ? qsTr("＋ Price")
                        : qsTr("＋ Operation")
                    fontSize: 14
                    onClicked: addDialog.openFromFilters()
                }
            }

            // The linked assets with no online price, or a buy far from it.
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

            Text {
                visible: page.importMessage.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: page.importMessage
                font.pixelSize: 13
                color: Theme.green
            }
            Text {
                visible: page.tableMessage.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: page.tableMessage
                font.pixelSize: 13
                color: Theme.red
            }

            // The buys and the sells of the rows of the table, month by month. A price
            // update is not money: with only prices, no chart.
            ChartCard {
                objectName: "historyChartCard"
                visible: !historyChart.empty
                Layout.fillWidth: true
                implicitHeight: 290
                title: page.totals.yearly ? qsTr("Buys and sells of each year (%1)").arg(controller.currencySymbol)
                                          : qsTr("Buys and sells of each month (%1)").arg(controller.currencySymbol)
                info: qsTr("The money of the operations in the table below: the chart follows the filters.")
                method: qsTr("buys with their fees; sells after their fees. A price update is not money.")

                HistoryBarChart {
                    id: historyChart
                    objectName: "historyChart"
                    anchors.fill: parent
                    labels: HistoryTotals.names(page.totals, false)
                    titles: HistoryTotals.names(page.totals, true)
                    firstLabel: qsTr("Buys")
                    firstValues: page.totals.first
                    secondLabel: qsTr("Sells")
                    secondValues: page.totals.second
                    suffix: " " + controller.currencySymbol
                }
            }

            ChartCard {
                visible: controller.accountNames.length > 0
                Layout.fillWidth: true
                implicitHeight: historyCol.implicitHeight + 50
                title: qsTr("Operations (%1)").arg(page.rows.length)

                ColumnLayout {
                    id: historyCol
                    anchors.fill: parent
                    spacing: 0

                    Text {
                        visible: page.rows.length === 0
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        wrapMode: Text.WordWrap
                        text: controller.hasAssets ? qsTr("No operation matches the filters.")
                                                   : qsTr("No operation yet: add a line on the My positions page, or import the history.")
                        font.pixelSize: 14
                        color: Theme.overlay0
                    }

                    TableScrollView {
                        id: historyScroll
                        visible: page.rows.length > 0
                        Layout.fillWidth: true
                        Layout.preferredWidth: 0
                        Layout.preferredHeight: historyTable.implicitHeight
                            + (historyScroll.ScrollBar.horizontal.visible ? historyScroll.ScrollBar.horizontal.height : 0)
                        ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                        ScrollBar.horizontal.policy: historyTable.columnsWidth > historyScroll.availableWidth
                            ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                        contentWidth: historyTable.width
                        contentHeight: historyTable.implicitHeight

                        ColumnLayout {
                            id: historyTable
                            // 95 + 160 + 130 + 100 + 100 + 80 + 110 + 150 = 925, 7
                            // spacings of 10 and the 10 + 10 margins of a row.
                            readonly property real columnsWidth: 925 + 7 * 10 + 20
                            Binding on width { value: Math.max(historyScroll.availableWidth, historyTable.columnsWidth); delayed: true }
                            spacing: 0

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 10
                                Layout.rightMargin: 10
                                Layout.bottomMargin: 6
                                spacing: 10
                                Text { Layout.preferredWidth: 95; text: qsTr("Date"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.fillWidth: true; Layout.minimumWidth: 160; Layout.preferredWidth: 200; text: qsTr("Asset"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 130; text: qsTr("Operation"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: qsTr("Units"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: qsTr("Unit price"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight; text: qsTr("Fees"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 110; horizontalAlignment: Text.AlignRight; text: qsTr("Amount"); font.pixelSize: 13; color: Theme.overlay0 }
                                Item { Layout.preferredWidth: 150 }
                            }

                            Repeater {
                                model: page.rows
                                delegate: TableRow {
                                    id: opRow
                                    required property var modelData
                                    required property int index
                                    rowIndex: index
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: Math.max(44, opLayout.implicitHeight + 8)

                                    // A price typed by hand on a linked asset: kept, but
                                    // the online prices count instead.
                                    readonly property bool manualOnLinked: modelData.kind === "price" && modelData.linked

                                    RowLayout {
                                        id: opLayout
                                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                        spacing: 10

                                        Text { Layout.preferredWidth: 95; text: opRow.modelData.dateText; font.pixelSize: 14; color: Theme.text }
                                        Text {
                                            objectName: "historyAssetName"
                                            property bool selectableText: true // see TextSelectionLayer
                                            Layout.fillWidth: true; Layout.minimumWidth: 160; Layout.preferredWidth: 200
                                            text: opRow.modelData.assetName
                                            textFormat: Text.PlainText
                                            elide: Text.ElideRight
                                            font.pixelSize: 14
                                            font.bold: true
                                            font.underline: nameHover.hovered
                                            color: Theme.text
                                            HoverHandler { id: nameHover; cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: page.assetRequested(opRow.modelData.assetId) }
                                        }
                                        ColumnLayout {
                                            // A layout in a layout fills the width by default.
                                            Layout.fillWidth: false
                                            Layout.preferredWidth: 130
                                            spacing: 0
                                            Text {
                                                text: opRow.modelData.kindText
                                                font.pixelSize: 14
                                                color: opRow.modelData.kind === "buy" ? Theme.blue
                                                     : opRow.modelData.kind === "sell" ? Theme.peach : Theme.subtext0
                                            }
                                            Text {
                                                visible: opRow.manualOnLinked
                                                Layout.preferredWidth: 130
                                                wrapMode: Text.WordWrap
                                                text: qsTr("online prices count")
                                                font.pixelSize: 11
                                                color: Theme.overlay0
                                            }
                                        }
                                        Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: opRow.modelData.unitsText; font.pixelSize: 14; font.family: Fonts.monospace; color: Theme.text }
                                        Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: opRow.modelData.priceText; font.pixelSize: 14; color: opRow.manualOnLinked ? Theme.overlay0 : Theme.text }
                                        Text { Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight; text: opRow.modelData.feesText; font.pixelSize: 13; color: Theme.subtext0 }
                                        Text {
                                            Layout.preferredWidth: 110
                                            horizontalAlignment: Text.AlignRight
                                            text: opRow.modelData.amountText
                                            font.pixelSize: 14
                                            font.bold: true
                                            color: opRow.modelData.kind === "sell" ? Theme.green : Theme.text
                                        }
                                        Row {
                                            Layout.preferredWidth: 150
                                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                            layoutDirection: Qt.RightToLeft
                                            spacing: 4
                                            GhostButton {
                                                objectName: "removeOperation"
                                                text: qsTr("Remove")
                                                variant: "danger"
                                                onClicked: removeDialog.openFor(opRow.modelData)
                                            }
                                            GhostButton {
                                                objectName: "editOperation"
                                                text: qsTr("Edit")
                                                onClicked: editDialog.openFor(opRow.modelData, opRow.modelData.assetName)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ── Change one operation ──────────────────────────────────────────────────
    // ── A new operation: buy, sell or price of one asset, on one date ───────
    FormDialog {
        id: addDialog
        dialogTitle: qsTr("New operation")
        saveText: qsTr("Add")
        preferredWidth: 440
        headerText: addFields.totalText.length > 0 ? qsTr("Total: %1").arg(addFields.totalText) : ""
        saveEnabled: addFields.canSave

        property string message: ""
        // "buy", "sell" or "price".
        readonly property var kinds: ["buy", "sell", "price"]
        readonly property string kind: kinds[Math.max(0, addKindBox.currentIndex)]

        // The kind and the asset of the filters ("All": a buy of the first asset).
        function openFromFilters() {
            message = ""
            addAssetBox.currentIndex = Math.max(0, page.assetFilter)
            addKindBox.currentIndex = Math.max(0, kinds.indexOf(page.kindFilter))
            addFields.reset(controller.todayIso())
            open()
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: qsTr("Account: %1").arg(controller.accountNames[controller.currentIndex] || "")
            font.pixelSize: 13
            color: Theme.overlay0
        }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 90; text: qsTr("Asset"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: addAssetBox
                objectName: "addOperationAsset"
                Layout.fillWidth: true
                model: controller.assets
                textRole: "name"
            }
        }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 90; text: qsTr("Operation"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: addKindBox
                objectName: "addOperationKind"
                Layout.fillWidth: true
                model: [qsTr("Buy"), qsTr("Sell"), qsTr("Price update")]
            }
        }
        Text {
            Layout.fillWidth: true
            text: addAssetBox.currentIndex >= 0 && addAssetBox.currentIndex < controller.assets.length
                ? qsTr("Units held today: %1").arg(controller.assets[addAssetBox.currentIndex].unitsText) : ""
            font.pixelSize: 13
            color: Theme.overlay0
        }
        TradeAmountFields {
            id: addFields
            Layout.fillWidth: true
            accountCurrency: controller.currencyCode
            sell: addDialog.kind === "sell"
            priceOnly: addDialog.kind === "price"
        }
        Text {
            visible: addDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: addDialog.message
            font.pixelSize: 13
            color: Theme.red
        }

        onSaveClicked: {
            transferLinkDialog.begin()
            var ok = addDialog.kind === "price"
                ? controller.setPrices(addFields.dateText, [{ assetIndex: addAssetBox.currentIndex, price: addFields.price() }])
                : controller.addTrade(addAssetBox.currentIndex, addDialog.kind === "sell", addFields.dateText,
                                      addFields.unitsText, addFields.price(), addFields.fees())
            if (ok) {
                close()
                transferLinkDialog.propose()
            } else {
                message = controller.error
            }
        }
    }

    OperationEditDialog {
        id: editDialog
        investments: controller
        onSaved: page.tableMessage = ""
    }

    TransferLinkDialog { id: transferLinkDialog }

    // ── Remove one operation ──────────────────────────────────────────────────
    ConfirmDialog {
        id: removeDialog
        dialogTitle: qsTr("Remove the operation")

        property int operationId: -1

        function openFor(row) {
            operationId = row.id
            message = qsTr("Remove the operation \"%1\" of %2 on %3? The value of the account changes.")
                .arg(row.kindText).arg(row.assetName).arg(row.dateText)
            open()
        }

        onConfirmed: page.tableMessage = controller.removeOperation(removeDialog.operationId) ? "" : controller.error
    }

    // ── Import the history: many operations in one step ──────────────────────
    AssetHistoryImportDialog {
        id: historyImportDialog
        investments: controller
        linker: transferLinkDialog
        onImported: (summary) => page.importMessage = summary
    }
}
