pragma Singleton

import QtQuick

// ── Theme ────────────────────────────────────────────────────────────────────
// Every colour of the QML, in one place (#79). Use `Theme.<name>`. Do not
// write a hex colour in a page or a component.
//
// Two palettes: Catppuccin Mocha when `dark` is true (the default) and
// Catppuccin Latte when it is false (https://catppuccin.com/palette). The
// names of the first block are the Mocha names; in light mode each one is
// its Latte twin (one exception: overlay0, the secondary text, is Latte
// overlay2, darker, so it stays readable on a light card). The second block
// has the colours that are not in the palette, named by their use.
//
// `dark` is set by Main.qml (and StartupErrorWindow.qml) from the Appearance
// singleton (src/controllers/ui/Appearance.h, Settings page). Theme does not
// read Appearance itself: the QML tests load the components without the C++
// types.
//
// The colours that come from C++ (categories, accounts, KPI values) are not
// here: the controllers give them as data, in Mocha. Show them through
// `Theme.adapt(color)`: in light mode a Mocha colour becomes its Latte twin
// (a pastel on white is hard to read); any other colour stays as it is.
// Charts take `colorScheme: Theme.dark ? GraphsTheme.ColorScheme.Dark
// : GraphsTheme.ColorScheme.Light`.
QtObject {
    id: theme

    property bool dark: true

    // ── Catppuccin Mocha / Latte ─────────────────────────────────────────────
    readonly property color crust: dark ? "#11111b" : "#dce0e8"     // window background, input fields
    readonly property color mantle: dark ? "#181825" : "#e6e9ef"    // sidebar, plot areas, tooltips
    readonly property color base: dark ? "#1e1e2e" : "#eff1f5"      // cards
    readonly property color surface0: dark ? "#313244" : "#ccd0da"  // borders, grid lines
    readonly property color surface1: dark ? "#45475a" : "#bcc0cc"  // stronger borders, placeholders
    readonly property color overlay0: dark ? "#6c7086" : "#7c7f93"  // secondary text, labels
    readonly property color subtext0: dark ? "#a6adc8" : "#6c6f85"  // chips
    readonly property color text: dark ? "#cdd6f4" : "#4c4f69"      // main text
    readonly property color blue: dark ? "#89b4fa" : "#1e66f5"
    readonly property color green: dark ? "#a6e3a1" : "#40a02b"
    readonly property color yellow: dark ? "#f9e2af" : "#df8e1d"
    readonly property color peach: dark ? "#fab387" : "#fe640b"
    readonly property color red: dark ? "#f38ba8" : "#d20f39"
    readonly property color mauve: dark ? "#cba6f7" : "#8839ef"

    // ── Outside the palette ──────────────────────────────────────────────────
    readonly property color surfaceHover: dark ? "#232336" : "#e2e5ec"     // a hovered card or sidebar action
    readonly property color primaryBg: dark ? "#1e3a5f" : "#cfdcf9"        // primary button, update banner
    readonly property color primaryBgHover: dark ? "#264d80" : "#b7cbf6"
    readonly property color successBg: dark ? "#1a3328" : "#d9eed3"        // status badges
    readonly property color successBgStrong: dark ? "#2d5a45" : "#b3dba8"
    readonly property color warningBg: dark ? "#3d3320" : "#f6e5c8"
    readonly property color warningBgStrong: dark ? "#5a4d2d" : "#ebcb93"
    readonly property color dangerBg: dark ? "#3d2028" : "#f6d3da"
    readonly property color dangerBgStrong: dark ? "#5a2d36" : "#eba6b4"
    readonly property color dangerBannerBg: dark ? "#4c2032" : "#f1c1cb"   // failed update banner
    readonly property color chipBg: dark ? "#14ffffff" : "#0f000000"      // category chips of the tables

    // ── Area fills (palette colour, alpha 0x6e) ──────────────────────────────
    readonly property color blueArea: dark ? "#6e89b4fa" : "#6e1e66f5"
    readonly property color greenArea: dark ? "#6ea6e3a1" : "#6e40a02b"
    readonly property color mauveArea: dark ? "#6ecba6f7" : "#6e8839ef"

    // ── Data colours ─────────────────────────────────────────────────────────
    // Every Mocha colour and its Latte twin.
    readonly property var latteOf: ({
        "#f5e0dc": "#dc8a78", // rosewater
        "#f2cdcd": "#dd7878", // flamingo
        "#f5c2e7": "#ea76cb", // pink
        "#cba6f7": "#8839ef", // mauve
        "#f38ba8": "#d20f39", // red
        "#eba0ac": "#e64553", // maroon
        "#fab387": "#fe640b", // peach
        "#f9e2af": "#df8e1d", // yellow
        "#a6e3a1": "#40a02b", // green
        "#94e2d5": "#179299", // teal
        "#89dceb": "#04a5e5", // sky
        "#74c7ec": "#209fb5", // sapphire
        "#89b4fa": "#1e66f5", // blue
        "#b4befe": "#7287fd", // lavender
        "#cdd6f4": "#4c4f69", // text
        "#bac2de": "#5c5f77", // subtext1
        "#a6adc8": "#6c6f85", // subtext0
        "#9399b2": "#7c7f93", // overlay2
        "#7f849c": "#8c8fa1", // overlay1
        "#6c7086": "#7c7f93"  // overlay0 (Latte overlay2, as Theme.overlay0)
    })

    // A colour of the data (C++, database) as it is shown in this theme.
    function adapt(color) {
        if (theme.dark || !color)
            return color
        const twin = theme.latteOf[String(color).toLowerCase()]
        return twin !== undefined ? twin : color
    }
}
