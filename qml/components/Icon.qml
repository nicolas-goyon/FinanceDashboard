import QtQuick
import QtQuick.Shapes

// ── Icon ─────────────────────────────────────────────────────────────────────
// A line icon drawn from an SVG path in a 24 × 24 box (Orbite: dock, top
// bar). The path is drawn with QtQuick.Shapes (PathSvg), so its colour
// follows the theme, with no image file.
//
//   Icon { name: "home"; color: Theme.text; size: 18 }
Item {
    id: root

    property string name: ""
    property color color: Theme.text
    property real size: 18
    property real strokeWidth: 1.8

    // The paths of the icons, in a 24 × 24 box.
    readonly property var paths: ({
        "home": "M3 11 L12 4 L21 11 M5.5 9.5 L5.5 20 L18.5 20 L18.5 9.5 M10 20 L10 14 L14 14 L14 20",
        "flow": "M3 17 L9 11 L13 15 L21 7 M15 7 L21 7 L21 13",
        "savings": "M4 8 L12 4 L20 8 L12 12 Z M4 12 L12 16 L20 12 M4 16 L12 20 L20 16",
        "invest": "M4 20 L20 20 M7 16 L7 11 M12 16 L12 6 M17 16 L17 12",
        "projects": "M12 3 L20 7.5 L20 16.5 L12 21 L4 16.5 L4 7.5 Z M4 7.5 L12 12 L20 7.5 M12 12 L12 21",
        "list": "M4 6 L20 6 M4 12 L20 12 M4 18 L14 18",
        "wallet": "M3 7 L21 7 L21 20 L3 20 Z M3 11 L21 11 M15.5 15.5 L18 15.5 M7 7 L7 4 L17 4 L17 7",
        "settings": "M4 7 L13 7 M17 7 L20 7 M15 4.5 L15 9.5 M4 17 L7 17 M11 17 L20 17 M9 14.5 L9 19.5",
        "plus": "M12 5 L12 19 M5 12 L19 12",
        "search": "M10.5 4 A6.5 6.5 0 1 0 10.51 4 Z M15.5 15.5 L20.5 20.5",
        "moon": "M20 14.5 A8 8 0 1 1 9.5 4 A6.5 6.5 0 0 0 20 14.5 Z",
        "sun": "M12 8 A4 4 0 1 0 12.01 8 Z M12 2.5 L12 4.5 M12 19.5 L12 21.5 M2.5 12 L4.5 12 M19.5 12 L21.5 12 M5.3 5.3 L6.7 6.7 M17.3 17.3 L18.7 18.7 M5.3 18.7 L6.7 17.3 M17.3 6.7 L18.7 5.3",
        "globe": "M12 3 A9 9 0 1 0 12.01 3 Z M3.5 12 L20.5 12 M12 3 C8 7 8 17 12 21 C16 17 16 7 12 3",
        "pencil": "M5 19 L6 15 L16 5 L19 8 L9 18 Z M14 7 L17 10",
        "link": "M10 14 L14 10 M9.5 7.5 L11.5 5.5 A3.5 3.5 0 0 1 18.5 12.5 L16.5 14.5 M14.5 16.5 L12.5 18.5 A3.5 3.5 0 0 1 5.5 11.5 L7.5 9.5",
        "refresh": "M19.5 12 A7.5 7.5 0 1 1 17 6.4 M19 3.5 L19 7.5 L15 7.5",
        "chevronRight": "M9.5 6 L15.5 12 L9.5 18",
        "check": "M5 12.5 L10 17 L19 7",
        "document": "M6 3 L14 3 L19 8 L19 21 L6 21 Z M14 3 L14 8 L19 8"
    })

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 24
        height: 24
        preferredRendererType: Shape.CurveRenderer
        transform: Scale { xScale: root.size / 24; yScale: root.size / 24 }

        ShapePath {
            strokeColor: root.color
            strokeWidth: root.strokeWidth
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.paths[root.name] || "" }
        }
    }
}
