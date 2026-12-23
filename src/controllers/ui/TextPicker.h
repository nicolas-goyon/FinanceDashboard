#pragma once

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QtQml/qqml.h>

// TextPicker — finds the QML Text under the pointer, for TextSelectionLayer.qml.
//
// A QML Text cannot be selected, and the app has hundreds of them. So one layer
// over the window makes them all selectable, and this class tells it which Text
// is under the pointer. It needs C++: the layer must know the Text before the
// press goes to its pointer handlers (eventFilter()).
//
// A Text of a click area (a TapHandler, a MouseArea or a button of Qt Quick
// Controls around it) is not selectable: a small move during a click on a
// button must stay a click. A click area that shows data (the line of a table)
// asks for the selection with `property bool selectableText: true`.
class TextPicker : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickWindow *window READ window WRITE setWindow NOTIFY windowChanged)
    // The item of the layer over the window: it does not hide the texts.
    Q_PROPERTY(QQuickItem *surface MEMBER m_surface)
    // The root of the window, over which the popups are too.
    Q_PROPERTY(QQuickItem *rootItem READ rootItem NOTIFY windowChanged)
    // The selectable Text of the last press of a mouse button, or null.
    Q_PROPERTY(QQuickItem *pressedText READ pressedText NOTIFY pressedTextChanged)

    // 1 for a click, 2 for a double click, 3 for a triple click.
    Q_PROPERTY(int clickCount READ clickCount NOTIFY clickCountChanged)

public:
    explicit TextPicker(QObject *parent = nullptr);

    [[nodiscard]] QQuickWindow *window() const { return m_window; }
    void setWindow(QQuickWindow *window);
    [[nodiscard]] QQuickItem *rootItem() const { return m_window ? m_window->contentItem() : nullptr; }
    [[nodiscard]] QQuickItem *pressedText() const { return m_pressedText; }

    [[nodiscard]] int clickCount() const { return m_clickCount; }

    // The selectable Text drawn at this point of the window, or null.
    [[nodiscard]] Q_INVOKABLE QQuickItem *textAt(const QPointF &scenePos) const;
    // True when the Text is in a click area.
    [[nodiscard]] Q_INVOKABLE static bool isClickable(QQuickItem *text);
    // The item lets the mouse go to the items under it (QML cannot ask for it).
    Q_INVOKABLE static void ignoreMouse(QQuickItem *item);
    // The line height of a Text, for the TextEdit over it (TextEdit has none).
    Q_INVOKABLE static void setLineHeight(QQuickItem *textEdit, qreal factor);
    // Copies plain text. The spaces of the amounts (no-break spaces) become
    // plain spaces and the minus sign a hyphen, so that a spreadsheet has a
    // chance to read a number.
    Q_INVOKABLE static void copy(const QString &text);

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void windowChanged();
    void pressedTextChanged();
    void clickCountChanged();
    // A mouse button goes down, before any item gets the press.
    void aboutToPress(int button);

private:
    void setClickCount(int count);

    QPointer<QQuickWindow> m_window;
    QQuickItem *m_surface = nullptr;
    QPointer<QQuickItem> m_pressedText;
    int m_clickCount = 0;
    quint64 m_doubleClickTime = 0;
};
