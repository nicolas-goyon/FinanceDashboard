pragma Singleton

import QtQuick

// ── Theme ────────────────────────────────────────────────────────────────────
// Every colour of the QML, in one place (#79). Use `Theme.<name>`. Do not
// write a hex colour in a page or a component.
//
// Two palettes, dark when `dark` is true (the default) and light when it is
// false. v0.3.3 redesign (the look of a finance app): a near-black graphite
// dark theme and a white "paper" light theme, an indigo accent that is never
// confused with the green and red of gains and losses, cards with a large
// radius and a thin border, and controls (lists, fields, check boxes) that take
// these colours too (Main.qml gives them to the window palette, SelectBox and
// FormDialog draw their own). Checked for contrast (WCAG 2.1,
// tests/qml/tst_theme.qml): body text 4.5:1 or more on every background,
// interactive borders (`surface1`) 3:1 or more on a card.
//
// The names are kept from the Catppuccin days, so the pages did not change;
// read them as roles:
//   crust     window background          inputBg      input fields
//   sidebarBg left navigation            mantle       recessed areas: odd
//   base      cards                                   table rows, plot areas
//   elevatedBg dialogs, popups, tooltips  surfaceHover hover of a row or card
//   surface0  borders, grid lines        surface1     strong borders (inputs,
//   overlay0  secondary text, labels                  neutral buttons)
//   subtext0  chips, sub-entries         text         main text
//   blue      accent as text or line     accent       accent as a fill (with
//   green / yellow / red  success / warning / danger  `textOnAccent` text on it)
//   scrim     the veil behind a modal dialog
//
// The sizes of the design (radius, heights) are here too: `radiusControl`
// (buttons, fields, lists), `radiusCard`, `radiusDialog`, `controlHeight`.
//
// `dark` is set by Main.qml (and StartupErrorWindow.qml) from the Appearance
// singleton (src/controllers/ui/Appearance.h, Settings page). Theme does not
// read Appearance itself: the QML tests load the components without the C++
// types.
//
// The colours that come from C++ (categories, accounts, KPI values) are not
// here: the controllers and the database give them as Catppuccin Mocha hex
// codes. Show them through `Theme.adapt(color)`: each Mocha colour becomes its
// twin of the current palette (the main hues take the colour of this palette,
// the others stay close to Catppuccin, darker in light mode so they read on
// white); any other colour stays as it is. Nothing changes in the database.
// Charts take `theme: ChartTheme {}` (ChartTheme.qml).
QtObject {
    id: theme

    property bool dark: true

    // ── Sizes ────────────────────────────────────────────────────────────────
    readonly property int radiusControl: 8   // buttons, fields, lists, chips
    readonly property int radiusCard: 12     // cards, panels
    readonly property int radiusDialog: 16   // dialogs
    readonly property int controlHeight: 36  // buttons, fields, lists

    // ── Planes ───────────────────────────────────────────────────────────────
    readonly property color sidebarBg: dark ? "#0b0d12" : "#fafbfc"   // left navigation
    readonly property color crust: dark ? "#0f1217" : "#f3f4f7"       // window background
    readonly property color mantle: dark ? "#141820" : "#f7f8fa"      // odd table rows, plot areas, panels in a card
    readonly property color base: dark ? "#171b23" : "#ffffff"        // cards
    readonly property color elevatedBg: dark ? "#1e232d" : "#ffffff"  // dialogs, popups, tooltips
    readonly property color inputBg: dark ? "#11151b" : "#ffffff"     // input fields
    readonly property color scrim: dark ? "#a6000000" : "#660f1420"   // behind a modal dialog

    // ── Lines and text ───────────────────────────────────────────────────────
    readonly property color surface0: dark ? "#262c37" : "#e3e6eb"  // borders, grid lines
    readonly property color surface1: dark ? "#667080" : "#878f9d"  // strong borders (3:1 on a card)
    readonly property color overlay0: dark ? "#8d97a7" : "#5b6576"  // secondary text, labels
    readonly property color subtext0: dark ? "#b6bfcb" : "#3a4352"  // chips, sidebar sub-entries
    readonly property color text: dark ? "#eceff4" : "#0e1420"      // main text

    // ── Accent and states ────────────────────────────────────────────────────
    readonly property color blue: dark ? "#8f96ff" : "#4338ca"      // accent as text, line or border
    readonly property color accent: dark ? "#5b5fef" : "#4f46e5"    // accent as a fill: primary button
    readonly property color accentHover: dark ? "#4e51d8" : "#4338ca"
    readonly property color textOnAccent: "#ffffff"                     // text on `accent` (4.85:1 and 6.3:1)
    readonly property color selectedBg: dark ? "#23264f" : "#eef0ff" // the current entry of the sidebar, a selected row
    readonly property color green: dark ? "#3dd68c" : "#0b7f49"
    readonly property color yellow: dark ? "#fbbf24" : "#9a5b00"
    readonly property color peach: dark ? "#fb923c" : "#c2410c"
    readonly property color red: dark ? "#f87171" : "#cc2b2b"
    readonly property color mauve: dark ? "#c084fc" : "#7c3aed"

    // ── Backgrounds of the states ────────────────────────────────────────────
    readonly property color surfaceHover: dark ? "#1f2530" : "#f1f3f6"     // a hovered card, row or sidebar entry
    readonly property color primaryBg: accent                               // primary button, update banner
    readonly property color primaryBgHover: accentHover
    readonly property color neutralBg: dark ? "#232935" : "#f1f3f6"        // neutral button
    readonly property color neutralBgHover: dark ? "#2b3240" : "#e6e9ee"
    readonly property color successBg: dark ? "#10291f" : "#e3f5ec"        // status badges, gain chips
    readonly property color successBgStrong: dark ? "#17432f" : "#b6e3cb"
    readonly property color warningBg: dark ? "#33270c" : "#fdf3dc"
    readonly property color warningBgStrong: dark ? "#5c4613" : "#f0d48f"
    readonly property color dangerBg: dark ? "#33181b" : "#fdeaea"         // loss chips, danger button
    readonly property color dangerBgStrong: dark ? "#4f2226" : "#f6c9c9"
    readonly property color dangerBannerBg: dark ? "#4f2226" : "#f6c9c9"   // failed update banner
    readonly property color chipBg: dark ? "#14ffffff" : "#0d0e1420"      // category chips of the tables

    // ── Area fills (chart colour, low alpha: a soft fill under a line) ───────
    readonly property color blueArea: dark ? "#405b5fef" : "#334f46e5"
    readonly property color greenArea: dark ? "#403dd68c" : "#330b7f49"
    readonly property color mauveArea: dark ? "#40c084fc" : "#337c3aed"

    // ── Data colours ─────────────────────────────────────────────────────────
    // Every Catppuccin Mocha colour (as the database and C++ give it) and its
    // twin in the dark and in the light palette. The main hues (blue, green,
    // yellow, red, mauve, teal, pink) take the chart colours of this palette;
    // the others keep their Catppuccin hue. In light mode each twin reads on
    // white (3.3:1 or more).
    readonly property var darkOf: ({
        "#f5e0dc": "#f5e0dc", // rosewater
        "#f2cdcd": "#f2cdcd", // flamingo
        "#f5c2e7": "#f78fc6", // pink
        "#cba6f7": "#c084fc", // mauve
        "#f38ba8": "#f87171", // red
        "#eba0ac": "#eba0ac", // maroon
        "#fab387": "#fab387", // peach
        "#f9e2af": "#f2b544", // yellow
        "#a6e3a1": "#3dd68c", // green
        "#94e2d5": "#2dd4d8", // teal
        "#89dceb": "#89dceb", // sky
        "#74c7ec": "#74c7ec", // sapphire
        "#89b4fa": "#7c83ff", // blue
        "#b4befe": "#b4befe", // lavender
        "#cdd6f4": "#eceff4", // text
        "#bac2de": "#b6bfcb", // subtext1
        "#a6adc8": "#b6bfcb", // subtext0
        "#9399b2": "#8d97a7", // overlay2
        "#7f849c": "#8d97a7", // overlay1
        "#6c7086": "#8d97a7"  // overlay0
    })
    readonly property var lightOf: ({
        "#f5e0dc": "#d5715c", // rosewater
        "#f2cdcd": "#da6c6c", // flamingo
        "#f5c2e7": "#db2777", // pink
        "#cba6f7": "#8b5cf6", // mauve
        "#f38ba8": "#cc2b2b", // red
        "#eba0ac": "#e64553", // maroon
        "#fab387": "#f45a01", // peach
        "#f9e2af": "#b87700", // yellow
        "#a6e3a1": "#0b7f49", // green
        "#94e2d5": "#0891b2", // teal
        "#89dceb": "#0497d1", // sky
        "#74c7ec": "#1a8294", // sapphire
        "#89b4fa": "#4f46e5", // blue
        "#b4befe": "#6d83fd", // lavender
        "#cdd6f4": "#0e1420", // text
        "#bac2de": "#3a4352", // subtext1
        "#a6adc8": "#3a4352", // subtext0
        "#9399b2": "#5b6576", // overlay2
        "#7f849c": "#5b6576", // overlay1
        "#6c7086": "#5b6576"  // overlay0
    })

    // A colour of the data (C++, database) as it is shown in this theme.
    function adapt(color) {
        if (!color)
            return color
        const twin = (theme.dark ? theme.darkOf : theme.lightOf)[String(color).toLowerCase()]
        return twin !== undefined ? twin : color
    }
}
