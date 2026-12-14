#include "controllers/ui/Appearance.h"

#include "controllers/ui/Language.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QSettings>
#include <QStyleHints>
#include <QVariantMap>

namespace {

const QString kSettingsKey = QStringLiteral("ui/theme");
const QString kSystem = QStringLiteral("system");
const QString kDark = QStringLiteral("dark");
const QString kLight = QStringLiteral("light");

QString normalized(const QString& theme)
{
    return theme == kSystem || theme == kLight ? theme : kDark;
}

} // namespace

Appearance::Appearance()
    : m_theme(normalized(QSettings().value(kSettingsKey, kDark).toString()))
{
    // "system" follows the computer while the app runs (Qt 6.5+).
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Appearance::updateDark);
    // The names of the ComboBox are translated.
    connect(&Language::instance(), &Language::languageChanged, this, &Appearance::choicesChanged);
    updateDark();
}

Appearance& Appearance::instance()
{
    static Appearance* appearance = new Appearance(); // lives as long as the app; QML does not own it
    return *appearance;
}

Appearance* Appearance::create(QQmlEngine* qmlEngine, QJSEngine* jsEngine)
{
    Q_UNUSED(qmlEngine)
    Q_UNUSED(jsEngine)
    Appearance& appearance = instance();
    QJSEngine::setObjectOwnership(&appearance, QJSEngine::CppOwnership);
    return &appearance;
}

void Appearance::setTheme(const QString& theme)
{
    const QString value = normalized(theme);
    if (value == m_theme) {
        return;
    }
    m_theme = value;
    QSettings().setValue(kSettingsKey, value);
    emit themeChanged();
    updateDark();
}

void Appearance::updateDark()
{
    bool dark = m_theme != kLight;
    if (m_theme == kSystem) {
        dark = QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
    }
    if (dark != m_dark) {
        m_dark = dark;
        emit darkChanged();
    }
}

QVariantList Appearance::choices() const
{
    return {
        QVariantMap{{"code", kSystem}, {"name", QCoreApplication::translate("Appearance", "System theme")}},
        QVariantMap{{"code", kDark}, {"name", QCoreApplication::translate("Appearance", "Dark")}},
        QVariantMap{{"code", kLight}, {"name", QCoreApplication::translate("Appearance", "Light")}},
    };
}
