import QtQuick
import QtTest
import FinanceDashboard

// Theme (Settings → Theme): two palettes, dark (the default, Orbite) and
// light (Carnet), both new in v0.3.3. Theme.adapt() shows a Catppuccin Mocha colour of the data
// (categories, KPI values from C++) as its twin of the current palette, and
// leaves any other colour as it is.
TestCase {
    name: "Theme"

    function cleanup() {
        Theme.dark = true
    }

    // Relative luminance and contrast ratio (WCAG 2.1).
    function luminance(c) {
        function channel(v) { return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) }
        return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b)
    }
    function contrast(a, b) {
        const la = luminance(a), lb = luminance(b)
        return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05)
    }

    function test_dark_is_the_default() {
        compare(Theme.dark, true)
        compare(String(Theme.text), "#f3f2f7")
        compare(String(Theme.base), "#15161d")
    }

    function test_light_palette() {
        Theme.dark = false
        compare(String(Theme.text), "#1f1d1a")
        compare(String(Theme.base), "#fffefb")
        compare(String(Theme.green), "#1e7f55")
    }

    // The complaint of v0.3.2: the planes and the borders were hard to tell
    // apart, and the secondary text was under 4.5:1.
    function test_contrast_in_both_palettes_data() {
        return [ { tag: "dark", dark: true }, { tag: "light", dark: false } ]
    }
    function test_contrast_in_both_palettes(data) {
        Theme.dark = data.dark
        for (const bg of [Theme.base, Theme.crust, Theme.sidebarBg, Theme.elevatedBg]) {
            verify(contrast(Theme.text, bg) >= 4.5)
            verify(contrast(Theme.subtext0, bg) >= 4.5)
            verify(contrast(Theme.overlay0, bg) >= 4.5, "secondary text on " + bg)
        }
        for (const fg of [Theme.green, Theme.red, Theme.yellow, Theme.blue])
            verify(contrast(fg, Theme.base) >= 4.5, fg + " on a card")
        verify(contrast(Theme.blue, Theme.selectedBg) >= 4.5)
        verify(contrast(Theme.textOnAccent, Theme.accent) >= 4.5)
        verify(contrast(Theme.surface1, Theme.base) >= 3, "strong border on a card")
    }

    function test_adapt_in_dark() {
        compare(Theme.adapt("#a6e3a1"), "#3dd68c") // Mocha green → dark green
        compare(Theme.adapt("#f5e0dc"), "#f5e0dc") // rosewater keeps its hue
    }

    function test_adapt_in_light() {
        Theme.dark = false
        compare(Theme.adapt("#a6e3a1"), "#1e7f55") // Mocha green → light green
        compare(Theme.adapt("#CDD6F4"), "#1f1d1a") // case does not matter
        compare(Theme.adapt("#123456"), "#123456") // a colour of the user
        compare(Theme.adapt(""), "")
    }

    // The light theme has no card panel (a rule above each section), the
    // dark theme has rounded panels; the three groups have their own colours.
    function test_card_shapes_and_groups() {
        compare(Theme.flatCards, false)
        verify(Theme.cardRadius > 0)
        Theme.dark = false
        compare(Theme.flatCards, true)
        compare(Theme.cardRadius, 0)
        verify(Theme.groupDayToDay !== Theme.groupSavings && Theme.groupSavings !== Theme.groupInvestments)
    }

    // Every twin of the light palette reads on a white card.
    function test_light_twins_read_on_white() {
        Theme.dark = false
        for (const mocha in Theme.lightOf)
            verify(contrast(Qt.color(Theme.lightOf[mocha]), Theme.base) >= 3, mocha + " → " + Theme.lightOf[mocha])
    }
}
