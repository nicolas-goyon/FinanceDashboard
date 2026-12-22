#pragma once

#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqml.h>

// Fonts — the fonts that QML cannot name itself (#77).
//
// QML `font.family: "monospace"` names a family that Windows does not have,
// and the QML font type has no fallback list and no style hint. So Windows
// can pick a proportional font for the hashes and the logs. `monospace` gives
// the fixed-pitch font of the system (QFontDatabase::FixedFont), for example
// Courier New on Windows and the fontconfig monospace font on Linux. Some
// platforms give a generic name ("monospace"), so QFontInfo reads the family
// that the font database really uses, with the TypeWriter style hint.
//
// QML: `font.family: Fonts.monospace`.
//
// `serif` is the serif font of the light theme, for its big numbers and its
// titles: Caladea (SIL Open Font License 1.1), which the app carries in its
// resources (:/fonts/caladea, CMakeLists.txt), so it looks the same on every
// computer. The first call adds it to the font database. If that fails, it
// is the serif font of the system (QFont::Serif style hint). Main.qml gives
// it to Theme.serifFamily.
class Fonts : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString monospace READ monospace CONSTANT)
    Q_PROPERTY(QString serif READ serif CONSTANT)

public:
    using QObject::QObject;

    [[nodiscard]] static QString monospace()
    {
        QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        font.setStyleHint(QFont::TypeWriter);
        return QFontInfo(font).family();
    }

    [[nodiscard]] static QString serif()
    {
        static const QString family = [] {
            QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/caladea/Caladea-Bold.ttf"));
            const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/caladea/Caladea-Regular.ttf"));
            const QStringList families = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
            if (!families.isEmpty()) {
                return families.first();
            }
            QFont font(QStringLiteral("serif"));
            font.setStyleHint(QFont::Serif);
            return QFontInfo(font).family();
        }();
        return family;
    }
};
