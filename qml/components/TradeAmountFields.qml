import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ── TradeAmountFields ────────────────────────────────────────────────────────
// The fields of a buy, a sell or a price: the date, the units, the price of a
// unit and the fees. A small button at the right of the price and of the fees
// (as the calendar button of the date) sets their currency: the currency of
// the account, or one other (the dollar for an account in euros). In the other
// currency, the line under the fields shows the exchange rate of the date, and
// price() and fees() give the amounts in the currency of the account
// (TradeAmountController). `totalText` is the total of the operation, for the
// title of the dialog (FormDialog.headerText).
//
//   TradeAmountFields { id: fields; accountCurrency: controller.currencyCode; sell: ... }
//   FormDialog.saveEnabled: fields.canSave
//   controller.addTrade(index, sell, fields.dateText, fields.unitsText, fields.price(), fields.fees())
ColumnLayout {
    id: root
    spacing: 14

    // The code of the currency of the account ("EUR").
    property string accountCurrency: "EUR"
    property bool sell: false
    // A price update: no units and no fees.
    property bool priceOnly: false
    property real labelWidth: 90

    property alias dateText: dateRow.text
    property alias unitsText: unitsRow.text
    property alias priceText: priceRow.text
    property alias feesText: feesRow.text
    // The controller, for the tests.
    readonly property alias amounts: amounts

    // "1 234,56 €", or "" while the units or the price are missing.
    // It reads the currency and the rate too: a call of a function does not
    // follow the changes of the controller by itself.
    readonly property string totalText: {
        amounts.priceCurrency
        amounts.rateText
        return root.priceOnly ? "" : amounts.totalText(unitsRow.text, priceRow.text, feesRow.text, root.sell)
    }
    // False while a converted amount has no exchange rate.
    readonly property bool canSave: amounts.canSave

    // Empty fields, the date, and the currency of the account.
    function reset(dateIso) {
        dateRow.text = dateIso
        unitsRow.text = ""
        priceRow.text = ""
        feesRow.text = ""
        amounts.priceCurrency = root.accountCurrency
    }
    // The price and the fees in the currency of the account.
    function price() { return amounts.inAccount(priceRow.text) }
    function fees() { return amounts.inAccount(feesRow.text) }

    TradeAmountController {
        id: amounts
        accountCurrency: root.accountCurrency
        date: dateRow.text
    }

    // The button of the currency: the symbol of the currency of the price. A
    // click sets the other currency.
    component CurrencyButton: Rectangle {
        id: button
        property real size: 36
        Layout.preferredWidth: size
        Layout.preferredHeight: size
        radius: 4
        color: buttonHover.hovered ? Theme.surfaceHover : Theme.inputBg
        border.color: amounts.converts ? Theme.blue : Theme.surface0

        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Currency: %1").arg(amounts.priceCurrency)
        ToolTip.visible: buttonHover.hovered
        ToolTip.text: qsTr("Amounts in %1. Click for %2.")
            .arg(amounts.priceCurrency)
            .arg(amounts.converts ? amounts.accountCurrency : amounts.otherCurrency)
        ToolTip.delay: 600

        Text {
            anchors.centerIn: parent
            text: amounts.priceSymbol
            font.pixelSize: 15
            font.bold: true
            color: amounts.converts || buttonHover.hovered ? Theme.blue : Theme.subtext0
        }
        HoverHandler { id: buttonHover; cursorShape: Qt.PointingHandCursor }
        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: amounts.priceCurrency = amounts.converts ? amounts.accountCurrency : amounts.otherCurrency
        }
    }

    DateField { id: dateRow; Layout.fillWidth: true; label: qsTr("Date"); labelWidth: root.labelWidth }
    FormRow {
        id: unitsRow
        Layout.fillWidth: true
        visible: !root.priceOnly
        label: qsTr("Units"); labelWidth: root.labelWidth; placeholderText: qsTr("e.g. 12.3456")
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        FormRow {
            id: priceRow
            objectName: "tradePrice"
            Layout.fillWidth: true
            label: qsTr("Unit price"); labelWidth: root.labelWidth; placeholderText: qsTr("e.g. 98.50")
        }
        CurrencyButton { objectName: "tradePriceCurrency"; size: priceRow.field.implicitHeight }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: !root.priceOnly
        spacing: 10
        FormRow {
            id: feesRow
            Layout.fillWidth: true
            label: qsTr("Fees"); labelWidth: root.labelWidth; placeholderText: qsTr("optional")
        }
        CurrencyButton { size: feesRow.field.implicitHeight }
    }
    // The exchange rate of the date, or why there is none.
    Text {
        objectName: "tradeRate"
        visible: amounts.converts
        Layout.fillWidth: true
        Layout.leftMargin: root.labelWidth + 10
        wrapMode: Text.WordWrap
        text: amounts.rateText
        font.pixelSize: 13
        color: amounts.failed ? Theme.red : Theme.overlay0
    }
}
