#include "TextPicker.h"

#include <QClipboard>
#include <QColor>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickTextDocument>
#include <QRectF>
#include <QStyleHints>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>

#include <algorithm>

namespace {

// Around the letters, in px: a press just beside a text still takes it.
constexpr qreal kMargin = 4;

struct Hit
{
    QQuickItem *text = nullptr;
    bool stop = false; // an item hides what is under it
};

// The classes of Qt Quick are private: their names are the way to know them.
bool isText(const QObject *item) { return item->inherits("QQuickText"); }

bool isTextInput(const QObject *item)
{
    return item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit");
}

// The part of the Text where its letters are: a Text that fills a wide column
// has a large empty part.
QRectF lettersRect(const QQuickItem *text)
{
    const qreal width = std::min(text->property("contentWidth").toReal(), text->width());
    const qreal height = std::min(text->property("contentHeight").toReal(), text->height());
    const qreal left = text->property("leftPadding").toReal();
    const qreal right = text->property("rightPadding").toReal();
    const qreal top = text->property("topPadding").toReal();
    const qreal bottom = text->property("bottomPadding").toReal();

    qreal x = left;
    const int horizontal = text->property("effectiveHorizontalAlignment").toInt();
    if (horizontal == Qt::AlignRight) {
        x = text->width() - right - width;
    } else if (horizontal == Qt::AlignHCenter) {
        x = left + (text->width() - left - right - width) / 2;
    }
    qreal y = top;
    const int vertical = text->property("verticalAlignment").toInt();
    if (vertical == Qt::AlignBottom) {
        y = text->height() - bottom - height;
    } else if (vertical == Qt::AlignVCenter) {
        y = top + (text->height() - top - bottom - height) / 2;
    }
    return QRectF(x, y, width, height).adjusted(-kMargin, -kMargin, kMargin, kMargin);
}

bool isClickArea(const QQuickItem *item)
{
    // A ComboBox is not an AbstractButton: without its name here, a click on its
    // text went to the selection and did not open the list.
    if (item->inherits("QQuickAbstractButton") || item->inherits("QQuickComboBox")
        || item->inherits("QQuickMouseArea")) {
        return true;
    }
    const QObjectList &children = item->children();
    return std::any_of(children.cbegin(), children.cend(), [](const QObject *child) {
        return child->inherits("QQuickTapHandler") && child->property("enabled").toBool();
    });
}

// The item hides, or takes the mouse from, what is under it.
bool hidesWhatIsUnder(const QQuickItem *item)
{
    // The overlay of the popups covers the window as soon as a tooltip shows.
    // Its children (a popup, the shade of a dialog) hide the page, not it.
    if (item->inherits("QQuickOverlay")) {
        return false;
    }
    // An item with a pointer handler accepts every button, even if the handler
    // only follows the pointer (HoverHandler): then the click areas count.
    const QObjectList &children = item->children();
    const bool hasHandler = std::any_of(children.cbegin(), children.cend(), [](const QObject *child) {
        return child->inherits("QQuickPointerHandler");
    });
    if (hasHandler ? isClickArea(item) : item->acceptedMouseButtons() != Qt::NoButton) {
        return true;
    }
    return item->inherits("QQuickRectangle") && item->property("color").value<QColor>().alpha() > 0;
}

Hit hitTest(QQuickItem *item, const QPointF &scenePos, const QQuickItem *ignored)
{
    if (item == ignored || !item->isVisible() || item->opacity() <= 0) {
        return {};
    }
    const QPointF pos = item->mapFromScene(scenePos);
    const bool inside = item->contains(pos);
    if (item->clip() && !inside) {
        return {};
    }
    if (isText(item)) {
        const bool onLetters = !item->property("text").toString().isEmpty() && lettersRect(item).contains(pos);
        return onLetters ? Hit{item, true} : Hit{};
    }
    // A field has its own selection, and its placeholder is a Text.
    if (isTextInput(item)) {
        return {nullptr, inside};
    }

    // The item drawn last is on top.
    QList<QQuickItem *> children = item->childItems();
    std::stable_sort(children.begin(), children.end(),
                     [](const QQuickItem *a, const QQuickItem *b) { return a->z() < b->z(); });
    for (auto it = children.crbegin(); it != children.crend(); ++it) {
        const Hit hit = hitTest(*it, scenePos, ignored);
        if (hit.stop) {
            return hit;
        }
    }
    return {nullptr, inside && hidesWhatIsUnder(item)};
}

// The nearest click area around the Text, the Text included, or null.
QQuickItem *clickAreaOf(QQuickItem *text)
{
    for (QQuickItem *item = text; item != nullptr; item = item->parentItem()) {
        if (isClickArea(item)) {
            return item;
        }
    }
    return nullptr;
}

// The popup on top (a dialog, a menu, a list), or null. A tooltip does not count.
QQuickItem *topPopup(const QQuickItem *rootItem)
{
    QQuickItem *top = nullptr;
    const QList<QQuickItem *> layers = rootItem->childItems();
    for (const QQuickItem *layer : layers) {
        if (!layer->inherits("QQuickOverlay") || !layer->isVisible()) {
            continue;
        }
        const QList<QQuickItem *> items = layer->childItems();
        for (QQuickItem *item : items) {
            const bool toolTip = item->parent() != nullptr && item->parent()->inherits("QQuickToolTip");
            if (item->inherits("QQuickPopupItem") && item->isVisible() && !toolTip
                && (top == nullptr || item->z() >= top->z())) {
                top = item;
            }
        }
    }
    return top;
}

} // namespace

