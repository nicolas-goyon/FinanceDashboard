pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── Investments → Update ─────────────────────────────────────────────────────
// The prices of the lines held in every investment account (PriceUpdateController).
//   - Online prices: the linked lines. "Read the prices" reads them from the
//     market data source and saves them (OnlineHistoryController). Each row
//     says its last price, its change since the price before it, and whether
//     it is the price of the last market day.
//   - Typed by hand: the other lines. The user types the price of a unit or
//     the value of the line (the other field follows). The summary shows the
//     new value of the portfolio, and Save writes one price update a line on
//     the date of the form. "Link online" links a line to the source.
//   - The last updates typed by hand.
Item {
    id: page

    signal backRequested()

    PriceUpdateController { id: prices }

    OnlineHistoryController {
        id: onlineHistory
        onUpdated: prices.reload()
    }

    // To link a line: the lines of its account (AssetLinkDialog).
    InvestmentsController {
        id: invest
        onChanged: {
            if (page.linking) {
                page.linking = false
                prices.reload()
                onlineHistory.refresh()
            }
        }
    }
    property bool linking: false

    // What the user typed: { assetId: price text }. The other field of a row
    // follows from it.
    property var entered: ({})
    // "price": the user types the price of a unit; "value": the value of the line.
    property string mode: "price"
    property string message: ""
    property string savedMessage: ""

    readonly property var entries: Object.keys(page.entered).map(function (id) {
        return { assetId: parseInt(id), price: page.entered[id] }
    })
    readonly property var summary: prices.preview(page.entries)

    function setEntered(assetId, text) {
        const copy = Object.assign({}, page.entered)
        if (text.trim().length === 0)
            delete copy[assetId]
        else
            copy[assetId] = text
        page.entered = copy
    }
    function toneColor(tone) {
        return tone > 0 ? Theme.green : (tone < 0 ? Theme.red : Theme.overlay0)
    }

    onVisibleChanged: {
        if (visible) {
            page.entered = ({})
            page.message = ""
            page.savedMessage = ""
            dateField.text = prices.todayIso()
            prices.reload()
            onlineHistory.refresh()
        }
    }
    Component.onCompleted: dateField.text = prices.todayIso()

    // The title of a section: small capitals, and a rule above it.
    component SectionTitle: Text {
        font.pixelSize: 12
        font.bold: true
        font.letterSpacing: 0.8
        color: Theme.subtext0
    }
    component HeaderCell: Text {
        font.pixelSize: 11
        font.letterSpacing: 0.6
        color: Theme.overlay0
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
                title: qsTr("Update the prices")
                showBack: true
                onBackClicked: page.backRequested()

                Text {
                    visible: prices.lastManualDateText.length > 0
                    height: 36
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.StyledText
                    text: qsTr("Last prices typed on <b>%1</b>").arg(prices.lastManualDateText)
                    font.pixelSize: 14
                    color: Theme.overlay0
                }
            }

            EmptyState {
                visible: !prices.hasAccounts
                Layout.fillWidth: true
                message: qsTr("No investment account yet. Give an account the kind \"Investment\" in Accounts "
                    + "→ Manage Accounts.")
            }
            EmptyState {
                visible: prices.hasAccounts && prices.onlineRows.length === 0 && prices.manualRows.length === 0
                Layout.fillWidth: true
                message: qsTr("No line held yet. Add one on the My positions page.")
            }

            RowLayout {
                visible: prices.onlineRows.length > 0 || prices.manualRows.length > 0
                Layout.fillWidth: true
                spacing: 24

                // ── Left: the online prices, then the prices to type ─────────
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 10

                    // ── Online prices ─────────────────────────────────────────
                    ColumnLayout {
                        visible: prices.onlineRows.length > 0
                        Layout.fillWidth: true
                        spacing: 0

                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.sectionRule }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 12
                            Layout.bottomMargin: 8
                            spacing: 10
                            SectionTitle {
                                Layout.fillWidth: true
                                text: qsTr("ONLINE PRICES · %1 LINKED LINE(S)").arg(prices.onlineRows.length)
                            }
                            Text {
                                text: qsTr("%1 of %2 up to date").arg(prices.onlineUpToDate).arg(prices.onlineRows.length)
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }
                            PillButton {
                                objectName: "getOnlinePrices"
                                height: 34
                                fontSize: 14
                                enabled: !onlineHistory.running
                                text: onlineHistory.running ? qsTr("Reading %1…").arg(onlineHistory.sourceName)
                                                            : qsTr("Read the prices")
                                onClicked: onlineHistory.refresh()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 10
                            Layout.rightMargin: 10
                            Layout.bottomMargin: 6
                            spacing: 12
                            HeaderCell { Layout.fillWidth: true; Layout.minimumWidth: 180; text: qsTr("LINE") }
                            HeaderCell { Layout.preferredWidth: 130; text: qsTr("ONLINE CODE") }
                            HeaderCell { Layout.preferredWidth: 110; horizontalAlignment: Text.AlignRight; text: qsTr("LAST PRICE") }
                            HeaderCell { Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight; text: qsTr("CHANGE") }
                            HeaderCell { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: qsTr("VALUE") }
                            HeaderCell { Layout.preferredWidth: 120; text: qsTr("STATE") }
                        }
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.surface0 }

                        Repeater {
                            model: prices.onlineRows
                            delegate: TableRow {
                                id: onlineRow
                                required property var modelData
                                objectName: "onlineRow"
                                striped: false
                                Layout.fillWidth: true
                                implicitHeight: 50
                                Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: Theme.surface0 }

                                RowLayout {
                                    anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                    spacing: 12
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 180
                                        spacing: 1
                                        Text { Layout.fillWidth: true; text: onlineRow.modelData.name; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 14; font.bold: true; color: Theme.text }
                                        Text { Layout.fillWidth: true; text: onlineRow.modelData.subText; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: false
                                        Layout.preferredWidth: 130
                                        spacing: 1
                                        Text { Layout.preferredWidth: 130; text: onlineRow.modelData.symbol; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 13; font.family: Fonts.monospace; color: Theme.text }
                                        Text { Layout.preferredWidth: 130; text: onlineRow.modelData.symbolSub; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: false
                                        Layout.preferredWidth: 110
                                        spacing: 1
                                        Text { Layout.alignment: Qt.AlignRight; text: onlineRow.modelData.priceText; font.pixelSize: 14; font.bold: true; color: Theme.text }
                                        Text { Layout.alignment: Qt.AlignRight; text: onlineRow.modelData.dateText; font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                    Text {
                                        Layout.preferredWidth: 80
                                        horizontalAlignment: Text.AlignRight
                                        text: onlineRow.modelData.changeText
                                        font.pixelSize: 14
                                        color: page.toneColor(onlineRow.modelData.tone)
                                    }
                                    Text {
                                        Layout.preferredWidth: 120
                                        horizontalAlignment: Text.AlignRight
                                        text: onlineRow.modelData.valueText
                                        font.pixelSize: 14
                                        color: Theme.text
                                    }
                                    Row {
                                        Layout.preferredWidth: 120
                                        spacing: 5
                                        Icon {
                                            anchors.verticalCenter: parent.verticalCenter
                                            name: onlineRow.modelData.upToDate ? "check" : "refresh"
                                            size: 13
                                            strokeWidth: 2.2
                                            color: onlineRow.modelData.upToDate ? Theme.green : Theme.yellow
                                        }
                                        Text {
                                            text: onlineRow.modelData.stateText
                                            font.pixelSize: 13
                                            color: onlineRow.modelData.upToDate ? Theme.green : Theme.yellow
                                        }
                                    }
                                }
                            }
                        }
                        // The lines that the source did not give, and why.
                        Repeater {
                            model: onlineHistory.warnings
                            delegate: Text {
                                required property string modelData
                                Layout.fillWidth: true
                                Layout.topMargin: 6
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                                text: "⚠ " + modelData
                                font.pixelSize: 13
                                color: Theme.yellow
                            }
                        }
                        Row {
                            Layout.topMargin: 10
                            spacing: 6
                            Icon { anchors.verticalCenter: parent.verticalCenter; name: "globe"; size: 13; color: Theme.overlay0 }
                            Text {
                                text: qsTr("The prices come from %1 and are saved with each reading. A price in another "
                                    + "currency is converted with the rate of its day.").arg(onlineHistory.sourceName)
                                font.pixelSize: 12
                                color: Theme.overlay0
                            }
                        }
                    }

                    // ── Typed by hand ─────────────────────────────────────────
                    ColumnLayout {
                        visible: prices.manualRows.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: prices.onlineRows.length > 0 ? 16 : 0
                        spacing: 0

                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.sectionRule }
                        Flow {
                            Layout.fillWidth: true
                            Layout.topMargin: 12
                            Layout.bottomMargin: 8
                            spacing: 12
                            SectionTitle {
                                height: 34
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("TO TYPE BY HAND · %1 LINE(S)").arg(prices.manualRows.length)
                            }
                            DateField {
                                id: dateField
                                objectName: "pricesDate"
                                width: 250
                                label: qsTr("Date")
                                labelWidth: 50
                            }
                            Text {
                                height: 34
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("Type")
                                font.pixelSize: 13
                                color: Theme.overlay0
                            }
                            ChipGroup {
                                objectName: "typeMode"
                                topPadding: 4
                                model: [
                                    { value: "price", label: qsTr("the price of a unit") },
                                    { value: "value", label: qsTr("the value of the line") }
                                ]
                                current: page.mode
                                onPicked: (value) => page.mode = value
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 10
                            Layout.rightMargin: 10
                            Layout.bottomMargin: 6
                            spacing: 12
                            HeaderCell { Layout.fillWidth: true; Layout.minimumWidth: 180; text: qsTr("LINE") }
                            HeaderCell { Layout.preferredWidth: 140; horizontalAlignment: Text.AlignRight; text: qsTr("SAVED PRICE") }
                            HeaderCell { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: qsTr("PRICE OF A UNIT") }
                            HeaderCell { Layout.preferredWidth: 120; horizontalAlignment: Text.AlignRight; text: qsTr("VALUE OF THE LINE") }
                            HeaderCell { Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight; text: qsTr("CHANGE") }
                            Item { Layout.preferredWidth: 120 }
                        }
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.surface0 }

                        Repeater {
                            model: prices.manualRows
                            delegate: TableRow {
                                id: manualRow
                                required property var modelData
                                objectName: "manualRow"
                                striped: false
                                Layout.fillWidth: true
                                implicitHeight: 54

                                readonly property string priceText: page.entered[modelData.assetId] || ""
                                readonly property var change: prices.changeFor(modelData.assetId, priceText)

                                Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: Theme.surface0 }

                                RowLayout {
                                    anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                    spacing: 12
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 180
                                        spacing: 1
                                        Text { Layout.fillWidth: true; text: manualRow.modelData.name; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 14; font.bold: true; color: Theme.text }
                                        Text { Layout.fillWidth: true; text: manualRow.modelData.subText; textFormat: Text.PlainText; elide: Text.ElideRight; font.pixelSize: 12; color: Theme.overlay0 }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: false
                                        Layout.preferredWidth: 140
                                        spacing: 1
                                        Text { Layout.alignment: Qt.AlignRight; text: manualRow.modelData.storedPriceText; font.pixelSize: 14; color: Theme.text }
                                        Text {
                                            Layout.alignment: Qt.AlignRight
                                            text: manualRow.modelData.storedDateText
                                            font.pixelSize: 12
                                            color: manualRow.modelData.stale ? Theme.peach : Theme.overlay0
                                        }
                                    }
                                    // The field that the user types in, and the other one,
                                    // which follows (read only).
                                    InputField {
                                        id: priceField
                                        objectName: "manualPrice"
                                        Layout.preferredWidth: 120
                                        horizontalAlignment: Text.AlignRight
                                        readOnly: page.mode !== "price"
                                        opacity: readOnly ? 0.7 : 1
                                        placeholderText: manualRow.modelData.currencySymbol
                                        // The field follows the other one, but not while the user types in it.
                                        Binding on text { value: manualRow.priceText; when: !priceField.activeFocus }
                                        onTextEdited: page.setEntered(manualRow.modelData.assetId, text)
                                    }
                                    InputField {
                                        id: valueField
                                        objectName: "manualValue"
                                        Layout.preferredWidth: 120
                                        horizontalAlignment: Text.AlignRight
                                        readOnly: page.mode !== "value"
                                        opacity: readOnly ? 0.7 : 1
                                        placeholderText: manualRow.modelData.currencySymbol
                                        Binding on text {
                                            value: prices.valueFor(manualRow.modelData.assetId, manualRow.priceText)
                                            when: !valueField.activeFocus
                                        }
                                        onTextEdited: page.setEntered(manualRow.modelData.assetId,
                                                                      prices.priceFor(manualRow.modelData.assetId, text))
                                    }
                                    Text {
                                        Layout.preferredWidth: 80
                                        horizontalAlignment: Text.AlignRight
                                        text: manualRow.change.text
                                        font.pixelSize: 14
                                        color: page.toneColor(manualRow.change.tone)
                                    }
                                    GhostButton {
                                        Layout.preferredWidth: 120
                                        text: qsTr("Link online")
                                        onClicked: {
                                            invest.currentIndex = invest.indexOfAccount(manualRow.modelData.accountId)
                                            const index = invest.indexOfAsset(manualRow.modelData.assetId)
                                            if (index >= 0) {
                                                page.linking = true
                                                linkDialog.openFor(invest.assets[index])
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Row {
                            Layout.topMargin: 10
                            spacing: 6
                            Icon { anchors.verticalCenter: parent.verticalCenter; name: "link"; size: 13; color: Theme.overlay0 }
                            Text {
                                text: qsTr("A line linked to an online price updates with \"Read the prices\".")
                                font.pixelSize: 12
                                color: Theme.overlay0
                            }
                        }
                    }
                }

                // ── Right: the new value, Save, the last updates ─────────────
                ColumnLayout {
                    Layout.preferredWidth: 340
                    Layout.maximumWidth: 340
                    Layout.alignment: Qt.AlignTop
                    spacing: 16

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: summaryColumn.implicitHeight + 32
                        color: Theme.selectedBg
                        radius: Theme.cardRadius
                        Rectangle { visible: Theme.flatCards; anchors { left: parent.left; right: parent.right; top: parent.top } height: 1; color: Theme.sectionRule }

                        ColumnLayout {
                            id: summaryColumn
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
                            spacing: 8

                            SectionTitle { text: qsTr("NEW VALUE OF THE PORTFOLIO") }
                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    objectName: "newValue"
                                    Layout.fillWidth: true
                                    text: page.summary.valueText
                                    font.family: Theme.displayFamily
                                    font.pixelSize: 28
                                    font.bold: true
                                    color: Theme.text
                                    fontSizeMode: Text.HorizontalFit
                                    minimumPixelSize: 16
                                }
                                Text {
                                    visible: page.summary.count > 0
                                    text: page.summary.deltaText
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: page.toneColor(page.summary.tone)
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: qsTr("against the saved prices (%1)").arg(prices.storedValueText)
                                font.pixelSize: 12
                                color: Theme.overlay0
                            }
                            Repeater {
                                model: [
                                    { label: qsTr("Online prices"),
                                      value: qsTr("%1 of %2 up to date").arg(prices.onlineUpToDate).arg(prices.onlineRows.length) },
                                    { label: qsTr("Typed by hand"),
                                      value: qsTr("%1 of %2").arg(page.summary.count).arg(prices.manualRows.length) },
                                    { label: qsTr("Date of the prices"), value: dateField.text }
                                ].filter(function (row, i) { return i !== 0 || prices.onlineRows.length > 0 })
                                delegate: ColumnLayout {
                                    id: summaryRow
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.surface0 }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: summaryRow.modelData.label; font.pixelSize: 13; color: Theme.overlay0 }
                                        Text { text: summaryRow.modelData.value; font.pixelSize: 13; font.bold: true; color: Theme.text }
                                    }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 6
                                spacing: 10
                                PillButton {
                                    Layout.fillWidth: true
                                    height: 36
                                    text: qsTr("Cancel")
                                    variant: "neutral"
                                    fontSize: 14
                                    enabled: page.summary.count > 0
                                    onClicked: {
                                        page.entered = ({})
                                        page.message = ""
                                    }
                                }
                                PillButton {
                                    objectName: "savePrices"
                                    Layout.fillWidth: true
                                    height: 36
                                    text: qsTr("Save %1 price(s)").arg(page.summary.count)
                                    fontSize: 14
                                    enabled: page.summary.count > 0
                                    onClicked: {
                                        const count = page.summary.count
                                        if (prices.save(dateField.text, page.entries)) {
                                            page.entered = ({})
                                            page.message = ""
                                            page.savedMessage = qsTr("%1 price(s) saved.").arg(count)
                                        } else {
                                            page.savedMessage = ""
                                            page.message = prices.error
                                        }
                                    }
                                }
                            }
                            Text {
                                visible: page.message.length > 0
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: page.message
                                font.pixelSize: 13
                                color: Theme.red
                            }
                            Text {
                                visible: page.savedMessage.length > 0
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: page.savedMessage
                                font.pixelSize: 13
                                color: Theme.green
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: qsTr("The charts of Investments use the new prices after the save.")
                                font.pixelSize: 12
                                color: Theme.overlay0
                            }
                        }
                    }

                    // ── The last updates typed by hand ────────────────────────
                    ColumnLayout {
                        visible: prices.history.length > 0
                        Layout.fillWidth: true
                        spacing: 0
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.sectionRule }
                        SectionTitle { Layout.topMargin: 12; Layout.bottomMargin: 6; text: qsTr("PREVIOUS UPDATES") }
                        Repeater {
                            model: prices.history
                            delegate: ColumnLayout {
                                id: historyRow
                                required property var modelData
                                required property int index
                                Layout.fillWidth: true
                                spacing: 2
                                Rectangle { visible: historyRow.index > 0; Layout.fillWidth: true; height: 1; color: Theme.surface0 }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 8
                                    spacing: 8
                                    Icon { name: "pencil"; size: 12; strokeWidth: 2; color: Theme.overlay0 }
                                    Text {
                                        Layout.fillWidth: true
                                        textFormat: Text.StyledText
                                        text: qsTr("<b>%1</b> · by hand").arg(historyRow.modelData.dateText)
                                        font.pixelSize: 13
                                        color: Theme.text
                                    }
                                    Text { text: historyRow.modelData.ageText; font.pixelSize: 12; color: Theme.overlay0 }
                                }
                                Text {
                                    Layout.leftMargin: 20
                                    Layout.bottomMargin: 8
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    text: historyRow.modelData.detailText
                                    font.pixelSize: 12
                                    color: Theme.overlay0
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 8 }
        }
    }

    AssetLinkDialog {
        id: linkDialog
        investments: invest
    }
}
