#ifndef FINANCEDASHBOARD_CONTROLLERS_UI_APPEARANCE_H
#define FINANCEDASHBOARD_CONTROLLERS_UI_APPEARANCE_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqml.h>

class QJSEngine;
class QQmlEngine;

// ── Appearance ───────────────────────────────────────────────────────────────
//
// The theme of the app (Settings page): "dark" (the default, Catppuccin
// Mocha), "light" (Catppuccin Latte) or "system" (the colour scheme of the
// computer, QStyleHints::colorScheme(); dark when the computer does not say).
// Kept in QSettings (key ui/theme), so it is the same for every database of
// this computer, like the language.
//
// The colours themselves are in qml/components/Theme.qml. Main.qml (and
// StartupErrorWindow.qml) bind Theme.dark to Appearance.dark, so a change on
// the Settings page repaints the app at once. Theme.qml does not read this
// singleton itself: the QML tests load the components without the C++ types.
class Appearance : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // "system", "dark" or "light"
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    // The theme in use: true for dark (the scheme of the computer for "system").
    Q_PROPERTY(bool dark READ dark NOTIFY darkChanged)
    // [{ code, name }] for the ComboBox of the Settings page.
    Q_PROPERTY(QVariantList choices READ choices NOTIFY choicesChanged)

public:
    static Appearance* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    static Appearance& instance();

    [[nodiscard]] QString theme() const { return m_theme; }
    void setTheme(const QString& theme);
    [[nodiscard]] bool dark() const { return m_dark; }
    [[nodiscard]] QVariantList choices() const;

signals:
    void themeChanged();
    void darkChanged();
    void choicesChanged();

private:
    Appearance();
    void updateDark();

    QString m_theme;
    bool m_dark = true;
};

#endif // FINANCEDASHBOARD_CONTROLLERS_UI_APPEARANCE_H
