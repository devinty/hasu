#include "app.hpp"
#include "app_settings.hpp"
#include "workspace.hpp"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <optional>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(Hasu_MotionPlugin)

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Hasu"));
    QCoreApplication::setApplicationName(QStringLiteral("Hasu"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({QStringLiteral("workspace"), QStringLiteral("Open a workspace folder"),
                      QStringLiteral("folder")});
    parser.addOption({QStringLiteral("smoke"),
                      QStringLiteral("Render an isolated empty workspace and exit")});
    parser.process(app);

    const bool smoke = parser.isSet(QStringLiteral("smoke"));
    std::optional<QTemporaryDir> smokeDirectory;
    if (smoke)
        smokeDirectory.emplace();

    AppSettings settings;
    QString workspace;
    if (smoke)
        workspace = smokeDirectory->path();
    else if (parser.isSet(QStringLiteral("workspace")))
        workspace = parser.value(QStringLiteral("workspace"));
    else if (!settings.workspacePath().isEmpty())
        workspace = settings.workspacePath();

    App controller(&settings, workspace, smoke);

    QQmlApplicationEngine engine;
    exposeApp(&engine, &controller);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (smoke) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        if (!window)
            return 1;
        bool workspaceReady = false;
        QObject::connect(controller.workspace(), &Workspace::opened, &app, [&] {
            if (controller.workspace()->questionCount() != 0 ||
                !controller.workspace()->error().isEmpty()) {
                app.exit(1);
                return;
            }
            workspaceReady = true;
        });
        QObject::connect(controller.workspace(), &Workspace::changed, &app, [&] {
            if (!controller.workspace()->busy() && !controller.workspace()->isOpen()
                && !controller.workspace()->error().isEmpty())
                app.exit(1);
        });
        QObject::connect(window, &QQuickWindow::frameSwapped, &app, [&] {
            if (workspaceReady)
                app.quit();
        }, Qt::QueuedConnection);
        QTimer::singleShot(5000, &app, [&] { app.exit(2); });
    }
    return app.exec();
}
