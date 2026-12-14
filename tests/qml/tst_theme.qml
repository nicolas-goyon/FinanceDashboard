import QtQuick
import QtTest
import FinanceDashboard

// Theme (Settings → Theme): two palettes, Catppuccin Mocha (dark, the
// default) and Latte (light). Theme.adapt() shows a Mocha colour of the data
// (categories, KPI values from C++) as its Latte twin in light mode, and
// leaves any other colour as it is.
TestCase {
    name: "Theme"

    function cleanup() {
        Theme.dark = true
    }

    function test_dark_is_the_default() {
        compare(Theme.dark, true)
        compare(String(Theme.text), "#cdd6f4")
        compare(String(Theme.base), "#1e1e2e")
    }

    function test_light_palette() {
        Theme.dark = false
        compare(String(Theme.text), "#4c4f69")
        compare(String(Theme.base), "#eff1f5")
        compare(String(Theme.green), "#40a02b")
    }

    function test_adapt_in_dark_keeps_the_colour() {
        compare(Theme.adapt("#a6e3a1"), "#a6e3a1")
    }

    function test_adapt_in_light() {
        Theme.dark = false
        compare(Theme.adapt("#a6e3a1"), "#40a02b") // Mocha green → Latte green
        compare(Theme.adapt("#CDD6F4"), "#4c4f69") // case does not matter
        compare(Theme.adapt("#123456"), "#123456") // a colour of the user
        compare(Theme.adapt(""), "")
    }
}
