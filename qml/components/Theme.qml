pragma Singleton

import QtQuick

// ── Theme ────────────────────────────────────────────────────────────────────
// Every colour of the QML, in one place (#79). Use `Theme.<name>`. Do not
// write a hex colour in a page or a component.
//
// Two palettes, dark when `dark` is true (the default) and light when it is
// false. Since the Orbite redesign (v0.3.3): dark "Orbite" (night blue-black,
// a lavender accent with dark ink on it, rounded panels) and light "Carnet"
// (paper, black ink buttons, a blue for links and lines, a yellow
// highlight, a thin ink rule above each section instead of a card). Both
// are checked for contrast (WCAG 2.1, tst_theme.qml): body text 4.5:1 or
// more on every background, interactive borders (`surface1`) 3:1 or more.
//
// The names are kept from the Catppuccin days, so the pages did not change;
// read them as roles:
//   crust     window background          inputBg      input fields
//   sidebarBg the dock                   mantle       recessed areas: odd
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
    readonly property color sidebarBg: dark ? "#15161d" : "#fffefb"   // the dock (bottom navigation)
    readonly property color crust: dark ? "#0b0c10" : "#fbf8f3"       // window background
    readonly property color mantle: dark ? "#1a1b23" : "#f5f0e7"      // odd table rows, plot areas, panels in a card
    readonly property color base: dark ? "#15161d" : "#fffefb"        // cards
    readonly property color elevatedBg: dark ? "#1c1d26" : "#fffefb"  // dialogs, popups, tooltips
    readonly property color inputBg: dark ? "#101117" : "#ffffff"     // input fields

    // ── Lines and text ───────────────────────────────────────────────────────
    readonly property color surface0: dark ? "#2a2c38" : "#e4dccf"  // borders, grid lines
    readonly property color surface1: dark ? "#6f6e80" : "#8a8277"  // strong borders (3:1 on a card)
    readonly property color overlay0: dark ? "#a9a8b8" : "#5e5850"  // secondary text, labels
    readonly property color subtext0: dark ? "#c9c8d6" : "#3f3a34"  // chips, sub-entries
    readonly property color text: dark ? "#f3f2f7" : "#1f1d1a"      // main text

    // ── Accent and states ────────────────────────────────────────────────────
    // Dark: a lavender accent with dark ink on it. Light: black ink buttons
    // on paper, and a blue for the links and lines.
    readonly property color blue: dark ? "#b7a8ff" : "#3355cc"      // accent as text, line or border
    readonly property color accent: dark ? "#b7a8ff" : "#1f1d1a"    // accent as a fill: primary button, current dock entry
    readonly property color accentHover: dark ? "#a595ff" : "#3a3630"
    readonly property color textOnAccent: dark ? "#15123a" : "#fbf8f3" // text on `accent`
    readonly property color selectedBg: dark ? "#2b2650" : "#fff3c9" // the current row, tab or entry (yellow highlight in light)
    readonly property color green: dark ? "#3dd68c" : "#1e7f55"
    readonly property color yellow: dark ? "#f5b544" : "#9a5a0a"
    readonly property color peach: dark ? "#d08a1e" : "#d4762a"
    readonly property color red: dark ? "#ff6b7a" : "#b4412f"
    readonly property color mauve: dark ? "#8b78f2" : "#b0437a"
    readonly property color compared: dark ? "#89dceb" : "#b0437a" // the period before, in the charts (ComparedLine)

    // ── Backgrounds of the states ────────────────────────────────────────────
    readonly property color surfaceHover: dark ? "#1f2029" : "#f6f1e8"     // a hovered card, row or dock entry
    readonly property color rowHover: dark ? "#272938" : "#ebe0cc"         // the line of a table under the cursor (TableRow)
    readonly property color primaryBg: accent                               // primary button, update banner
    readonly property color primaryBgHover: accentHover
    readonly property color successBg: dark ? "#11291f" : "#e3f1e8"        // status badges
    readonly property color successBgStrong: dark ? "#1b4a35" : "#b9ddc6"
    readonly property color warningBg: dark ? "#2e2410" : "#fbebd3"
    readonly property color warningBgStrong: dark ? "#5c4718" : "#edc98f"
    readonly property color dangerBg: dark ? "#33171c" : "#f8e4df"
    readonly property color dangerBgStrong: dark ? "#5a2430" : "#edbfb4"
    readonly property color dangerBannerBg: dark ? "#5a2430" : "#edbfb4"   // failed update banner
    readonly property color chipBg: dark ? "#14ffffff" : "#0f000000"      // category chips of the tables

    // ── The three groups of accounts (net worth charts, allocation) ──────────
    readonly property color groupDayToDay: dark ? "#8b78f2" : "#3355cc"
    readonly property color groupSavings: dark ? "#1fa894" : "#0e8a74"
    readonly property color groupInvestments: dark ? "#d08a1e" : "#d4762a"
    // The fourth colour of a chart with these three (types of assets, currencies).
    readonly property color categoryFour: dark ? "#e0577e" : "#b0437a"

    // ── Area fills (chart colour, alpha 0x6e in dark, 0x55 in light) ─────────
    readonly property color blueArea: dark ? "#6e8b78f2" : "#553355cc"
    readonly property color greenArea: dark ? "#6e1fa894" : "#550e8a74"
    readonly property color redArea: dark ? "#6eff6b7a" : "#55b4412f"
    readonly property color mauveArea: dark ? "#6ed08a1e" : "#55d4762a"

    // ── Shapes and fonts ─────────────────────────────────────────────────────
    // Dark (Orbite): rounded panels. Light (Carnet): no card, a thin ink
    // rule above each section, on the paper of the window.
    readonly property bool flatCards: !dark
    readonly property int cardRadius: dark ? 16 : 0
    readonly property color sectionRule: dark ? surface0 : text
    // The controls (SelectBox, text fields, menus, dialogs): softer corners
    // in the dark theme, near-square ones on the paper of the light theme.
    readonly property int radiusControl: dark ? 8 : 4    // buttons, fields, lists, menus
    readonly property int radiusDialog: dark ? 16 : 6    // dialogs, the calendar of a date
    readonly property int controlHeight: 36              // a field or a list in a form
    // The veil on the window behind a modal dialog.
    readonly property color scrim: dark ? "#a6000000" : "#591f1d1a"
    // The fill of a neutral control of the Basic style (window palette `button`).
    readonly property color neutralBg: dark ? "#1f2029" : "#f6f1e8"
    // The serif family of the system (Fonts.serif), set by Main.qml like
    // `dark`. The big numbers and the titles use it in the light theme.
    property string serifFamily: ""
    readonly property string displayFamily: dark || serifFamily.length === 0
        ? Qt.application.font.family : serifFamily

    // ── Data colours ─────────────────────────────────────────────────────────
    // Every Catppuccin Mocha colour (as the database and C++ give it) and its
    // twin in the dark and in the light palette. The main hues (blue, green,
    // yellow, red, mauve, teal, pink) take the chart colours of this palette;
    // the others keep their Catppuccin hue. In light mode each twin reads on
    // white (3.3:1 or more).
    readonly property var darkOf: ({
        "#f5e0dc": "#f5e0dc", // rosewater
        "#f2cdcd": "#f2cdcd", // flamingo
        "#f5c2e7": "#e0577e", // pink
        "#cba6f7": "#8b78f2", // mauve
        "#f38ba8": "#ff6b7a", // red
        "#eba0ac": "#eba0ac", // maroon
        "#fab387": "#fab387", // peach
        "#f9e2af": "#f5b544", // yellow
        "#a6e3a1": "#3dd68c", // green
        "#94e2d5": "#1fa894", // teal
        "#89dceb": "#89dceb", // sky
        "#74c7ec": "#74c7ec", // sapphire
        "#89b4fa": "#8b9cf2", // blue
        "#b4befe": "#b4befe", // lavender
        "#cdd6f4": "#f3f2f7", // text
        "#bac2de": "#c9c8d6", // subtext1
        "#a6adc8": "#c9c8d6", // subtext0
        "#9399b2": "#a9a8b8", // overlay2
        "#7f849c": "#a9a8b8", // overlay1
        "#6c7086": "#a9a8b8"  // overlay0
    })
    readonly property var lightOf: ({
        "#f5e0dc": "#d5715c", // rosewater
        "#f2cdcd": "#da6c6c", // flamingo
        "#f5c2e7": "#b0437a", // pink
        "#cba6f7": "#7a52c7", // mauve
        "#f38ba8": "#b4412f", // red
        "#eba0ac": "#e64553", // maroon
        "#fab387": "#d4762a", // peach
        "#f9e2af": "#a8620b", // yellow
        "#a6e3a1": "#1e7f55", // green
        "#94e2d5": "#0e8a74", // teal
        "#89dceb": "#0497d1", // sky
        "#74c7ec": "#1a8294", // sapphire
        "#89b4fa": "#3355cc", // blue
        "#b4befe": "#6d83fd", // lavender
        "#cdd6f4": "#1f1d1a", // text
        "#bac2de": "#3f3a34", // subtext1
        "#a6adc8": "#3f3a34", // subtext0
        "#9399b2": "#5e5850", // overlay2
        "#7f849c": "#5e5850", // overlay1
        "#6c7086": "#5e5850"  // overlay0
    })

    // A colour of the data (C++, database) as it is shown in this theme.
    function adapt(color) {
        if (!color)
            return color
        const twin = (theme.dark ? theme.darkOf : theme.lightOf)[String(color).toLowerCase()]
        return twin !== undefined ? twin : color
    }
}
