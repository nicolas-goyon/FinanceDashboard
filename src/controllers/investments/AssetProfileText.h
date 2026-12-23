#ifndef FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPROFILETEXT_H
#define FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPROFILETEXT_H

#include <QCoreApplication>
#include <QString>

// ── AssetProfileText ─────────────────────────────────────────────────────────
//
// The keys of models/AssetProfile.h in the language of the app. An empty key
// is "Not set". A currency with no name in the list keeps its code.
class AssetProfileText
{
    Q_DECLARE_TR_FUNCTIONS(AssetProfileText)

public:
    [[nodiscard]] static QString region(const QString& key);
    [[nodiscard]] static QString sector(const QString& key);
    [[nodiscard]] static QString currency(const QString& key);
};

#endif // FINANCEDASHBOARD_CONTROLLERS_INVESTMENTS_ASSETPROFILETEXT_H
