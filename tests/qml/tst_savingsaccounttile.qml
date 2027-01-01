import QtQuick
import QtTest
import FinanceDashboard

// SavingsAccountTile: a click anywhere on the tile emits clicked() once, its
// border has the colour of the account, and its last line says what is left
// before the ceiling.
Item {
    id: root
    width: 400
    height: 300

    readonly property var account: ({ name: "Livret A", rateText: "1,70 %", balanceText: "8 900,00 €",
                                      points: [1, 2, 3], periodGainText: "+30,00 € of gains this year", periodGainTone: 1,
                                      ceilingText: "38 %", ceilingShare: 0.38, ceilingLeftText: "14 050 €",
                                      inNetWorth: true })

    SavingsAccountTile {
        id: tile
        x: 20; y: 20
        width: 235
        accent: "#3355cc"
        account: root.account
    }
    // As in the window of the app: it must not take the hover or the click.
    TextSelectionLayer {}

    SignalSpy { id: clicks; target: tile; signalName: "clicked" }

    TestCase {
        name: "SavingsAccountTile"
        when: windowShown

        function init() {
            tile.account = root.account
            clicks.clear()
        }
        function test_click_data() {
            return [
                { tag: "on the name", x: 40, y: 22 },
                { tag: "on the line of the balance", x: 120, y: 85 },
                { tag: "on the last line", x: 40, y: 145 }
            ]
        }
        function test_click(data) {
            mouseClick(tile, data.x, data.y)
            compare(clicks.count, 1)
        }
        function test_border() {
            verify(Qt.colorEqual(tile.border.color, "#3355cc"))
        }
        function test_ceiling_data() {
            return [
                { tag: "room left", ceilingText: "38 %", left: "14 050 €", contains: "14 050 €" },
                { tag: "full", ceilingText: "102 %", left: "", contains: "reached" },
                { tag: "none", ceilingText: "", left: "", contains: "No ceiling" }
            ]
        }
        function test_ceiling(data) {
            tile.account = Object.assign({}, root.account, { ceilingText: data.ceilingText, ceilingLeftText: data.left })
            const line = findChild(tile, "tileCeiling")
            verify(line.text.indexOf(data.contains) >= 0, line.text)
            // Not cut in a narrow tile, or with a wider font: it wraps.
            tile.width = 150
            tryVerify(() => !line.truncated)
            verify(line.y + line.height <= tile.height)
            tile.width = 235
        }
    }
}
