import QtQuick
import QtTest
import FinanceDashboard

// AccountCard: a click anywhere on the card emits clicked() once, and the
// border (dark) or the rule (light) follows the cursor.
Item {
    id: root
    width: 400
    height: 200

    AccountCard {
        id: card
        x: 20; y: 20
        width: 200
        account: ({ name: "Joint account", type: "CCP", group: 0, balanceText: "4 726,42 €",
                    changeText: "+306,91 € this month", changeColor: "#a6e3a1", points: [1, 2, 3] })
    }
    // As in the window of the app: it must not take the hover or the click.
    TextSelectionLayer {}

    SignalSpy { id: clicks; target: card; signalName: "clicked" }

    TestCase {
        name: "AccountCard"
        when: windowShown

        function init() {
            Theme.dark = true
            clicks.clear()
            mouseMove(root, 390, 190)
        }
        function cleanupTestCase() { Theme.dark = true }

        function test_click_data() {
            return [
                { tag: "on the name", x: 50, y: 24 },
                { tag: "on an empty place", x: 190, y: 45 },
                { tag: "on the last line", x: 40, y: 98 }
            ]
        }
        function test_click(data) {
            mouseClick(card, data.x, data.y)
            compare(clicks.count, 1)
        }
        function test_click_outside() {
            mouseClick(root, 300, 180)
            compare(clicks.count, 0)
        }
        function test_hover() {
            compare(card.border.color, Theme.surface0)
            mouseMove(card, 100, 60)
            tryVerify(() => Qt.colorEqual(card.border.color, Theme.accent))
            verify(Qt.colorEqual(card.color, Theme.surfaceHover))
            mouseMove(root, 390, 190)
            tryVerify(() => Qt.colorEqual(card.border.color, Theme.surface0))
        }
    }
}
