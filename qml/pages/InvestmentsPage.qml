pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtGraphs
import FinanceDashboard

// ── Investments — PROJECT.md page 4 ───────────────────────────────────────────
// The assets of one investment account: buys, sells and price updates (one at
// a time, or many with "Import the history", AssetHistoryImportDialog), the
// table of the assets, the value against the money invested, the allocation
// by asset and the monthly performance (InvestmentsController).

Item {
    id: page

    InvestmentsController {
        id: controller
        onChanged: {
            page.fill()
            // A new asset, link or operation can change the dates to read.
            if (page.visible && !page.loadingHistory)
                onlineHistory.refresh()
        }
    }

    // The online prices of the linked assets: the history of their value.
    OnlineHistoryController {
        id: onlineHistory
        onUpdated: {
            // Shows the new prices, and does not ask for them again.
            page.loadingHistory = true
            controller.reload()
            page.loadingHistory = false
        }
    }
    property bool loadingHistory: false

    // The asset whose operations are shown (-1: none).
    property int openAssetIndex: -1
    // The message of an action of the table that failed (remove an operation).
    property string tableMessage: ""
    // What the last bulk import added (AssetHistoryImportDialog).
    property string importMessage: ""

    // The asset categories (AccountController.assetCategories, a list that the
    // user manages): the name at `index` ("" for -1), and the index of `name`
    // (case-insensitive, -1 when it is not there).
    function assetCategoryName(index) {
        var categories = AccountController.assetCategories
        return index >= 0 && index < categories.length ? categories[index].name : ""
    }
    function assetCategoryIndex(name) {
        var categories = AccountController.assetCategories
        var wanted = name.toLowerCase()
        for (var i = 0; i < categories.length; ++i)
            if (categories[i].name.toLowerCase() === wanted)
                return i
        return -1
    }

    function toneColor(tone) {
        return tone > 0 ? Theme.green : (tone < 0 ? Theme.red : Theme.text)
    }

    // One value a month from the gains (0 or more) and the losses (0 or
    // less) of the controller: one bar a month, coloured by its sign
    // (HoverBar.colorBySign).
    function signedValues(gains, losses) {
        var values = []
        for (var i = 0; i < gains.length; i++)
            values.push(gains[i] + (i < losses.length ? losses[i] : 0))
        return values
    }

    function fill() {
        valueLine.clear()
        investedLine.clear()
        var t = controller.timestamps()
        var v = controller.portfolioValues()
        var d = controller.investedValues()
        for (var i = 0; i < t.length; i++) {
            valueLine.append(t[i], v[i])
            investedLine.append(t[i], d[i])
        }

        // The slices take the colours of the donut palette, in turn.
        var a = controller.allocation
        var items = []
        for (var j = 0; j < a.length; j++)
            items.push({ label: a[j].label, value: a[j].value })
        allocation.setSlices(items)

        perfAxis.categories = controller.monthLabels
        perfSet.values = page.signedValues(controller.perfGains, controller.perfLosses)
    }

    Component.onCompleted: page.fill()
    // The page stays loaded in the StackLayout: read the data again each time
    // it is shown.
    onVisibleChanged: {
        if (visible) {
            page.openAssetIndex = -1
            page.tableMessage = ""
            page.importMessage = ""
            controller.reload()
            euroRate.refresh()
        }
    }

    EuroRateController { id: euroRate }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            x: 20; y: 20
            width: parent.width - 40
            spacing: 16

            PageHeader {
                title: qsTr("Investments")

                SelectBox {
                    visible: controller.accountNames.length > 0
                    width: 220
                    model: controller.accountNames
                    currentIndex: controller.currentIndex
                    onActivated: {
                        page.openAssetIndex = -1
                        page.tableMessage = ""
                        controller.currentIndex = currentIndex
                    }
                }
                PillButton {
                    visible: controller.accountNames.length > 0
                    text: qsTr("＋ New asset")
                    variant: "neutral"
                    onClicked: newAssetDialog.openNew()
                }
                PillButton {
                    visible: controller.hasAssets
                    text: qsTr("Buy / Sell")
                    variant: "neutral"
                    onClicked: tradeDialog.openFor(0)
                }
                PillButton {
                    visible: controller.accountNames.length > 0
                    text: qsTr("Import the history")
                    variant: "neutral"
                    onClicked: {
                        page.importMessage = ""
                        historyImportDialog.openNew()
                    }
                }
                PillButton {
                    visible: controller.hasAssets
                    text: qsTr("Update the values")
                    onClicked: pricesDialog.openNew()
                }
            }

            // The euro rate of the day, with a link to its page on the source.
            Flow {
                Layout.fillWidth: true
                spacing: 10
                Text {
                    height: rateLink.height
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.PlainText
                    text: euroRate.rateText.length > 0
                        ? qsTr("Euro rate: %1 (%2)").arg(euroRate.rateText).arg(euroRate.dateText)
                        : (euroRate.failed ? qsTr("Euro rate: not available") : qsTr("Euro rate: reading…"))
                    font.pixelSize: 13
                    color: Theme.subtext0
                }
                GhostButton {
                    id: rateLink
                    text: euroRate.sourceName + " ↗"
                    onClicked: euroRate.openPage()
                }
            }

            // The linked assets with no online price, and why.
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

            // What the last "Import the history" added.
            Text {
                visible: page.importMessage.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: page.importMessage
                font.pixelSize: 13
                color: Theme.green
            }

            EmptyState {
                visible: controller.accountNames.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("No investment account yet. Give an account the category \"Investments\" (or a type "
                    + "such as PEA or CTO) in Account Management → Manage Accounts.")
            }
            EmptyState {
                visible: controller.accountNames.length > 0 && !controller.hasAssets
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                message: qsTr("This account has no asset yet. Add the first one with \"＋ New asset\": its name, "
                    + "and the units that you bought.")
            }
            Text {
                visible: controller.hasAssets
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The value of this account is the value of its assets: units held × latest price. "
                    + "Its valuations do not count any more.")
                font.pixelSize: 13
                color: Theme.overlay0
            }

            // ── KPI cards ─────────────────────────────────────────────────────
            // A grid, not a row (v0.3.3): as many cards on a line as have 200 px
            // or more, so a narrow window puts them on two lines instead of
            // cutting their values.
            GridLayout {
                visible: controller.hasAssets
                Layout.fillWidth: true
                columns: Math.max(1, Math.min(controller.kpis.length, Math.floor((width + columnSpacing) / (200 + columnSpacing))))
                columnSpacing: 12
                rowSpacing: 12
                Repeater {
                    model: controller.kpis
                    delegate: KpiCard {
                        required property var modelData
                        Layout.fillWidth: true
                        label: modelData.label
                        value: modelData.value
                        sub: modelData.sub
                        valueColor: page.toneColor(modelData.tone)
                    }
                }
            }

            // ── Assets ────────────────────────────────────────────────────────
            ChartCard {
                visible: controller.hasAssets
                Layout.fillWidth: true
                implicitHeight: assetColumn.implicitHeight + 60
                title: qsTr("Assets")

                ColumnLayout {
                    id: assetColumn
                    anchors.fill: parent
                    spacing: 0

                    Text {
                        visible: page.tableMessage.length > 0
                        Layout.fillWidth: true
                        Layout.bottomMargin: 8
                        wrapMode: Text.WordWrap
                        text: page.tableMessage
                        font.pixelSize: 14
                        color: Theme.red
                    }

                    // The columns need about 950 px; a narrow window has less. The header
                    // and the rows then scroll sideways instead of going past the card
                    // (v0.3.3), as the table of transactions does (#61).
                    // TableScrollView: a vertical wheel over the table scrolls the page.
                    TableScrollView {
                        id: assetScroll
                        Layout.fillWidth: true
                        // The layout gives the width, and the table scrolls in it (see
                        // AccountTransactionsPage.qml: the implicit width is a binding loop).
                        Layout.preferredWidth: 0
                        Layout.preferredHeight: assetTable.implicitHeight
                            + (assetScroll.ScrollBar.horizontal.visible ? assetScroll.ScrollBar.horizontal.height : 0)
                        ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                        ScrollBar.horizontal.policy: assetTable.columnsWidth > assetScroll.availableWidth
                            ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                        contentWidth: assetTable.width
                        contentHeight: assetTable.implicitHeight

                        ColumnLayout {
                            id: assetTable
                            // The minimum widths of the columns (140 + 110 + 90 + 110 + 110
                            // + 110 + 32 = 702), 6 spacings of 10 and the 10 + 10 margins of
                            // a row. Keep it equal to the widths below.
                            readonly property real columnsWidth: 702 + 6 * 10 + 20
                            // Delayed: see txTable in AccountTransactionsPage.qml.
                            Binding on width { value: Math.max(assetScroll.availableWidth, assetTable.columnsWidth); delayed: true }
                            spacing: 0

                            // Header
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 10
                                Layout.rightMargin: 10
                                Layout.bottomMargin: 6
                                spacing: 10
                                // The Asset column takes the free width, in the header and
                                // in each row: same minimum and preferred widths on both
                                // sides. The last column is the "⋯" menu (32 px).
                                Text { Layout.fillWidth: true; Layout.minimumWidth: 140; Layout.preferredWidth: 220; text: qsTr("Asset"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 110; horizontalAlignment: Text.AlignRight; text: qsTr("Units"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight; text: qsTr("Avg. cost"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 110; horizontalAlignment: Text.AlignRight; text: qsTr("Price"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 110; horizontalAlignment: Text.AlignRight; text: qsTr("Value"); font.pixelSize: 13; color: Theme.overlay0 }
                                Text { Layout.preferredWidth: 110; horizontalAlignment: Text.AlignRight; text: qsTr("Unrealized"); font.pixelSize: 13; color: Theme.overlay0 }
                                // The "⋯" menu of each row.
                                Item { Layout.preferredWidth: 32 }
                            }

                            Repeater {
                                model: controller.assets
                                delegate: ColumnLayout {
                                    id: assetRow
                                    required property var modelData
                                    required property int index
                                    Layout.fillWidth: true
                                    spacing: 0

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: Math.max(52, assetRowLayout.implicitHeight + 8)
                                        color: assetHover.hovered ? Theme.surfaceHover : "transparent"
                                        radius: Theme.radiusControl

                                        HoverHandler { id: assetHover }
                                        // A thin line between two rows (v0.3.3 redesign),
                                        // instead of a grey band on every other row.
                                        Rectangle {
                                            visible: assetRow.index > 0
                                            anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 10; rightMargin: 10 }
                                            height: 1
                                            color: Theme.surface0
                                        }

                                        RowLayout {
                                            id: assetRowLayout
                                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                            spacing: 10

                                            // The name, and the category of the asset under it.
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 140
                                                Layout.preferredWidth: 220
                                                spacing: 0
                                                Text {
                                                    Layout.fillWidth: true
                                                    text: assetRow.modelData.name
                                                    font.pixelSize: 15
                                                    font.bold: true
                                                    color: Theme.text
                                                    elide: Text.ElideRight
                                                }
                                                Text {
                                                    visible: text.length > 0
                                                    Layout.fillWidth: true
                                                    textFormat: Text.PlainText
                                                    // The code of the online asset, when it has a link.
                                                    text: [assetRow.modelData.category, assetRow.modelData.marketSymbol]
                                                        .filter(function (part) { return part.length > 0 }).join("  ·  ")
                                                    font.pixelSize: 12
                                                    color: Theme.overlay0
                                                    elide: Text.ElideRight
                                                }
                                            }
                                            Text {
                                                Layout.preferredWidth: 110
                                                horizontalAlignment: Text.AlignRight
                                                text: assetRow.modelData.unitsText
                                                font.pixelSize: 14
                                                font.family: Fonts.monospace
                                                color: Theme.text
                                            }
                                            Text {
                                                Layout.preferredWidth: 90
                                                horizontalAlignment: Text.AlignRight
                                                text: assetRow.modelData.averageCostText
                                                font.pixelSize: 14
                                                color: Theme.subtext0
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: false
                                                Layout.preferredWidth: 110
                                                spacing: 0
                                                Text {
                                                    Layout.alignment: Qt.AlignRight
                                                    text: assetRow.modelData.priceText
                                                    font.pixelSize: 14
                                                    color: Theme.text
                                                }
                                                Text {
                                                    Layout.alignment: Qt.AlignRight
                                                    text: assetRow.modelData.priceDateText
                                                    font.pixelSize: 11
                                                    color: Theme.overlay0
                                                }
                                            }
                                            Text {
                                                Layout.preferredWidth: 110
                                                horizontalAlignment: Text.AlignRight
                                                text: assetRow.modelData.valueText
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: Theme.text
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: false
                                                Layout.preferredWidth: 110
                                                spacing: 0
                                                Text {
                                                    Layout.alignment: Qt.AlignRight
                                                    text: assetRow.modelData.gainText
                                                    font.pixelSize: 14
                                                    color: page.toneColor(assetRow.modelData.tone)
                                                }
                                                Text {
                                                    Layout.alignment: Qt.AlignRight
                                                    text: assetRow.modelData.gainPctText
                                                    font.pixelSize: 11
                                                    color: page.toneColor(assetRow.modelData.tone)
                                                }
                                            }
                                            // The actions of the asset in a "⋯" menu
                                            // (v0.3.3 redesign): a row of buttons did not
                                            // fit in the card at 1280 px.
                                            RowActionsMenu {
                                                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                                MenuAction {
                                                    text: qsTr("Buy / Sell")
                                                    onTriggered: tradeDialog.openFor(assetRow.index)
                                                }
                                                MenuAction {
                                                    text: page.openAssetIndex === assetRow.index ? qsTr("Hide") : qsTr("Operations")
                                                    onTriggered: {
                                                        page.tableMessage = ""
                                                        page.openAssetIndex = page.openAssetIndex === assetRow.index ? -1 : assetRow.index
                                                    }
                                                }
                                                MenuAction {
                                                    text: qsTr("Link")
                                                    onTriggered: assetLinkDialog.openFor(assetRow.modelData)
                                                }
                                                MenuAction {
                                                    text: qsTr("Edit")
                                                    onTriggered: renameDialog.openFor(assetRow.index, assetRow.modelData.name,
                                                                                      assetRow.modelData.category)
                                                }
                                                MenuAction {
                                                    text: qsTr("Remove")
                                                    danger: true
                                                    onTriggered: removeAssetDialog.openFor(assetRow.index, assetRow.modelData.name)
                                                }
                                            }
                                        }
                                    }

                                    // The operations of the asset, newest first.
                                    ColumnLayout {
                                        visible: page.openAssetIndex === assetRow.index
                                        Layout.fillWidth: true
                                        Layout.leftMargin: 30
                                        Layout.rightMargin: 10
                                        Layout.topMargin: 4
                                        Layout.bottomMargin: 8
                                        spacing: 2

                                        Repeater {
                                            model: page.openAssetIndex === assetRow.index ? controller.operations(assetRow.index) : []
                                            delegate: RowLayout {
                                                id: opRow
                                                required property var modelData
                                                Layout.fillWidth: true
                                                spacing: 10
                                                Text { Layout.preferredWidth: 90; text: opRow.modelData.dateText; font.pixelSize: 13; color: Theme.subtext0 }
                                                Text { Layout.preferredWidth: 110; text: opRow.modelData.kindText; font.pixelSize: 13; color: Theme.text }
                                                Text {
                                                    Layout.preferredWidth: 160
                                                    text: opRow.modelData.unitsText.length > 0
                                                        ? qsTr("%1 × %2").arg(opRow.modelData.unitsText).arg(opRow.modelData.priceText)
                                                        : opRow.modelData.priceText
                                                    font.pixelSize: 13
                                                    color: Theme.text
                                                }
                                                Text {
                                                    Layout.preferredWidth: 110
                                                    text: opRow.modelData.feesText.length > 0 ? qsTr("fees %1").arg(opRow.modelData.feesText) : ""
                                                    font.pixelSize: 13
                                                    color: Theme.overlay0
                                                }
                                                Text {
                                                    Layout.fillWidth: true
                                                    text: opRow.modelData.amountText
                                                    font.pixelSize: 13
                                                    color: Theme.subtext0
                                                }
                                                GhostButton {
                                                    text: qsTr("Remove")
                                                    variant: "danger"
                                                    onClicked: {
                                                        page.tableMessage = controller.removeOperation(opRow.modelData.id) ? "" : controller.error
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            // ── Value vs money invested ───────────────────────────────────────
            ChartCard {
                visible: controller.hasAssets
                Layout.fillWidth: true
                implicitHeight: 360
                title: qsTr("Value vs money invested (%1) — the gap is the gain").arg(controller.currencySymbol)

                GraphsView {
                    anchors.fill: parent
                    theme: ChartTheme {}

                    axisX: DateTimeAxis {
                        gridVisible: false
                        subGridVisible: false
                        min: new Date(controller.minTimeMs)
                        max: new Date(controller.maxTimeMs)
                        // Month names in the language of the app (DateAxisLabel).
                        labelFormat: "yyyy-MM-dd"
                        labelDelegate: Component { DateAxisLabel { displayFormat: "MMM yy" } }
                    }
                    axisY: ValueAxis {
                        subGridVisible: false
                        lineVisible: false
                        min: 0
                        max: controller.valueMax
                        labelFormat: "%.0f"
                        labelDelegate: Component { MoneyAxisLabel {} }
                    }

                    // A soft fill under the value line, as in the finance apps (v0.3.3

                    // redesign). Drawn first, so the lines and their points stay above it.

                    AreaSeries {

                        color: Theme.blueArea

                        borderColor: Theme.blue

                        borderWidth: 0

                        upperSeries: valueLine

                    }

                    // Filled by page.fill().
                    LineSeries {
                        id: valueLine
                        name: qsTr("Value")
                        color: Theme.blue
                        width: 2.5
                        pointDelegate: Component {
                            HoverPoint { seriesName: qsTr("Value"); suffix: " " + controller.currencySymbol }
                        }
                    }
                    LineSeries {
                        id: investedLine
                        name: qsTr("Money invested")
                        color: Theme.overlay0
                        width: 1.5
                        pointDelegate: Component {
                            HoverPoint { seriesName: qsTr("Money invested"); suffix: " " + controller.currencySymbol }
                        }
                    }
                }
            }

            // ── Allocation + monthly performance ──────────────────────────────
            RowLayout {
                visible: controller.hasAssets
                Layout.fillWidth: true
                spacing: 16

                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: 320
                    title: qsTr("Allocation by asset — click a slice")

                    // Filled by page.fill().
                    DonutChart {
                        id: allocation
                        anchors.fill: parent
                        suffix: " " + controller.currencySymbol
                    }
                }

                ChartCard {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: 320
                    title: qsTr("Monthly performance %")

                    GraphsView {
                        anchors.fill: parent
                        theme: ChartTheme {}

                        axisY: ValueAxis {
                            subGridVisible: false
                            lineVisible: false
                            min: controller.perfMin
                            max: controller.perfMax
                            labelFormat: "%.1f %%"
                        }

                        BarSeries {
                            barDelegate: Component { HoverBar { suffix: " %"; decimals: 1; colorBySign: true } }

                            // Filled by page.fill().
                            axisX: BarCategoryAxis { id: perfAxis; gridVisible: false; subGridVisible: false }
                            BarSet {
                                id: perfSet
                                label: qsTr("Performance")
                                color: Theme.green
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ── New asset: its name and its first buy ─────────────────────────────────
    FormDialog {
        id: newAssetDialog
        dialogTitle: qsTr("New asset")
        saveText: qsTr("Add")
        preferredWidth: 440

        property string message: ""

        function openNew() {
            message = ""
            assetNameRow.text = ""
            assetDateRow.text = controller.todayIso()
            assetUnitsRow.text = ""
            assetPriceRow.text = ""
            assetFeesRow.text = ""
            assetCategoryBox.currentIndex = -1
            open()
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("A share, an ETF or a fund of this account, and the units that you bought. For an asset "
                + "that you already have, enter the units held and their average cost.")
            font.pixelSize: 13
            color: Theme.overlay0
        }
        FormRow { id: assetNameRow; label: qsTr("Name"); labelWidth: 90; placeholderText: qsTr("e.g. ETF MSCI World") }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 90; text: qsTr("Category"); font.pixelSize: 15; color: Theme.overlay0 }
            // "＋ New category…" adds an asset category and selects it (#237).
            AddOptionComboBox {
                id: assetCategoryBox
                Layout.fillWidth: true
                model: AccountController.assetCategories
                textRole: "name"
                displayText: currentIndex >= 0 ? currentText : qsTr("(none)")
                addText: qsTr("＋ New category…")
                onAddRequested: newAssetCategoryDialog.openWith(qsTr("New asset category"), qsTr("e.g. Bonds"))
            }
        }
        DateField { id: assetDateRow; label: qsTr("Date"); labelWidth: 90 }
        FormRow { id: assetUnitsRow; label: qsTr("Units"); labelWidth: 90; placeholderText: qsTr("e.g. 12.3456") }
        FormRow { id: assetPriceRow; label: qsTr("Unit price"); labelWidth: 90; placeholderText: qsTr("e.g. 98.50") }
        FormRow { id: assetFeesRow; label: qsTr("Fees"); labelWidth: 90; placeholderText: qsTr("optional") }
        Text {
            visible: newAssetDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: newAssetDialog.message
            font.pixelSize: 13
            color: Theme.red
        }

        onSaveClicked: {
            if (controller.addAsset(assetNameRow.text, assetDateRow.text, assetUnitsRow.text,
                                    assetPriceRow.text, assetFeesRow.text,
                                    page.assetCategoryName(assetCategoryBox.currentIndex)))
                close()
            else
                message = controller.error
        }
    }

    // ── Buy or sell units of an asset ─────────────────────────────────────────
    FormDialog {
        id: tradeDialog
        dialogTitle: qsTr("Buy or sell")
        saveText: qsTr("Save")
        preferredWidth: 440

        property string message: ""

        function openFor(index) {
            message = ""
            tradeAssetBox.currentIndex = index
            tradeKindBox.currentIndex = 0
            tradeDateRow.text = controller.todayIso()
            tradeUnitsRow.text = ""
            tradePriceRow.text = ""
            tradeFeesRow.text = ""
            open()
        }

        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 90; text: qsTr("Asset"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: tradeAssetBox
                Layout.fillWidth: true
                model: controller.assets
                textRole: "name"
            }
        }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 90; text: qsTr("Operation"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                id: tradeKindBox
                Layout.fillWidth: true
                model: [qsTr("Buy"), qsTr("Sell")]
            }
        }
        Text {
            Layout.fillWidth: true
            text: tradeAssetBox.currentIndex >= 0 && tradeAssetBox.currentIndex < controller.assets.length
                ? qsTr("Units held today: %1").arg(controller.assets[tradeAssetBox.currentIndex].unitsText) : ""
            font.pixelSize: 13
            color: Theme.overlay0
        }
        DateField { id: tradeDateRow; label: qsTr("Date"); labelWidth: 90 }
        FormRow { id: tradeUnitsRow; label: qsTr("Units"); labelWidth: 90; placeholderText: qsTr("e.g. 12.3456") }
        FormRow { id: tradePriceRow; label: qsTr("Unit price"); labelWidth: 90; placeholderText: qsTr("e.g. 98.50") }
        FormRow { id: tradeFeesRow; label: qsTr("Fees"); labelWidth: 90; placeholderText: qsTr("optional") }
        Text {
            visible: tradeDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: tradeDialog.message
            font.pixelSize: 13
            color: Theme.red
        }

        onSaveClicked: {
            if (controller.addTrade(tradeAssetBox.currentIndex, tradeKindBox.currentIndex === 1, tradeDateRow.text,
                                    tradeUnitsRow.text, tradePriceRow.text, tradeFeesRow.text))
                close()
            else
                message = controller.error
        }
    }

    // ── Update the values: one date, one price for each asset held ────────────
    FormDialog {
        id: pricesDialog
        dialogTitle: qsTr("Update the values")
        saveText: qsTr("Save")
        preferredWidth: 620

        property string message: ""
        property var rows: []
        // The assets with online prices: they are not in `rows`.
        property int onlineCount: 0
        // The text of the price field of each row (same order as rows).
        property var entered: []
        // What "Fill in the online prices" did.
        property string onlineMessage: ""

        // The codes of the linked assets.
        readonly property var onlineSymbols: rows.filter(function (row) { return row.marketSymbol.length > 0 })
            .map(function (row) { return row.marketSymbol })

        // The online prices, in the fields: the user saves them.
        // `prices`: AssetLinkController.pricesReady().
        function fillOnline(prices) {
            var filled = 0
            var missing = []
            var updated = []
            for (var i = 0; i < rows.length; i++) {
                // A price that the user already typed stays.
                var row = Object.assign({}, rows[i])
                row.priceText = entered[i]
                updated.push(row)
                if (onlineSymbols.indexOf(rows[i].marketSymbol) === -1)
                    continue
                var price = prices[rows[i].marketSymbol]
                if (price === undefined) {
                    missing.push(rows[i].name)
                    continue
                }
                row.priceText = controller.priceFieldText(price.price)
                row.onlineDetail = price.detail
                filled++
            }
            // New rows: the fields take their text again.
            entered = updated.map(function (r) { return r.priceText })
            rows = updated
            var parts = [qsTr("%1 online price(s) filled in. Check them, then save.").arg(filled)]
            if (missing.length > 0)
                parts.push(qsTr("No price received for: %1.").arg(missing.join(", ")))
            onlineMessage = parts.join(" ")
        }

        function openNew() {
            message = ""
            onlineMessage = ""
            priceLinks.reset()
            var r = controller.priceRows()
            onlineCount = controller.onlinePriceCount()
            var e = []
            for (var i = 0; i < r.length; i++)
                e.push(r[i].priceText)
            entered = e
            rows = r
            pricesDateRow.text = controller.todayIso()
            open()
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Enter the price of one unit, or the value of the line: the other field follows. "
                + "Leave a price empty to keep the asset out of this update.")
            font.pixelSize: 13
            color: Theme.overlay0
        }
        // The assets that are not in the form.
        Text {
            visible: pricesDialog.onlineCount > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("%1 linked asset(s) follow the prices of %2: they need no update.").arg(pricesDialog.onlineCount)
                .arg(onlineHistory.sourceName)
            font.pixelSize: 13
            color: Theme.subtext0
        }
        DateField { id: pricesDateRow; label: qsTr("Date"); labelWidth: 90 }
        Flow {
            visible: pricesDialog.onlineSymbols.length > 0
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 10
            PillButton {
                text: priceLinks.fetching ? qsTr("Reading %1…").arg(priceLinks.sourceName) : qsTr("Fill in the online prices")
                variant: "neutral"
                fontSize: 14
                enabled: !priceLinks.fetching
                onClicked: {
                    pricesDialog.onlineMessage = ""
                    priceLinks.fetchPrices(pricesDialog.onlineSymbols, pricesDateRow.text, controller.currencyCode)
                }
            }
        }
        Text {
            visible: pricesDialog.onlineMessage.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: pricesDialog.onlineMessage
            font.pixelSize: 13
            color: Theme.subtext0
        }
        Text {
            visible: priceLinks.error.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: priceLinks.error
            font.pixelSize: 13
            color: Theme.red
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text { Layout.fillWidth: true; text: qsTr("Asset"); font.pixelSize: 13; color: Theme.overlay0 }
            Text { Layout.preferredWidth: 140; text: qsTr("Unit price"); font.pixelSize: 13; color: Theme.overlay0 }
            Text { Layout.preferredWidth: 140; text: qsTr("Value of the line"); font.pixelSize: 13; color: Theme.overlay0 }
        }
        Repeater {
            model: pricesDialog.rows
            delegate: RowLayout {
                id: priceRow
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 10

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { text: priceRow.modelData.name; font.pixelSize: 15; color: Theme.text; elide: Text.ElideRight; Layout.fillWidth: true }
                    Text { text: qsTr("%1 unit(s)").arg(priceRow.modelData.unitsText); font.pixelSize: 12; color: Theme.overlay0 }
                    // The online price and the exchange rate that the price comes from.
                    Text {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: priceRow.modelData.onlineDetail ?? ""
                        font.pixelSize: 12
                        color: Theme.subtext0
                    }
                }
                TextField {
                    id: priceField
                    Layout.preferredWidth: 140
                    text: priceRow.modelData.priceText
                    color: Theme.text
                    font.pixelSize: 15
                    background: Rectangle { color: Theme.inputBg; radius: Theme.radiusControl; border.color: priceField.activeFocus ? Theme.blue : Theme.surface1 }
                    onTextChanged: pricesDialog.entered[priceRow.index] = text
                    onTextEdited: valueField.text = controller.valueForPrice(priceRow.modelData.assetIndex, text)
                }
                TextField {
                    id: valueField
                    Layout.preferredWidth: 140
                    text: controller.valueForPrice(priceRow.modelData.assetIndex, priceRow.modelData.priceText)
                    color: Theme.text
                    font.pixelSize: 15
                    background: Rectangle { color: Theme.inputBg; radius: Theme.radiusControl; border.color: valueField.activeFocus ? Theme.blue : Theme.surface1 }
                    onTextEdited: priceField.text = controller.priceForValue(priceRow.modelData.assetIndex, text)
                }
            }
        }
        Text {
            visible: pricesDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: pricesDialog.message
            font.pixelSize: 13
            color: Theme.red
        }

        onSaveClicked: {
            var prices = []
            for (var i = 0; i < pricesDialog.rows.length; i++)
                prices.push({ assetIndex: pricesDialog.rows[i].assetIndex, price: pricesDialog.entered[i] })
            if (controller.setPrices(pricesDateRow.text, prices))
                close()
            else
                message = controller.error
        }
    }

    // The online prices of the form above (AssetLinkController.fetchPrices).
    AssetLinkController {
        id: priceLinks
        // An answer after the form closed changes nothing.
        onPricesReady: (prices) => {
            if (pricesDialog.opened)
                pricesDialog.fillOnline(prices)
        }
    }

    // ── Link an asset to an asset of the market data source ──────────────────
    AssetLinkDialog {
        id: assetLinkDialog
        investments: controller
    }

    // ── Edit an asset: its name and its category ─────────────────────────────
    FormDialog {
        id: renameDialog
        dialogTitle: qsTr("Edit the asset")
        preferredWidth: 400

        property int assetIndex: -1
        property string message: ""
        // The category of the asset when it is not in the list any more
        // (-1 in the box): Save keeps it.
        property string keptCategory: ""

        function openFor(index, name, category) {
            assetIndex = index
            message = ""
            renameRow.text = name
            keptCategory = category
            editCategoryBox.currentIndex = page.assetCategoryIndex(category)
            open()
        }

        FormRow { id: renameRow; label: qsTr("Name"); labelWidth: 70 }
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 70; text: qsTr("Category"); font.pixelSize: 15; color: Theme.overlay0 }
            AddOptionComboBox {
                id: editCategoryBox
                Layout.fillWidth: true
                model: AccountController.assetCategories
                textRole: "name"
                displayText: currentIndex >= 0 ? currentText
                           : (renameDialog.keptCategory.length > 0 ? renameDialog.keptCategory : qsTr("(none)"))
                addText: qsTr("＋ New category…")
                onAddRequested: newAssetCategoryDialog.openWith(qsTr("New asset category"), qsTr("e.g. Bonds"))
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
            var ci = editCategoryBox.currentIndex
            var category = ci >= 0 ? page.assetCategoryName(ci) : renameDialog.keptCategory
            if (controller.renameAsset(renameDialog.assetIndex, renameRow.text)
                    && controller.setAssetCategory(renameDialog.assetIndex, category))
                close()
            else
                message = controller.error
        }
    }

    // The dialog of the "＋ New category…" rows of the two asset forms (#237).
    // A name that is already in the list (AccountController refuses it,
    // case-insensitive) selects that item.
    NewOptionDialog {
        id: newAssetCategoryDialog
        onOptionAccepted: (name) => {
            AccountController.addAssetCategory(name)
            var index = page.assetCategoryIndex(name)
            if (newAssetDialog.opened)
                assetCategoryBox.currentIndex = index
            if (renameDialog.opened)
                editCategoryBox.currentIndex = index
        }
    }

    // ── Import the history: many operations in one step ──────────────────────
    AssetHistoryImportDialog {
        id: historyImportDialog
        investments: controller
        onImported: (summary) => {
            page.openAssetIndex = -1
            page.importMessage = summary
        }
    }

    // ── Remove an asset and its operations ────────────────────────────────────
    ConfirmDialog {
        id: removeAssetDialog
        dialogTitle: qsTr("Remove the asset")

        property int assetIndex: -1

        function openFor(index, name) {
            assetIndex = index
            message = qsTr("Remove \"%1\" and all its operations? The value of the account changes.").arg(name)
            open()
        }

        onConfirmed: {
            page.openAssetIndex = -1
            page.tableMessage = controller.removeAsset(removeAssetDialog.assetIndex) ? "" : controller.error
        }
    }
}