// The filter is on the application, not on the window: once a popup was open,
// the overlay of Qt Quick Controls has its own filter on the window, which
// delivers the presses itself, before any older filter.
TextPicker::TextPicker(QObject *parent)
    : QObject(parent)
{
    QCoreApplication::instance()->installEventFilter(this);
}

void TextPicker::setWindow(QQuickWindow *window)
{
    if (m_window == window) {
        return;
    }
    m_window = window;
    emit windowChanged();
}

QQuickItem *TextPicker::textAt(const QPointF &scenePos) const
{
    if (!m_window) {
        return nullptr;
    }
    QQuickItem *text = hitTest(m_window->contentItem(), scenePos, m_surface).text;
    if (text == nullptr) {
        return nullptr;
    }
    // A press outside a menu closes it: a pointer handler of the layer would
    // keep this press from the menu.
    const QQuickItem *popup = topPopup(m_window->contentItem());
    if (popup != nullptr && !popup->isAncestorOf(text)) {
        return nullptr;
    }
    const QQuickItem *area = clickAreaOf(text);
    return area == nullptr || area->property("selectableText").toBool() ? text : nullptr;
}

bool TextPicker::isClickable(QQuickItem *text)
{
    return text != nullptr && clickAreaOf(text) != nullptr;
}

void TextPicker::ignoreMouse(QQuickItem *item)
{
    if (item != nullptr) {
        item->setAcceptedMouseButtons(Qt::NoButton);
        item->setAcceptHoverEvents(false);
        item->unsetCursor();
    }
}

void TextPicker::setLineHeight(QQuickItem *textEdit, qreal factor)
{
    auto *document = textEdit != nullptr
        ? textEdit->property("textDocument").value<QQuickTextDocument *>() : nullptr;
    if (document == nullptr) {
        return;
    }
    QTextCursor cursor(document->textDocument());
    cursor.select(QTextCursor::Document);
    QTextBlockFormat format;
    format.setLineHeight(factor * 100, QTextBlockFormat::ProportionalHeight);
    cursor.mergeBlockFormat(format);
}

void TextPicker::copy(const QString &text)
{
    QString plain = text;
    plain.replace(QChar(0x2028), QLatin1Char('\n')) // line separator
        .replace(QChar(0x2029), QLatin1Char('\n'))  // paragraph separator
        .replace(QChar(0x00A0), QLatin1Char(' '))   // no-break space
        .replace(QChar(0x202F), QLatin1Char(' '))   // narrow no-break space
        .replace(QChar(0x2212), QLatin1Char('-'));  // minus sign
    QGuiApplication::clipboard()->setText(plain);
}

void TextPicker::setClickCount(int count)
{
    if (count != m_clickCount) {
        m_clickCount = count;
        emit clickCountChanged();
    }
}

bool TextPicker::eventFilter(QObject *watched, QEvent *event)
{
    if (m_window == nullptr || watched != m_window) {
        return QObject::eventFilter(watched, event);
    }
    if (event->type() == QEvent::MouseButtonDblClick) {
        // Qt sends it after the second press.
        setClickCount(2);
        m_doubleClickTime = static_cast<QMouseEvent *>(event)->timestamp();
    } else if (event->type() == QEvent::MouseButtonPress) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        emit aboutToPress(mouse->button());
        QQuickItem *text = textAt(mouse->scenePosition());
        const bool sameText = text == m_pressedText;
        if (!sameText) {
            m_pressedText = text;
            emit pressedTextChanged();
        }
        const auto interval = static_cast<quint64>(QGuiApplication::styleHints()->mouseDoubleClickInterval());
        const bool third = m_clickCount == 2 && sameText && mouse->timestamp() - m_doubleClickTime < interval;
        setClickCount(third ? 3 : 1);
    }
    return QObject::eventFilter(watched, event);
}
