import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtTest
import FinanceDashboard

// PageHeader and KpiCard in a narrow page (v0.3.3). Before, the buttons of a
// page header went past the right edge of the window, and a KPI value was cut
// by the edge of its card.
Item {
    id: root
    width: 900
    height: 400

    ColumnLayout {
        id: page
        width: root.width
        PageHeader {
            id: header
            title: "Investments"
            ComboBox { width: 220; model: ["PEA Boursorama"] }
            PillButton { text: "＋ New asset"; variant: "neutral" }
            PillButton { text: "Buy / Sell"; variant: "neutral" }
            PillButton { text: "Update the values" }
        }
        // Its button is hidden when the page loads, then shown (an account
        // gets its first asset).
        PageHeader {
            id: lateHeader
            property bool hasAssets: false
            title: "Late buttons"
            PillButton { objectName: "lateButton"; text: "Update the values"; visible: lateHeader.hasAssets }
        }
        KpiCard {
            id: kpi
            Layout.preferredWidth: 150
            label: "Over 12 months"
            value: "+39 706,14 € (+449,6 %)"
            sub: "since 16/12/2025"
        }
    }

    TestCase {
        name: "PageHeader"
        when: windowShown

        function rightEdge(item) {
            return item.mapToItem(root, item.width, 0).x
        }

        function test_wideHeaderKeepsOneLine() {
            root.width = 1200
            tryVerify(() => !header.stacked)
            const trailing = findChild(header, "pageHeaderTrailing")
            // The trailing items end at the right edge of the header.
            tryVerify(() => Math.abs(rightEdge(trailing) - root.width) <= 1)
        }

        function test_narrowHeaderPutsTheButtonsUnderTheTitle() {
            root.width = 500
            tryVerify(() => header.stacked)
            const trailing = findChild(header, "pageHeaderTrailing")
            for (let i = 0; i < trailing.children.length; ++i)
                tryVerify(() => rightEdge(trailing.children[i]) <= root.width + 0.5,
                          1000, "item " + i + " is past the right edge")
            root.width = 900
        }

        function test_buttonShownAfterLoadAppears() {
            const button = findChild(lateHeader, "lateButton")
            verify(!button.visible)
            compare(lateHeader.trailingWidth, 0)
            lateHeader.hasAssets = true
            tryVerify(() => button.visible)
            tryVerify(() => lateHeader.trailingWidth > 0)
        }

        function test_kpiValueStaysInsideItsCard() {
            const value = findChild(kpi, "kpiValue")
            verify(value !== null)
            tryVerify(() => value.contentWidth <= value.width + 0.5)
            verify(value.mapToItem(kpi, value.width, 0).x <= kpi.width)
        }
    }
}
