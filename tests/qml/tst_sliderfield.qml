import QtQuick
import QtTest
import FinanceDashboard

// SliderField: a click or a key gives the new value to the page, and the
// slider then follows the value of the page.
Item {
    width: 400
    height: 200

    SliderField {
        id: field
        width: 300
        label: "Payment"
        valueText: String(field.value)
        from: 0
        to: 100
        stepSize: 10
        value: 50
        onMoved: (value) => field.value = value
    }

    SignalSpy { id: spy; target: field; signalName: "moved" }

    TestCase {
        name: "SliderField"
        when: windowShown

        function init() {
            field.value = 50
            spy.clear()
        }

        function test_clickGivesAValueOfTheSteps() {
            const slider = findChild(field, "slider")
            mouseClick(slider, slider.width - 11, slider.height / 2)
            compare(field.value, 100)
            compare(spy.count, 1)
            // Still tied to the value of the page after the click.
            field.value = 20
            compare(slider.value, 20)
        }

        function test_arrowKeysMoveOneStep() {
            const slider = findChild(field, "slider")
            slider.forceActiveFocus()
            keyClick(Qt.Key_Right)
            compare(field.value, 60)
            keyClick(Qt.Key_Left)
            keyClick(Qt.Key_Left)
            compare(field.value, 40)
        }

        function test_bandStaysOnTheGroove() {
            compare(field.placeOf(-50), 0)
            compare(field.placeOf(25), 0.25)
            compare(field.placeOf(500), 1)
        }
    }
}
