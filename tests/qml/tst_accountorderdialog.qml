import QtQuick
import QtTest
import FinanceDashboard

// AccountOrderDialog: the arrows move a line, and Save sends the ids in the
// new order.
Item {
    width: 600
    height: 500

    AccountOrderDialog { id: dialog }
    SignalSpy { id: spy; target: dialog; signalName: "orderChosen" }

    TestCase {
        name: "AccountOrderDialog"
        when: windowShown

        function test_move() {
            dialog.openFor([{ id: 7, name: "A", color: "#112233" }, { id: 8, name: "B", color: "#112233" },
                            { id: 9, name: "C", color: "#112233" }])
            tryVerify(() => dialog.opened)
            const up = findChild(dialog.contentItem, "accountOrderUp_2")
            waitForRendering(up)
            mouseClick(up)
            compare(dialog.entries.map((entry) => entry.id).join(), "7,9,8")
            // The first line does not go up.
            verify(!findChild(dialog.contentItem, "accountOrderUp_0").enabled)
            dialog.move(0, 2)
            compare(spy.count, 0)
            dialog.saveClicked()
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0].join(), "9,8,7")
            tryVerify(() => !dialog.visible)
        }
    }
}
