import QtQuick
import QtTest
import FinanceDashboard

// PeriodStepper (v0.3.3): "‹ period ›" in one pill. A click on an arrow sends
// its signal, and an arrow that cannot move sends nothing.
Item {
    id: root
    width: 400
    height: 100

    PeriodStepper {
        id: stepper
        text: "Dec. 26"
        canGoForward: false
    }

    SignalSpy { id: backSpy; target: stepper; signalName: "previousClicked" }
    SignalSpy { id: nextSpy; target: stepper; signalName: "nextClicked" }

    TestCase {
        name: "PeriodStepper"
        when: windowShown

        function arrow(name) {
            return findChild(stepper, name)
        }

        function test_arrows() {
            const back = arrow("previousPeriod")
            const next = arrow("nextPeriod")
            verify(back !== null && next !== null)
            mouseClick(back)
            compare(backSpy.count, 1)
            mouseClick(next)
            compare(nextSpy.count, 0)
            stepper.canGoForward = true
            mouseClick(next)
            compare(nextSpy.count, 1)
        }

        function test_arrowsStayInPlace() {
            const next = arrow("nextPeriod")
            const x = next.x
            stepper.text = "May 26"
            compare(next.x, x)
        }
    }
}
