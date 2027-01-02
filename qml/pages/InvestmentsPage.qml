pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Investments, My positions — PROJECT.md page 4 ────────────────────────────
// The lines held in every investment account, in groups by account (with a
// sub-group for each category when an account holds several), by category,
// or in one list, with a filter by account, by category and by name
// (PositionsController). Each line: units, cost of a unit, last price (online
// or typed), its price over 12 months, value, share of the portfolio and
// unrealized gain. Under the cursor, a line shows Buy and Sell. A click on a
// line opens its page (InvestmentAssetPage). New lines, buys and sells go
// through InvestmentsController, account by account. The prices are on the
// Update tab (InvestmentUpdatePage), the history and its import on the
// History tab (InvestmentHistoryPage).
// The view "Gains of the year" shows, with the same filters, what the units held
// at the start of a year gained and what the units bought during it gained.

Item {
    id: page

    // A line was chosen: its page (InvestmentAssetPage).
    signal assetRequested(int assetId)
    // "Update": the prices. "History": the operations, and their import.
    signal updateRequested()
    signal historyRequested()

    // The typed prices older than a week, on the button "Update".
    property int duePrices: 0

    // Shows the lines of one account only (a card of the Overview). The other
    // filters are cleared: they could hide its lines.
    function showAccount(accountId) {
        positions.search = ""
        positions.category = ""
        positions.accountId = accountId
        page.showsYear = false
    }

    PositionsController { id: positions }

    // The view of the page: the lines of today, or the gains of a year.
    property bool showsYear: false
    readonly property bool yearVisible: page.showsYear && positions.years.length > 0
    readonly property var yearColumns: {
        var columns = [
            { title: qsTr("Line"), role: "name", width: 0 },
            { title: qsTr("Value on 1 Jan."), role: "startText", width: 130, align: "right", muted: true },
            { title: qsTr("Its gain"), role: "heldText", width: 180, align: "right", toneRole: "heldTone",
              info: qsTr("What the units held at the start of the year gained since then.") },
            { title: qsTr("Bought in %1").arg(positions.year), role: "boughtText", width: 130, align: "right", muted: true },
            { title: qsTr("Its gain"), role: "boughtGainText", width: 180, align: "right", toneRole: "boughtTone",
              info: qsTr("What the units bought during the year gained since you bought them.") }
        ]
        if (positions.yearHasSells)
            columns.push({ title: qsTr("Sold"), role: "soldText", width: 120, align: "right", muted: true,
                           info: qsTr("What the sells of the year gave, after the fees. A sell takes the oldest units first.") })
        columns.push({ title: qsTr("Total gain"), role: "gainText", width: 180, align: "right", toneRole: "tone", bold: true })
        columns.push({ title: qsTr("Value at the end"), role: "valueText", width: 130, align: "right",
                       info: qsTr("The value today, or on 31 December of a past year.") })
        return columns
    }

    // The lines of one account: new line, buy, sell.
    InvestmentsController {
        id: controller
        onChanged: positions.reload()
    }

    // The online prices of the linked assets. A new line or a new buy can
    // change the dates to read.
    OnlineHistoryController {
        id: onlineHistory
        onUpdated: positions.reload()
    }

    // A new or changed account (the "＋ … account" buttons): read the data again,
    // so that the new account shows at once.
    Connections {
        target: AccountController
        function onAccountsChanged() {
            if (page.visible) {
                controller.reload()
                positions.reload()
            }
        }
    }

    // The page stays loaded in the StackLayout: read the data again each time
    // it is shown.
    onVisibleChanged: {
        if (visible) {
            controller.reload()
            positions.reload()
            onlineHistory.refresh()
        }
    }

    // The colours of the badges of the lines and of the dots of the groups.
    readonly property var palette: [Theme.blue, Theme.peach, Theme.green, Theme.mauve, Theme.yellow,
                                    Theme.groupSavings, Theme.red]
    function colorAt(index) {
        return page.palette[index % page.palette.length]
    }
    function toneColor(tone) {
        return tone > 0 ? Theme.green : (tone < 0 ? Theme.red : Theme.text)
    }

    // The asset categories (AccountController.assetCategories): the name at
    // `index` ("" for -1), and the index of `name` (-1 when it is not there).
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
    // The index of `value` in `options` ([{ value, label }]), 0 when it is not there.
    function optionIndex(options, value) {
        for (var i = 0; i < options.length; ++i)
            if (options[i].value === value)
                return i
        return 0
    }

    // The account of the forms: the account of the filter, else the current one.
    function selectFilterAccount() {
        if (positions.accountId >= 0)
            controller.currentIndex = controller.indexOfAccount(positions.accountId)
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
                title: qsTr("My positions")

                Text {
                    visible: positions.hasLines
                    height: 36
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.StyledText
                    text: qsTr("Value <b>%1</b>").arg(positions.totalText)
                        + (positions.priceDateText.length > 0 ? "  ·  " + qsTr("prices of %1").arg(positions.priceDateText) : "")
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
                PillButton {
                    objectName: "positionsUpdate"
                    visible: positions.hasAccounts
                    height: 36
                    text: page.duePrices > 0 ? qsTr("Update (%1)").arg(page.duePrices) : qsTr("Update")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.updateRequested()
                }
                PillButton {
                    objectName: "positionsHistory"
                    visible: positions.hasAccounts
                    height: 36
                    text: qsTr("History")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: page.historyRequested()
                }
            }

            EmptyState {
                visible: !positions.hasAccounts
                Layout.fillWidth: true
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts "
                    + "→ Manage Accounts.")
            }

            ChipGroup {
                objectName: "positionsView"
                visible: positions.years.length > 0
                Layout.fillWidth: true
                model: [
                    { value: false, label: qsTr("My lines") },
                    { value: true, label: qsTr("Gains of the year") }
                ]
                current: page.showsYear
                onPicked: (value) => page.showsYear = value
            }

            // ── The filters (left), and the actions (right) ───────────────────
            // A narrow window puts the actions under the filters.
            GridLayout {
                visible: positions.hasAccounts
                Layout.fillWidth: true
                // The filters take about 910 px (4 fields and their spacings).
                columns: 910 + columnSpacing + actionFlow.implicitWidth > width ? 1 : 2
                columnSpacing: 20
                rowSpacing: 10
            Flow {
                id: filterFlow
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 10

                InputField {
                    objectName: "positionsSearch"
                    width: 240
                    visible: positions.hasLines || page.yearVisible
                    placeholderText: qsTr("Name, code…")
                    text: positions.search
                    onTextEdited: positions.search = text
                }
                SelectBox {
                    objectName: "positionsAccount"
                    visible: positions.accountOptions.length > 2
                    width: 210
                    model: positions.accountOptions
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: page.optionIndex(positions.accountOptions, positions.accountId)
                    displayText: qsTr("Account: %1").arg(currentText)
                    onActivated: positions.accountId = currentValue
                }
                SelectBox {
                    objectName: "positionsCategory"
                    visible: positions.categoryOptions.length > 2
                    width: 210
                    model: positions.categoryOptions
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: page.optionIndex(positions.categoryOptions, positions.category)
                    displayText: qsTr("Category: %1").arg(currentText)
                    onActivated: positions.category = currentValue
                }
                SelectBox {
                    objectName: "positionsGroupBy"
                    visible: positions.hasLines && !page.yearVisible
                    width: 220
                    model: [
                        { value: "account", label: qsTr("account") },
                        { value: "category", label: qsTr("category") },
                        { value: "none", label: qsTr("nothing") }
                    ]
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: page.optionIndex(model, positions.groupBy)
                    displayText: qsTr("Group by: %1").arg(currentText)
                    onActivated: positions.groupBy = currentValue
                }
                SelectBox {
                    objectName: "positionsYear"
                    visible: page.yearVisible
                    width: 160
                    model: positions.years
                    currentIndex: Math.max(0, positions.years.indexOf(String(positions.year)))
                    displayText: qsTr("Year: %1").arg(currentText)
                    onActivated: positions.year = Number(currentText)
                }
            }
            Row {
                id: actionFlow
                Layout.alignment: Qt.AlignRight | Qt.AlignTop
                Layout.preferredWidth: implicitWidth
                spacing: 10
                layoutDirection: Qt.RightToLeft

                PillButton {
                    objectName: "positionsSell"
                    visible: positions.hasLines
                    text: qsTr("Sell")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: {
                        page.selectFilterAccount()
                        tradeDialog.openFor(-1, true)
                    }
                }
                PillButton {
                    objectName: "positionsBuy"
                    visible: positions.hasLines
                    text: qsTr("Buy")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: {
                        page.selectFilterAccount()
                        tradeDialog.openFor(-1, false)
                    }
                }
                PillButton {
                    objectName: "positionsNewLine"
                    text: qsTr("＋ Line")
                    variant: "neutral"
                    fontSize: 14
                    onClicked: {
                        page.selectFilterAccount()
                        newAssetDialog.openNew()
                    }
                }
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

            EmptyState {
                visible: positions.hasAccounts && !positions.hasLines && !page.yearVisible
                Layout.fillWidth: true
                message: qsTr("No line yet. Add the first one with \"＋ Line\": its name, and the units that you "
                    + "bought. Or import the history of an account.")
            }
            Text {
                visible: page.yearVisible ? positions.yearRows.length === 0
                                          : positions.hasLines && positions.rows.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("No line matches the filters.")
                font.pixelSize: 14
                color: Theme.overlay0
            }

            // ── The gains of the year: old and new units ──────────────────────
            // One line of cards for each currency.
            Repeater {
                model: page.yearVisible ? positions.yearKpis : []
                delegate: KpiGrid {
                    required property var modelData
                    objectName: "yearKpis"
                    Layout.fillWidth: true
                    minimumCardWidth: 260
                    kpis: modelData
                }
            }
            Text {
                visible: page.yearVisible && text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: positions.yearWarning
                font.pixelSize: 13
                color: Theme.yellow
            }
            DataTable {
                objectName: "yearTable"
                visible: page.yearVisible && positions.yearRows.length > 0
                Layout.fillWidth: true
                columns: page.yearColumns
                rows: positions.yearRows
                boldRole: "isTotal"
                clickable: true
                onRowClicked: (index, row) => {
                    if (!row.isTotal)
                        page.assetRequested(row.assetId)
                }
            }

            // ── The table ─────────────────────────────────────────────────────
            // The columns need about 1 300 px: a narrow window scrolls them
            // sideways (TableScrollView), as the other tables.
            TableScrollView {
                id: positionsScroll
                visible: positions.rows.length > 0 && !page.yearVisible
                Layout.fillWidth: true
                Layout.preferredWidth: 0
                Layout.preferredHeight: positionsTable.implicitHeight
                    + (positionsScroll.ScrollBar.horizontal.visible ? positionsScroll.ScrollBar.horizontal.height : 0)
                ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                ScrollBar.horizontal.policy: positionsTable.columnsWidth > positionsScroll.availableWidth
                    ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                contentWidth: positionsTable.width
                contentHeight: positionsTable.implicitHeight

                ColumnLayout {
                    id: positionsTable
                    // The widths of the columns: line 230 (and more), 100 + 110 + 120 + 84
                    // + 130 + 110 + 170 + 170 = 1224, 8 spacings of 12 and the 10 + 10
                    // margins of a row. Keep them equal to the widths below.
                    readonly property real columnsWidth: 1224 + 8 * 12 + 20
                    Binding on width { value: Math.max(positionsScroll.availableWidth, positionsTable.columnsWidth); delayed: true }
                    spacing: 0

                    // Header
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 10
                        Layout.rightMargin: 10
                        Layout.bottomMargin: 8
                        spacing: 12
                        Text { Layout.fillWidth: true; Layout.minimumWidth: 230; text: qsTr("LINE"); font.pixelSize: 12; font.letterSpacing: 0.6; color: Theme.overlay0 }
                        Text { Layout.preferredWidth: 100; horizontalAlignment: Text.AlignRight; text: qsTr("UNITS"); font.pixelSize: 12; font.letterSpacing: 0.6; color: Theme.overlay0 }
                        InfoLabel {
                            Layout.preferredWidth: 110
                            Layout.maximumWidth: 110
                            alignRight: true
                            text: qsTr("COST OF A UNIT")
                            font.pixelSize: 12
                            font.letterSpacing: 0.6
                            info: qsTr("What a unit cost you on average. You gain when the price is above it.")
                            method: qsTr("cost of the units held, with the buying fees ÷ units held. A sell does not change it.")
                        }
                        Text { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: qsTr("LAST PRICE"); font.pixelSize: 12; font.letterSpacing: 0.6; color: Theme.overlay0 }
                        Text { Layout.preferredWidth: 84; horizontalAlignment: Text.AlignHCenter; text: qsTr("12 MONTHS"); font.pixelSize: 12; font.letterSpacing: 0.6; color: Theme.overlay0 }
                        Text { Layout.preferredWidth: 130; horizontalAlignment: Text.AlignRight; text: qsTr("VALUE"); font.pixelSize: 12; font.letterSpacing: 0.6; color: Theme.overlay0 }
                        InfoLabel {
                            Layout.preferredWidth: 110
                            Layout.maximumWidth: 110
                            alignRight: true
                            text: qsTr("WEIGHT")
                            font.pixelSize: 12
                            font.letterSpacing: 0.6
                            info: qsTr("How much the line counts in the portfolio: your investment accounts in the same currency.")
                            method: qsTr("value of the line ÷ value of the portfolio.")
                        }
                        InfoLabel {
                            Layout.preferredWidth: 170
                            Layout.maximumWidth: 170
                            alignRight: true
                            text: qsTr("UNREALIZED GAIN")
                            font.pixelSize: 12
                            font.letterSpacing: 0.6
                            info: qsTr("What you would gain or lose if you sold the line at the last known price, before fees and taxes.")
                            method: qsTr("value − cost of the units held, with the buying fees. In %: gain ÷ this cost.")
                        }
                        Item { Layout.preferredWidth: 170 }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.surface0 }

                    Repeater {
                        model: positions.rows
                        delegate: Loader {
                            id: rowLoader
                            required property var modelData
                            Layout.fillWidth: true
                            sourceComponent: modelData.type === "group" ? groupRow
                                           : modelData.type === "subgroup" ? subgroupRow : lineRow

                            // ── A group: its account or category, and its totals ──
                            Component {
                                id: groupRow
                                Item {
                                    implicitHeight: 40
                                    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: Theme.surface0 }
                                    RowLayout {
                                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                        spacing: 12
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 230
                                            spacing: 10
                                            Rectangle {
                                                width: 8; height: 8; radius: Theme.dark ? 4 : 1
                                                color: page.colorAt(rowLoader.modelData.colorIndex)
                                            }
                                            Text {
                                                text: rowLoader.modelData.label
                                                textFormat: Text.PlainText
                                                font.pixelSize: 14
                                                font.bold: true
                                                color: Theme.text
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: rowLoader.modelData.countText
                                                font.pixelSize: 13
                                                color: Theme.overlay0
                                            }
                                        }
                                        Item { Layout.preferredWidth: 100 + 110 + 120 + 84 + 3 * 12 }
                                        Text {
                                            Layout.preferredWidth: 130
                                            horizontalAlignment: Text.AlignRight
                                            text: rowLoader.modelData.valueText
                                            font.pixelSize: 14
                                            font.bold: true
                                            color: Theme.text
                                        }
                                        Text {
                                            Layout.preferredWidth: 110
                                            horizontalAlignment: Text.AlignRight
                                            text: rowLoader.modelData.weightText
                                            font.pixelSize: 14
                                            font.bold: true
                                            color: Theme.text
                                        }
                                        Text {
                                            Layout.preferredWidth: 170
                                            horizontalAlignment: Text.AlignRight
                                            text: rowLoader.modelData.gainText
                                            font.pixelSize: 14
                                            font.bold: true
                                            color: page.toneColor(rowLoader.modelData.tone)
                                        }
                                        Item { Layout.preferredWidth: 170 }
                                    }
                                }
                            }

                            // ── A category in an account (with lines of several
                            // categories): its name and its totals, smaller ──
                            Component {
                                id: subgroupRow
                                Rectangle {
                                    objectName: "positionSubgroup"
                                    implicitHeight: 32
                                    color: Theme.mantle
                                    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: Theme.surface0 }
                                    RowLayout {
                                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                        spacing: 12
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 230
                                            spacing: 8
                                            Text {
                                                text: rowLoader.modelData.label.toUpperCase()
                                                textFormat: Text.PlainText
                                                font.pixelSize: 11
                                                font.bold: true
                                                font.letterSpacing: 0.6
                                                color: Theme.subtext0
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: rowLoader.modelData.countText
                                                font.pixelSize: 12
                                                color: Theme.overlay0
                                            }
                                        }
                                        Item { Layout.preferredWidth: 100 + 110 + 120 + 84 + 3 * 12 }
                                        Text {
                                            Layout.preferredWidth: 130
                                            horizontalAlignment: Text.AlignRight
                                            text: rowLoader.modelData.valueText
                                            font.pixelSize: 13
                                            color: Theme.subtext0
                                        }
                                        Text {
                                            Layout.preferredWidth: 110
                                            horizontalAlignment: Text.AlignRight
                                            text: rowLoader.modelData.weightText
                                            font.pixelSize: 13
                                            color: Theme.subtext0
                                        }
                                        Text {
                                            Layout.preferredWidth: 170
                                            horizontalAlignment: Text.AlignRight
                                            text: rowLoader.modelData.gainText
                                            font.pixelSize: 13
                                            color: page.toneColor(rowLoader.modelData.tone)
                                        }
                                        Item { Layout.preferredWidth: 170 }
                                    }
                                }
                            }

                            // ── A line ──────────────────────────────────────────
                            Component {
                                id: lineRow
                                TableRow {
                                    id: line
                                    objectName: "positionRow"
                                    striped: false
                                    implicitHeight: 52
                                    readonly property var row: rowLoader.modelData

                                    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: Theme.surface0 }
                                    // A click on the line opens its page; the buttons take their own clicks.
                                    TapHandler { onTapped: page.assetRequested(line.row.assetId) }
                                    HoverHandler { cursorShape: Qt.PointingHandCursor }

                                    RowLayout {
                                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                        spacing: 12

                                        // The badge, the name, and the category and code under it.
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 230
                                            spacing: 10
                                            Rectangle {
                                                width: 26; height: 26
                                                radius: Theme.dark ? 6 : 2
                                                color: page.colorAt(line.row.colorIndex)
                                                Text {
                                                    anchors.centerIn: parent
                                                    text: line.row.initials
                                                    font.pixelSize: 11
                                                    font.bold: true
                                                    color: Theme.textOnAccent
                                                }
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                Text {
                                                    objectName: "positionName"
                                                    Layout.fillWidth: true
                                                    text: line.row.name
                                                    textFormat: Text.PlainText
                                                    elide: Text.ElideRight
                                                    font.pixelSize: 14
                                                    font.bold: true
                                                    color: Theme.text
                                                }
                                                Text {
                                                    visible: text.length > 0
                                                    Layout.fillWidth: true
                                                    text: line.row.subText
                                                    textFormat: Text.PlainText
                                                    elide: Text.ElideRight
                                                    font.pixelSize: 12
                                                    color: Theme.overlay0
                                                }
                                            }
                                        }
                                        Text {
                                            Layout.preferredWidth: 100
                                            horizontalAlignment: Text.AlignRight
                                            text: line.row.unitsText
                                            font.pixelSize: 14
                                            color: Theme.text
                                        }
                                        Text {
                                            Layout.preferredWidth: 110
                                            horizontalAlignment: Text.AlignRight
                                            text: line.row.averageCostText
                                            font.pixelSize: 14
                                            color: Theme.subtext0
                                        }
                                        // The last price, and its day: online (globe) or typed (pencil),
                                        // in orange when it is older than a week.
                                        ColumnLayout {
                                            Layout.fillWidth: false
                                            Layout.preferredWidth: 120
                                            spacing: 1
                                            Text {
                                                Layout.alignment: Qt.AlignRight
                                                text: line.row.priceText
                                                font.pixelSize: 14
                                                color: Theme.text
                                            }
                                            Row {
                                                Layout.alignment: Qt.AlignRight
                                                spacing: 4
                                                visible: line.row.priceDateText.length > 0
                                                Icon {
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    name: line.row.online ? "globe" : "pencil"
                                                    size: 11
                                                    strokeWidth: 2
                                                    color: line.row.stale ? Theme.peach : Theme.overlay0
                                                }
                                                Text {
                                                    text: line.row.priceDateText
                                                    font.pixelSize: 12
                                                    color: line.row.stale ? Theme.peach : Theme.overlay0
                                                }
                                            }
                                        }
                                        Sparkline {
                                            Layout.preferredWidth: 84
                                            Layout.preferredHeight: 24
                                            values: line.row.spark
                                            color: line.row.sparkTone < 0 ? Theme.red : Theme.green
                                        }
                                        Text {
                                            Layout.preferredWidth: 130
                                            horizontalAlignment: Text.AlignRight
                                            text: line.row.valueText
                                            font.pixelSize: 14
                                            font.bold: true
                                            color: Theme.text
                                        }
                                        // The share of the portfolio: a bar and its percent.
                                        RowLayout {
                                            Layout.fillWidth: false
                                            Layout.preferredWidth: 110
                                            spacing: 8
                                            Item { Layout.fillWidth: true }
                                            Rectangle {
                                                width: 46; height: 4
                                                radius: 2
                                                color: Theme.surface0
                                                Rectangle {
                                                    width: Math.max(2, parent.width * Math.min(1, line.row.weight))
                                                    height: parent.height
                                                    radius: 2
                                                    color: Theme.overlay0
                                                }
                                            }
                                            Text {
                                                Layout.preferredWidth: 40
                                                horizontalAlignment: Text.AlignRight
                                                text: line.row.weightText
                                                font.pixelSize: 14
                                                color: Theme.text
                                            }
                                        }
                                        Text {
                                            Layout.preferredWidth: 170
                                            horizontalAlignment: Text.AlignRight
                                            text: line.row.gainText
                                            font.pixelSize: 14
                                            color: page.toneColor(line.row.tone)
                                        }
                                        // Under the cursor: Buy, Sell. The arrow opens the page of the line.
                                        Row {
                                            Layout.preferredWidth: 170
                                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                            layoutDirection: Qt.RightToLeft
                                            spacing: 6
                                            Rectangle {
                                                objectName: "openPosition"
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: 26; height: 26; radius: 13
                                                color: line.hovered ? Theme.base : "transparent"
                                                border.color: line.hovered ? Theme.surface1 : "transparent"
                                                Icon {
                                                    anchors.centerIn: parent
                                                    name: "chevronRight"
                                                    size: 14
                                                    color: line.hovered ? Theme.text : Theme.overlay0
                                                }
                                            }
                                            PillButton {
                                                objectName: "sellPosition"
                                                visible: line.hovered
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: qsTr("Sell")
                                                variant: "neutral"
                                                bold: false
                                                fontSize: 13
                                                horizontalPadding: 12
                                                onClicked: {
                                                    controller.currentIndex = controller.indexOfAccount(line.row.accountId)
                                                    tradeDialog.openFor(line.row.assetId, true)
                                                }
                                            }
                                            PillButton {
                                                objectName: "buyPosition"
                                                visible: line.hovered
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: qsTr("Buy")
                                                variant: "neutral"
                                                bold: false
                                                fontSize: 13
                                                horizontalPadding: 12
                                                onClicked: {
                                                    controller.currentIndex = controller.indexOfAccount(line.row.accountId)
                                                    tradeDialog.openFor(line.row.assetId, false)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── The key of the table ──────────────────────────────────────────
            Flow {
                visible: positions.rows.length > 0 && !page.yearVisible
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 28
                Text {
                    textFormat: Text.StyledText
                    text: qsTr("<b>Line</b>: a click opens its page. Under the cursor: Buy and Sell.")
                    font.pixelSize: 12
                    color: Theme.overlay0
                }
                Row {
                    spacing: 4
                    Text { textFormat: Text.StyledText; text: qsTr("<b>Last price</b>:"); font.pixelSize: 12; color: Theme.overlay0 }
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "globe"; size: 11; strokeWidth: 2; color: Theme.overlay0 }
                    Text { text: qsTr("online ·"); font.pixelSize: 12; color: Theme.overlay0 }
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "pencil"; size: 11; strokeWidth: 2; color: Theme.overlay0 }
                    Text { text: qsTr("typed (in orange after 7 days)"); font.pixelSize: 12; color: Theme.overlay0 }
                }
                Text {
                    textFormat: Text.StyledText
                    text: qsTr("<b>Weight</b>: share of the portfolio (accounts in the same currency).")
                    font.pixelSize: 12
                    color: Theme.overlay0
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    // ── New line: its account, its name and its first buy ─────────────────────
    FormDialog {
        id: newAssetDialog
        dialogTitle: qsTr("New line")
        saveText: qsTr("Add")
        preferredWidth: 440
        headerText: assetFields.totalText.length > 0 ? qsTr("Total: %1").arg(assetFields.totalText) : ""
        saveEnabled: assetFields.canSave

        property string message: ""

        function openNew() {
            message = ""
            assetNameRow.text = ""
            assetFields.reset(controller.todayIso())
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
        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 90; text: qsTr("Account"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                objectName: "newLineAccount"
                Layout.fillWidth: true
                model: controller.accountNames
                currentIndex: controller.currentIndex
                onActivated: controller.currentIndex = currentIndex
            }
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
        TradeAmountFields {
            id: assetFields
            Layout.fillWidth: true
            accountCurrency: controller.currencyCode
        }
        Text {
            visible: newAssetDialog.message.length > 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: newAssetDialog.message
            font.pixelSize: 13
            color: Theme.red
        }

        onSaveClicked: {
            if (controller.addAsset(assetNameRow.text, assetFields.dateText, assetFields.unitsText,
                                    assetFields.price(), assetFields.fees(),
                                    page.assetCategoryName(assetCategoryBox.currentIndex))) {
                close()
                onlineHistory.refresh()
            } else {
                message = controller.error
            }
        }
    }

    // ── Buy or sell units of a line ───────────────────────────────────────────
    FormDialog {
        id: tradeDialog
        dialogTitle: tradeKindBox.currentIndex === 1 ? qsTr("Sell") : qsTr("Buy")
        saveText: qsTr("Save")
        preferredWidth: 440
        headerText: tradeFields.totalText.length > 0 ? qsTr("Total: %1").arg(tradeFields.totalText) : ""
        saveEnabled: tradeFields.canSave

        property string message: ""

        // `assetId`: the line (-1: the first line of the account).
        function openFor(assetId, sell) {
            message = ""
            tradeAssetBox.currentIndex = assetId >= 0 ? Math.max(0, controller.indexOfAsset(assetId)) : 0
            tradeKindBox.currentIndex = sell ? 1 : 0
            tradeFields.reset(controller.todayIso())
            open()
        }

        RowLayout {
            spacing: 10
            Text { Layout.preferredWidth: 90; text: qsTr("Account"); font.pixelSize: 15; color: Theme.overlay0 }
            SelectBox {
                objectName: "tradeAccount"
                Layout.fillWidth: true
                model: controller.accountNames
                currentIndex: controller.currentIndex
                onActivated: {
                    controller.currentIndex = currentIndex
                    tradeAssetBox.currentIndex = 0
                }
            }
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
        TradeAmountFields {
            id: tradeFields
            Layout.fillWidth: true
            accountCurrency: controller.currencyCode
            sell: tradeKindBox.currentIndex === 1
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
            if (controller.addTrade(tradeAssetBox.currentIndex, tradeKindBox.currentIndex === 1, tradeFields.dateText,
                                    tradeFields.unitsText, tradeFields.price(), tradeFields.fees())) {
                close()
                onlineHistory.refresh()
            } else {
                message = controller.error
            }
        }
    }

    // The dialog of the "＋ New category…" row of the new line (#237). A name
    // that is already in the list (AccountController refuses it,
    // case-insensitive) selects that item.
    NewOptionDialog {
        id: newAssetCategoryDialog
        onOptionAccepted: (name) => {
            AccountController.addAssetCategory(name)
            assetCategoryBox.currentIndex = page.assetCategoryIndex(name)
        }
    }
}
