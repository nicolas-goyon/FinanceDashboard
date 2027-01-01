#include "startup/WindowPlacement.h"

#include <QCursor>
#include <QGuiApplication>
#include <QMargins>
#include <QRect>
#include <QScreen>
#include <QSize>
#include <QWindow>

namespace Startup::WindowPlacement {

namespace {

// The room for the title bar and the borders, in device-independent pixels. The
// real size (QWindow::frameMargins()) is known only after the window exists. The
// title bar of Windows 11 takes about 31.
constexpr QMargins kFrameRoom(8, 40, 8, 8);

} // namespace

QRect centeredIn(const QRect& available, const QSize& wanted)
{
    const QRect room = available.marginsRemoved(kFrameRoom);
    const QSize size = wanted.boundedTo(room.size());
    // Not QRect::moveCenter(): its rounding can go past the room by 1.
    return {room.x() + (room.width() - size.width()) / 2,
            room.y() + (room.height() - size.height()) / 2, size.width(), size.height()};
}

void show(QWindow& window)
{
    QScreen* screen = QGuiApplication::screenAt(QCursor::pos());
    if (screen == nullptr) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen != nullptr) {
        // The screen first: Qt converts the position with the scale and the
        // origin of the screen of the window.
        window.setScreen(screen);
        window.setGeometry(centeredIn(screen->availableGeometry(), window.size()));
    }
    window.show();
}

} // namespace Startup::WindowPlacement
