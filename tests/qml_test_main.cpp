// The QML tests of tests/qml (Qt Quick Test). Each tst_*.qml there is one
// test case. It imports the components it tests from qml/components: by path,
// or with `import FinanceDashboard` (a copy of the components with a qmldir,
// made by tests/CMakeLists.txt and given with -import).
#include "TextPicker.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QtQuickTest/quicktest.h>

// The language of the app (src/controllers/ui/Language.h), for DateAxisLabel.
class LanguageStub : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString effectiveLanguage READ effectiveLanguage CONSTANT)

public:
    [[nodiscard]] static QString effectiveLanguage() { return QStringLiteral("en"); }
};

// The C++ types that the components need, and the clipboard for the tests.
class Setup : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE static QString clipboardText() { return QGuiApplication::clipboard()->text(); }
    Q_INVOKABLE static void clearClipboard() { QGuiApplication::clipboard()->clear(); }

public slots:
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        static LanguageStub language;
        qmlRegisterSingletonInstance("FinanceDashboard", 1, 0, "Language", &language);
        qmlRegisterType<TextPicker>("FinanceDashboard", 1, 0, "TextPicker");
        engine->rootContext()->setContextProperty(QStringLiteral("testClipboard"), this);
    }
};

QUICK_TEST_MAIN_WITH_SETUP(qml_test, Setup)

#include "qml_test_main.moc"
