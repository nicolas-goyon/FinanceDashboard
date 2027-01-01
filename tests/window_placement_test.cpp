// The place of the window at start (src/startup/WindowPlacement.h).

#include "startup/WindowPlacement.h"

#include <QCursor>
#include <QGuiApplication>
#include <QList>
#include <QObject>
#include <QRect>
#include <QScreen>
#include <QSize>
#include <QTest>
#include <QWindow>

using Startup::WindowPlacement::centeredIn;

class WindowPlacementTest : public QObject
{
    Q_OBJECT

private slots:
    void keepsTheWindowOnTheScreen_data()
    {
        QTest::addColumn<QRect>("available");
        QTest::addColumn<QSize>("expectedSize");

        // 1920 x 1080 with a taskbar of 48, at several scales. At 125 %, the
        // window takes more than 8/9 of the height: Qt does not center it.
        QTest::newRow("100 %") << QRect(0, 0, 1920, 1032) << QSize(1280, 780);
        QTest::newRow("125 %, screen below") << QRect(0, 1080, 1536, 816) << QSize(1280, 768);
        QTest::newRow("125 %, screen above") << QRect(0, -1080, 1536, 816) << QSize(1280, 768);
        QTest::newRow("150 %, screen at the left") << QRect(-1920, 0, 1280, 672) << QSize(1264, 624);
    }

    void keepsTheWindowOnTheScreen()
    {
        QFETCH(const QRect, available);
        QFETCH(const QSize, expectedSize);

        const QRect placed = centeredIn(available, QSize(1280, 780));
        QCOMPARE(placed.size(), expectedSize);
        // The title bar (about 31 on Windows) is on the screen too.
        QVERIFY(available.contains(placed.adjusted(-8, -40, 8, 8)));
        QVERIFY(qAbs(placed.center().x() - available.center().x()) <= 1);
    }

    // tests/CMakeLists.txt gives two screens of 1920 x 1080, one above the
    // other, at 125 %: the window takes more than 8/9 of the height. Without a
    // position, Qt on Windows puts it at y = -270 (pixels of the screen) when the mouse
    // is on the screen below.
    void opensOnTheScreenOfTheMouse()
    {
        const QList<QScreen*> screens = QGuiApplication::screens();
        QCOMPARE(screens.size(), 2);
        for (QScreen* screen : screens) {
            QCursor::setPos(screen->geometry().center());
            QWindow window;
            window.resize(1280, 780);
            Startup::WindowPlacement::show(window);
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QCOMPARE(window.screen(), screen);
            QVERIFY(screen->availableGeometry().contains(window.frameGeometry()));
        }
    }
};

QTEST_MAIN(WindowPlacementTest)
#include "window_placement_test.moc"
