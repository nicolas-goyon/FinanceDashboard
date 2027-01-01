#include "controllers/ui/Language.h"
#include "db/Database.h"
#include "startup/LocalOnlyNetwork.h"
#include "startup/StartupChecks.h"
#include "startup/WindowPlacement.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QList>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QString>
#include <QVariantMap>
#include <QWindow>
#include <Qt>
#include <QtLogging>

// argv's C-array signature is mandated by the C++ standard for main() — it
// cannot be a std::array (size isn't known at compile time) or std::vector
// (main() is constructed by the runtime, not by our code).
// The "no header providing main" warning below is a known clang-tidy/Qt
// false positive (Qt's Windows entry-point shim redefines `main` via a
// macro), not a real missing include — there is no header for it to add.
int main(int argc, char* argv[]) // NOLINT(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays,misc-include-cleaner)
{
    QGuiApplication app(argc, argv);
    // With the application name below, it gives the data folder.
    QGuiApplication::setOrganizationName("DataAnalysis");

    // The Test app only (#130): the prod database, which "Copy my prod
    // database" (Database Management page) copies. The prod app finds it with
    // its own application name, so ask for the path with that name, before the
    // name of the Test app is set. Empty in the prod app.
    QString prodDatabasePath;
#if FD_APP_IS_TEST
    QGuiApplication::setApplicationName(QStringLiteral(FD_PROD_APP_NAME));
    prodDatabasePath = Startup::StartupChecks::databasePath();
#endif

    // The identity of the build (#130), from CMakeLists.txt: "FinanceDashboard"
    // or "FinanceDashboardTest". The application name gives the data folder
    // (QStandardPaths::AppDataLocation) and the settings, so the Test app never
    // writes the data of the prod app. The display name is the window
    // title (Application.displayName in QML), and the desktop file name
    // lets a Linux desktop match the window with its menu entry and icon.
    QGuiApplication::setApplicationName(QStringLiteral(FD_APP_NAME));
    QGuiApplication::setApplicationDisplayName(QStringLiteral(FD_APP_WINDOW_TITLE));
    QGuiApplication::setDesktopFileName(QStringLiteral(FD_APP_FILE_ID));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/app-icon.png")));
    // The version string comes from version.json, via the FD_VERSION_STRING
    // compile definition set in CMakeLists.txt — see CI-CD.md. A pre-release
    // of the Test app adds its suffix: 0.2.2-exp.57, 0.2.2-rc.3 (#129). Never
    // hard-code it here: this is the number the About/window title and the
    // update check (#117) report, and it has to match the installer and the
    // release tag.
    QGuiApplication::setApplicationVersion(QStringLiteral(FD_VERSION_STRING));

    // Must be set before any QML importing Qt Quick Controls is loaded
    // (QQuickStyle docs: "before loading QML that imports Qt Quick Controls").
    // The platform-native styles (Windows, macOS, ...) refuse `background:` /
    // `contentItem:` customization on Controls (TextField, ComboBox, Popup, ...),
    // which this app relies on everywhere — hence "Basic", the style Qt docs
    // recommend for full customization. See:
    // https://doc.qt.io/qt-6/qtquickcontrols2-customize.html#customization-reference
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    // The language of the Settings page (QSettings, so after the names of
    // the app above), before the database and the QML: the default data of a
    // new database is written in it.
    Language::applyAtStartup();

    // ── Start-up stage ────────────────────────────────────────────────────────
    // Requirement checks, then initialization (data folder + database), on
    // every launch — see src/startup/StartupChecks.h.
    // A failed *fatal* step shows StartupErrorWindow.qml (every step listed as
    // met / not met) instead of the dashboard. (Failures that stop the app
    // before this code can run — missing DLLs, OS too old — are reported by
    // the launcher, launcher/.)
    QString dbPath;
    QList<Startup::StartupStep> steps = Startup::StartupChecks::runRequirementChecks();
    if (!Startup::StartupChecks::hasFatalFailure(steps)) {
        steps += Startup::StartupChecks::runInitialization(dbPath);
    }
    Startup::StartupChecks::log(steps);

    // ── QML engine ────────────────────────────────────────────────────────────
    // The network access of QML reads local files and resources only: an
    // image in the Markdown of release notes is not downloaded (#117,
    // ARCHITECTURE.MD § Network rule). The engine does not own the factory,
    // so the factory is made first and deleted after the engine.
    Startup::LocalOnlyNetworkFactory localOnlyNetwork;
    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&localOnlyNetwork);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection
    );

    // Both windows load hidden: WindowPlacement::show() below gives them a
    // position on a screen first.
    if (Startup::StartupChecks::hasFatalFailure(steps)) {
        engine.setInitialProperties({
            {QStringLiteral("steps"), Startup::StartupChecks::toVariantList(steps)},
            {QStringLiteral("visible"), false},
        });
        engine.loadFromModule("FinanceDashboard", "StartupErrorWindow");
    } else {
        // Main.qml shows the notice once when this start upgraded the
        // database. The prod database path is empty in the prod app. The
        // update check follows the channels of the identity (#117).
        engine.setInitialProperties({
            {QStringLiteral("databaseNotice"), Database::instance().upgradeReport()},
            {QStringLiteral("prodDatabasePath"), prodDatabasePath},
            {QStringLiteral("isTestApp"), FD_APP_IS_TEST != 0},
            {QStringLiteral("visible"), false},
        });
        engine.loadFromModule("FinanceDashboard", "Main");
    }

    // No root object: the load failed, and objectCreationFailed ends the app.
    if (!engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QWindow*>(engine.rootObjects().constFirst())) {
            Startup::WindowPlacement::show(*window);
        }
    }

    return QGuiApplication::exec();
}
