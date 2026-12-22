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

    // The currency of an online price is not the one of the account: the app
    // converts nothing, so it does not use this price.
    function otherCurrency(currency) {
        return currency.length > 0 && currency !== root.investments.currencyCode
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
        text: qsTr("Search the asset by its name, its code or its ISIN. \"Update the values\" can then fill in its "
            + "online price. Your units, your amounts and your operations stay on this computer: %1 gets only the "
            + "text of the search and the code of the asset.").arg(links.sourceName)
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
            onAccepted: links.search(text)
        }
        PillButton {
            text: qsTr("Search")
            variant: "neutral"
            enabled: searchField.text.trim().length > 0 && !links.searching
            onClicked: links.search(searchField.text)
        }
    }

    Text {
        visible: links.searching || links.checking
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

    // ── The results: a click chooses one ─────────────────────────────────────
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
                objectName: "assetLinkResult" + index
                Layout.fillWidth: true
                implicitHeight: 44
                radius: 4
                color: resultRow.current ? Theme.selectedBg : (resultHover.hovered ? Theme.surfaceHover : "transparent")
                border.color: resultRow.current ? Theme.blue : "transparent"

                RowLayout {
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
                            text: [resultRow.modelData.symbol, resultRow.modelData.kindLabel, resultRow.modelData.exchange]
                                .filter(function (part) { return part.length > 0 }).join("  ·  ")
                            font.pixelSize: 12
                            color: Theme.overlay0
                        }
                    }
                    Text {
                        text: resultRow.modelData.priceText
                        font.pixelSize: 14
                        color: Theme.text
                    }
                }
                HoverHandler { id: resultHover }
                TapHandler { onTapped: links.choose(resultRow.index) }
            }
        }
    }

    // ── The chosen asset: its currency decides if its price can be used ──────
    Text {
        visible: links.ready
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: links.ready ? qsTr("Last price of %1: %2").arg(links.chosen.symbol).arg(links.chosen.priceText) : ""
        font.pixelSize: 14
        color: Theme.text
    }
    Text {
        visible: links.ready && root.otherCurrency(links.chosen.currency)
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: links.ready ? qsTr("Its price is in %1 and this account is in %2. The app converts nothing: you can link the "
            + "asset, but its online price will not be filled in. Another market may have it in %2.")
            .arg(links.chosen.currency).arg(root.investments.currencyCode) : ""
        font.pixelSize: 13
        color: Theme.yellow
    }
    Text {
        visible: links.error.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: links.error
        font.pixelSize: 13
        color: Theme.red
    }

    onSaveClicked: {
        if (links.link(root.asset.id)) {
            root.investments.reload()
            root.close()
        }
    }
}
