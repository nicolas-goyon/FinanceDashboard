import QtQuick
import QtTest
import FinanceDashboard

// InfoTip (v0.3.3): the "i" next to the name of a figure. Its tip opens under
// the cursor and on a click, stays inside the window, and the "i" takes no
// click from the card under it. Without a text there is no "i".
Item {
    id: root
    width: 420
    height: 360

    property int cardClicks: 0

    // The card is at the top of the window: no room above the "i".
    KpiCard {
        id: card
        width: 200
        label: "Savings rate"
        value: "12 %"
        info: "The part of the income that you did not spend."
        method: "(income − expenses) ÷ income"
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: root.cardClicks++ }
    }
    KpiCard {
        id: plain
        y: 200
        width: 200
        label: "Plain"
        value: "1"
    }
    InfoLabel {
        id: header
        y: 320
        width: 60
        alignRight: true
        text: "A very long header"
        info: "Text"
    }

    TestCase {
        name: "InfoTip"
        when: windowShown

        function tipOf(item) {
            const queue = [item]
            while (queue.length > 0) {
                const next = queue.shift()
                if (next.method !== undefined && next.opened !== undefined)
                    return next
                for (let i = 0; i < next.children.length; ++i)
                    queue.push(next.children[i])
            }
            return null
        }

        function init() {
            root.cardClicks = 0
            mouseMove(root, 400, 180)
        }

        function test_hoverOpensInsideTheWindow() {
            const tip = tipOf(card)
            verify(tip !== null)
            verify(tip.visible)
            mouseMove(tip, 7, 7)
            tryVerify(() => tip.opened)
            const text = findChild(tip, "infoTipText") || findChild(root.Window.window, "infoTipText")
            if (text !== null) {
                compare(text.text, card.info)
                const top = text.mapToItem(null, 0, 0)
                // Under the "i", so it does not cover it.
                verify(top.y > tip.mapToItem(null, 0, tip.height).y)
                verify(top.x >= 0)
            }
            wait(400)
            verify(tip.opened) // no flicker
            mouseMove(root, 400, 180)
            tryVerify(() => !tip.opened)
        }

        function test_clickDoesNotReachTheCard() {
            mouseClick(tipOf(card), 7, 7)
            compare(root.cardClicks, 0)
            mouseClick(card, 100, card.height - 6)
            compare(root.cardClicks, 1)
        }

        function test_noTextNoIcon() {
            verify(!tipOf(plain).visible)
        }

        // A narrow header cuts its text, not its "i".
        function test_narrowLabelKeepsTheIcon() {
            const tip = tipOf(header)
            verify(tip.visible)
            const x = tip.mapToItem(header, 0, 0).x
            verify(x >= -0.5, "the icon starts at " + x)
            verify(x + tip.width <= header.width)
        }
    }
}
