#include "study.hpp"
#include <QGuiApplication>
#include <QCommandLineParser>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <optional>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(Hasu_MotionPlugin)

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Hasu"));
    QCoreApplication::setApplicationName(QStringLiteral("Hasu"));
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({QStringLiteral("workspace"), QStringLiteral("Open a workspace folder"), QStringLiteral("folder")});
    parser.addOption({QStringLiteral("smoke"), QStringLiteral("Render an isolated empty workspace and exit")});
    parser.process(app);
    const bool smoke = parser.isSet(QStringLiteral("smoke"));
    std::optional<QTemporaryDir> smokeDirectory;
    if (smoke)
        smokeDirectory.emplace();
    QSettings settings;
    const auto fallback = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const auto key = QStringLiteral("workspaceDirectory");
    const auto path = smoke ? smokeDirectory->path() : parser.isSet(QStringLiteral("workspace"))
        ? parser.value(QStringLiteral("workspace")) : settings.value(key, fallback).toString();
    Study study(path);
    if (!smoke) {
        auto remember = [&] {
            if (!study.workspaceDirectory().isEmpty())
                settings.setValue(key, study.workspaceDirectory().toLocalFile());
        };
        remember();
        QObject::connect(&study, &Study::changed, &app, remember);
    }
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("study"), &study);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (smoke) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        if (!window || study.questionCount() || !study.error().isEmpty())
            return 1;
        QObject::connect(window, &QQuickWindow::frameSwapped, &app, &QCoreApplication::quit, Qt::QueuedConnection);
        QTimer::singleShot(5000, &app, [&] { app.exit(2); });
    }
    return app.exec();
}
