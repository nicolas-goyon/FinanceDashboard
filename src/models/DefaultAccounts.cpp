#include "models/DefaultAccounts.h"

#include "models/Account.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtTypes>

#include <array>
#include <cstddef>

namespace Data {

QStringList defaultAccountTypes()
{
    // The banking and financial products: labels only. The upgrade to the
    // account kinds (models/Account.h, guessKindFromNames()) knows some of
    // these names.
    return {
        QStringLiteral("CCP"), QStringLiteral("Livret A"), QStringLiteral("LDDS"), QStringLiteral("PEL"),
        QStringLiteral("Assurance Vie"), QStringLiteral("PEA"), QStringLiteral("CTO"), QStringLiteral("Other"),
    };
}

QString defaultAccountTypeColor(const QString& typeName)
{
    // Colours of the data (Catppuccin Mocha): Theme.adapt() shows their twin.
    struct TypeColor {
        const char* name;
        const char* color;
    };
    static constexpr std::array<TypeColor, 6> kKnown = {{
        { "Livret A",     "#89b4fa" }, // blue
        { "LDDS",         "#a6e3a1" }, // green
        { "LEP",          "#f9e2af" }, // yellow
        { "PEL",          "#f5c2e7" }, // pink
        { "CEL",          "#fab387" }, // peach
        { "Livret Jeune", "#89dceb" }, // sky
    }};
    static constexpr std::array<const char*, 6> kOthers = {
        "#94e2d5", "#cba6f7", "#f38ba8", "#74c7ec", "#eba0ac", "#b4befe",
    };
    const QString name = typeName.trimmed().toLower();
    if (name.isEmpty()) {
        return {};
    }
    for (const TypeColor& known : kKnown) {
        if (name.compare(QLatin1String(known.name), Qt::CaseInsensitive) == 0) {
            return QLatin1String(known.color);
        }
    }
    // Not qHash(): the colour must be the same with every version of Qt.
    quint32 sum = 0;
    for (const QChar character : name) {
        sum += character.unicode();
    }
    return QLatin1String(kOthers.at(static_cast<std::size_t>(sum) % kOthers.size()));
}

QString accountTypeColor(const QVector<AccountType>& types, const QString& typeName)
{
    for (const AccountType& type : types) {
        if (type.name == typeName && !type.color.isEmpty()) {
            return type.color;
        }
    }
    return defaultAccountTypeColor(typeName);
}

QVector<DefaultAccountCategory> defaultAccountCategories()
{
    // The 4 usage buckets: day-to-day, savings, investments, urgent savings.
    // QT_TRANSLATE_NOOP marks the names for lupdate; accountCategory()
    // translates them.
    return {
        { accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Day-to-day")),     QStringLiteral("#89b4fa") },
        { accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Savings")),        QStringLiteral("#a6e3a1") },
        { accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Investments")),    QStringLiteral("#cba6f7") },
        { accountCategory(QT_TRANSLATE_NOOP("DefaultAccountCategories", "Urgent savings")), QStringLiteral("#f9e2af") },
    };
}

QStringList defaultAssetCategories()
{
    // QT_TRANSLATE_NOOP marks the names for lupdate.
    static const char* const kNames[] = {
        QT_TRANSLATE_NOOP("DefaultAssetCategories", "ETF"),
        QT_TRANSLATE_NOOP("DefaultAssetCategories", "Stocks"),
        QT_TRANSLATE_NOOP("DefaultAssetCategories", "Crypto"),
        QT_TRANSLATE_NOOP("DefaultAssetCategories", "Metals"),
    };
    QStringList names;
    for (const char* name : kNames) {
        names.append(QCoreApplication::translate("DefaultAssetCategories", name));
    }
    return names;
}

} // namespace Data
