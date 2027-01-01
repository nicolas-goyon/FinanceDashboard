#ifndef FINANCEDASHBOARD_STARTUP_WINDOWPLACEMENT_H
#define FINANCEDASHBOARD_STARTUP_WINDOWPLACEMENT_H

#include <QRect>
#include <QSize>

class QWindow;

// ── Startup::WindowPlacement ─────────────────────────────────────────────────
//
// The place of the window at start: in the middle of the screen of the mouse,
// and always whole on this screen.
//
// Without a position, Qt centers a window only when it takes less than 8/9 of
// the free area of the screen (QPlatformWindow::initialGeometry()). A taller
// window keeps the position (0, 0) of the primary screen. With several screens
// and a scale such as 125 %, Qt converts this position with the origin of the
// screen of the mouse, and the title bar can be above every screen. So main.cpp
// loads the window hidden, and show() gives it a screen and a position.

namespace Startup::WindowPlacement {

// The content area of a window: `wanted`, or less when `available` (the free
// area of a screen, without the taskbar) is too small, in the middle of
// `available`. It keeps room for the title bar and the borders around it.
[[nodiscard]] QRect centeredIn(const QRect& available, const QSize& wanted);

// Puts a window that was never shown on the screen of the mouse, and shows it.
void show(QWindow& window);

} // namespace Startup::WindowPlacement

#endif // FINANCEDASHBOARD_STARTUP_WINDOWPLACEMENT_H
