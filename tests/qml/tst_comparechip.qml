import QtQuick
import QtTest
import FinanceDashboard

// CompareChip: the legend of the period before, and its switch.
Item {
    width: 300
    height: 100

    CompareChip {
        id: chip
        text: "2025, same dates"
        onToggled: chip.checked = !chip.checked
    }

    TestCase {
        name: "CompareChip"
        when: windowShown

        function test_click_toggles() {
            verify(chip.visible)
            mouseClick(chip)
            compare(chip.checked, false)
            mouseClick(chip)
            compare(chip.checked, true)
        }

        function test_hidden_with_nothing_to_compare() {
            chip.text = ""
            verify(!chip.visible)
            chip.text = "2025, same dates"
        }
    }
}
