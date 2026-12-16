pragma Singleton

import QtQuick

// ── Theme ────────────────────────────────────────────────────────────────────
// Every colour of the QML, in one place (#79). Use `Theme.<name>`. Do not
// write a hex colour in a page or a component.
//
// Two palettes, dark when `dark` is true (the default) and light when it is
// false. Since v0.3.3 they are not Catppuccin any more: neutral, slightly blue
// greys with three clearly separate planes (sidebar, then window, then cards)
// and borders strong enough to see. The palette was designed without the old
// one in view, then checked for contrast (WCAG 2.1): body text 4.5:1 or more
// on every background, interactive borders (`surface1`) 3:1 or more.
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
// Charts take `colorScheme: Theme.dark ? GraphsTheme.ColorScheme.Dark
// : GraphsTheme.ColorScheme.Light`.
QtObject {
    id: theme

    property bool dark: true

    // ── Planes ───────────────────────────────────────────────────────────────
    readonly property color sidebarBg: dark ? "#0b0e12" : "#dce2ea"   // left navigation
    readonly property color crust: dark ? "#151a21" : "#e9edf2"       // window background
    readonly property color mantle: dark ? "#1a212a" : "#f2f5f8"      // odd table rows, plot areas, panels in a card
    readonly property color base: dark ? "#1f2630" : "#ffffff"        // cards
    readonly property color elevatedBg: dark ? "#27303c" : "#ffffff"  // dialogs, popups, tooltips
    readonly property color inputBg: dark ? "#0f1318" : "#f7f9fb"     // input fields

    // ── Lines and text ───────────────────────────────────────────────────────
    readonly property color surface0: dark ? "#36404e" : "#cdd5df"  // borders, grid lines
    readonly property color surface1: dark ? "#6b7787" : "#7d8a9b"  // strong borders (3:1 on a card)
    readonly property color overlay0: dark ? "#949fad" : "#566273"  // secondary text, labels
    readonly property color subtext0: dark ? "#bac3cf" : "#3a4656"  // chips, sidebar sub-entries
    readonly property color text: dark ? "#eef2f6" : "#111820"      // main text

    // ── Accent and states ────────────────────────────────────────────────────
    readonly property color blue: dark ? "#7eb0ff" : "#1a55ba"      // accent as text, line or border
    readonly property color accent: dark ? "#2f6fdb" : "#1f5fcc"    // accent as a fill: primary button
    readonly property color accentHover: dark ? "#2860c2" : "#174faf"
    readonly property color textOnAccent: "#ffffff"                     // text on `accent` (4.75:1 and 5.9:1)
    readonly property color selectedBg: dark ? "#1f3557" : "#d6e3f8" // the current entry of the sidebar
    readonly property color green: dark ? "#3fcf8e" : "#0f7a47"
    readonly property color yellow: dark ? "#f2b544" : "#8a5a00"
    readonly property color peach: dark ? "#fab387" : "#c2570c"
    readonly property color red: dark ? "#ff6b6b" : "#c42b2b"
    readonly property color mauve: dark ? "#c084fc" : "#8b5cf6"

    // ── Backgrounds of the states ────────────────────────────────────────────
    readonly property color surfaceHover: dark ? "#2a3340" : "#eef2f7"     // a hovered card, row or sidebar entry
    readonly property color primaryBg: accent                               // primary button, update banner
    readonly property color primaryBgHover: accentHover
    readonly property color successBg: dark ? "#123326" : "#e2f4ea"        // status badges
    readonly property color successBgStrong: dark ? "#1d5a40" : "#a9dcc0"
    readonly property color warningBg: dark ? "#3a2c10" : "#fbf0d9"
    readonly property color warningBgStrong: dark ? "#6b5220" : "#e8c987"
    readonly property color dangerBg: dark ? "#3d1a1d" : "#fbe5e5"
    readonly property color dangerBgStrong: dark ? "#5c2328" : "#f3c2c2"
    readonly property color dangerBannerBg: dark ? "#5c2328" : "#f3c2c2"   // failed update banner
    readonly property color chipBg: dark ? "#14ffffff" : "#0f000000"      // category chips of the tables

    // ── Area fills (chart colour, alpha 0x6e) ────────────────────────────────
    readonly property color blueArea: dark ? "#6e5b9bff" : "#6e2563eb"
    readonly property color greenArea: dark ? "#6e3fcf8e" : "#6e0e9f6e"
    readonly property color mauveArea: dark ? "#6ec084fc" : "#6e8b5cf6"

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
        "#f38ba8": "#ff6b6b", // red
        "#eba0ac": "#eba0ac", // maroon
        "#fab387": "#fab387", // peach
        "#f9e2af": "#f2b544", // yellow
        "#a6e3a1": "#3fcf8e", // green
        "#94e2d5": "#2dd4d8", // teal
        "#89dceb": "#89dceb", // sky
        "#74c7ec": "#74c7ec", // sapphire
        "#89b4fa": "#5b9bff", // blue
        "#b4befe": "#b4befe", // lavender
        "#cdd6f4": "#eef2f6", // text
        "#bac2de": "#bac3cf", // subtext1
        "#a6adc8": "#bac3cf", // subtext0
        "#9399b2": "#949fad", // overlay2
        "#7f849c": "#949fad", // overlay1
        "#6c7086": "#949fad"  // overlay0
    })
    readonly property var lightOf: ({
        "#f5e0dc": "#d5715c", // rosewater
        "#f2cdcd": "#da6c6c", // flamingo
        "#f5c2e7": "#db2777", // pink
        "#cba6f7": "#8b5cf6", // mauve
        "#f38ba8": "#c42b2b", // red
        "#eba0ac": "#e64553", // maroon
        "#fab387": "#f45a01", // peach
        "#f9e2af": "#b87700", // yellow
        "#a6e3a1": "#0f7a47", // green
        "#94e2d5": "#0891b2", // teal
        "#89dceb": "#0497d1", // sky
        "#74c7ec": "#1a8294", // sapphire
        "#89b4fa": "#2563eb", // blue
        "#b4befe": "#6d83fd", // lavender
        "#cdd6f4": "#111820", // text
        "#bac2de": "#3a4656", // subtext1
        "#a6adc8": "#3a4656", // subtext0
        "#9399b2": "#566273", // overlay2
        "#7f849c": "#566273", // overlay1
        "#6c7086": "#566273"  // overlay0
    })

    // A colour of the data (C++, database) as it is shown in this theme.
    function adapt(color) {
        if (!color)
            return color
        const twin = (theme.dark ? theme.darkOf : theme.lightOf)[String(color).toLowerCase()]
        return twin !== undefined ? twin : color
    }
}
