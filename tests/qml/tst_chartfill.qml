import QtQuick
import QtTest
import QtGraphs
import FinanceDashboard

// An AreaSeries over a line that falls to 0 (a line sold out), then comes
// back: with ChartFill.areaValue(), the fill stays under the line. With a value
// of exactly 0, Qt Graphs 6.10 drew large triangles from the first point to
// the points at 0 (the empty area between them was filled).
Item {
    id: root
    width: 500
    height: 300

    readonly property var xs: [0, 2, 4, 5, 6, 7, 9, 12, 15, 16, 20]
    readonly property var ys: [3700, 3800, 4200, 5600, 5800, 0, 0, 0, 0, 100, 100]

    GraphsView {
        id: view
        anchors.fill: parent
        marginLeft: 0; marginRight: 0; marginTop: 0; marginBottom: 0
        axisX: ValueAxis { min: 0; max: 20; visible: false; gridVisible: false; subGridVisible: false }
        axisY: ValueAxis { min: 0; max: 6000; visible: false; gridVisible: false; subGridVisible: false }
        AreaSeries { color: "#ff0000"; borderWidth: 0; upperSeries: line }
        LineSeries { id: line; color: "transparent"; width: 0 }
    }

    TestCase {
        name: "ChartFill"
        when: windowShown

        function test_zeroIsNudged() {
            compare(ChartFill.areaValue(0), ChartFill.zeroValue)
            compare(ChartFill.areaValue(12.5), 12.5)
            compare(ChartFill.areaValue(-3), -3)
        }

        function test_fillStaysUnderTheLine() {
            for (let i = 0; i < root.xs.length; ++i)
                line.append(root.xs[i], ChartFill.areaValue(root.ys[i]))
            wait(200)
            const image = grabImage(view)
            // x = 10, y = 600: the line is at 0 there, so this pixel is not
            // filled. The wrong fill had a triangle from (0, 3700) to (15, 0)
            // over it.
            const c = image.pixel(view.plotArea.x + view.plotArea.width / 2,
                                  view.plotArea.y + view.plotArea.height * 9 / 10)
            verify(c.r < 0.5 || c.g > 0.5, "the area is filled above a line at 0: " + c)
            // x = 3, y = 1000: under the line, filled.
            const under = image.pixel(view.plotArea.x + view.plotArea.width * 3 / 20,
                                      view.plotArea.y + view.plotArea.height * 5 / 6)
            verify(under.r > 0.5 && under.g < 0.5, "the area under the line is not filled: " + under)
        }
    }
}
