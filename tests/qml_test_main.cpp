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
        qmlRegisterType<TextPicker>("FinanceDashboard", 1, 0, "TextPicker");
        engine->rootContext()->setContextProperty(QStringLiteral("testClipboard"), this);
    }
};

QUICK_TEST_MAIN_WITH_SETUP(qml_test, Setup)

#include "qml_test_main.moc"
