pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FinanceDashboard

// ── AssetLinkDialog ──────────────────────────────────────────────────────────
// Links an asset of an investment account to an asset of the market data
// source (AssetLinkController): a search, the results, then the currency and
// the price of the chosen one before the link is saved. An asset that has a
// link shows it, with its page on the source and "Remove the link".
//
// The search field starts with the name of the asset, but nothing is sent
// before a click on "Search".
FormDialog {
    id: root
    dialogTitle: qsTr("Link \"%1\" to an online asset").arg(root.asset.name)
    saveText: qsTr("Link")
    saveEnabled: links.ready
    preferredWidth: 600

    // The controller of the page: it reads the assets again after a change.
    required property InvestmentsController investments

    // The row of InvestmentsController.assets.
    property var asset: ({ id: -1, name: "", marketSymbol: "", marketName: "", marketCurrency: "" })

    function openFor(row) {
        root.asset = row
        links.reset()
        searchField.text = row.name
        open()
    }

    // The online price is not in the currency of the account: "Update the
    // values" converts it.
    function otherCurrency(currency) {
        return currency.length > 0 && currency !== root.investments.currencyCode
    }

    // The kind of asset to search, a value of AssetLinkController.kinds.
    property string kind: ""

    function search() {
        links.search(searchField.text, root.kind, root.investments.currencyCode)
    }

    AssetLinkController { id: links }

    // ── The link of today ─────────────────────────────────────────────────────
    ColumnLayout {
        visible: root.asset.marketSymbol.length > 0
        Layout.fillWidth: true
        spacing: 6
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: qsTr("Linked to %1 (%2, %3)").arg(root.asset.marketName).arg(root.asset.marketSymbol)
                .arg(root.asset.marketCurrency)
            font.pixelSize: 15
            color: Theme.text
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GhostButton {
                text: qsTr("Open on %1 ↗").arg(links.sourceName)
                implicitHeight: 28
                onClicked: links.openAssetPage(root.asset.marketSymbol)
            }
            GhostButton {
                text: qsTr("Remove the link")
                variant: "danger"
                implicitHeight: 28
                onClicked: {
                    if (links.unlink(root.asset.id)) {
                        root.investments.reload()
                        root.close()
                    }
                }
            }
        }
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("Search the asset by its name, its code or its ISIN. \The value of the asset then follows its online "
            + "price since your first buy. The prices that you entered come back if you remove the link. Your units, your "
            + "amounts and your operations stay on this computer: %1 gets only the text of the search, the code of the "
            + "asset and the dates of the history.").arg(links.sourceName)
        font.pixelSize: 13
        color: Theme.overlay0
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        InputField {
            id: searchField
            Layout.fillWidth: true
            placeholderText: qsTr("e.g. MSCI World, CW8, LU1681043599")
            onAccepted: root.search()
        }
        PillButton {
            text: qsTr("Search")
            variant: "neutral"
            enabled: searchField.text.trim().length > 0 && !links.searching
            onClicked: root.search()
        }
    }
    ChipGroup {
        Layout.fillWidth: true
        model: links.kinds
        current: root.kind
        onPicked: (value) => {
            // A new kind searches again only after a first search.
            const again = links.searched || links.searching
            root.kind = value
            if (again)
                root.search()
        }
    }

    Text {
        visible: links.searching
        text: qsTr("Reading %1…").arg(links.sourceName)
        font.pixelSize: 13
        color: Theme.overlay0
    }
    Text {
        visible: links.searched && links.results.length === 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("No asset found. Try a shorter name, the code or the ISIN.")
        font.pixelSize: 13
        color: Theme.overlay0
    }

    // The search failed.
    Text {
        visible: links.error.length > 0 && links.results.length === 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: links.error
        font.pixelSize: 13
        color: Theme.red
    }

    // ── The results: a click chooses one ─────────────────────────────────────
    // The list can be long, so the chosen row shows what the choice gives: its
    // price with the currency, the conversion, or why it cannot be linked.
    ColumnLayout {
        visible: links.results.length > 0
        Layout.fillWidth: true
        spacing: 2
        Repeater {
            model: links.results
            delegate: Rectangle {
                id: resultRow
                required property var modelData
                required property int index
                readonly property bool current: links.chosen.symbol === modelData.symbol
                // The prices: a normal search has none before the choice.
                readonly property var prices: current && links.ready ? links.chosen : modelData
                objectName: "assetLinkResult" + index
                Layout.fillWidth: true
                implicitHeight: Math.max(44, resultContent.implicitHeight + 10)
                radius: 4
                color: resultRow.current ? Theme.selectedBg : (resultHover.hovered ? Theme.surfaceHover : "transparent")
                border.color: resultRow.current ? Theme.blue : "transparent"

                RowLayout {
                    id: resultContent
                    anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                    spacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: resultRow.modelData.name
                            font.pixelSize: 14
                            color: Theme.text
                        }
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: [resultRow.modelData.symbol, resultRow.modelData.kindLabel, resultRow.modelData.exchange,
                                resultRow.modelData.unitText, resultRow.prices.sourcePriceText]
                                .filter(function (part) { return part.length > 0 }).join("  ·  ")
                            font.pixelSize: 12
                            color: Theme.overlay0
                        }
                        Text {
                            visible: resultRow.current && text.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                            text: {
                                if (links.checking)
                                    return qsTr("Reading %1…").arg(links.sourceName)
                                if (links.error.length > 0)
                                    return links.error
                                if (links.ready && root.otherCurrency(links.chosen.currency))
                                    return qsTr("Its price is in %1. The app converts it to %2 with the exchange rate of each day.").arg(links.chosen.currency).arg(root.investments.currencyCode)
                                return ""
                            }
                            font.pixelSize: 12
                            color: links.error.length > 0 ? Theme.red : Theme.subtext0
                        }
                    }
                    Text {
                        text: resultRow.prices.priceText
                        font.pixelSize: 14
                        color: Theme.text
                    }
                }
                HoverHandler { id: resultHover }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: links.choose(resultRow.index) }
            }
        }
    }

    onSaveClicked: {
        if (links.link(root.asset.id)) {
            root.investments.reload()
            root.close()
        }
    }
}
