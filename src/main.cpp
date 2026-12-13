#include "study.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(Hasu_MotionPlugin)

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    Study study;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("study"), &study);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (app.arguments().contains(QStringLiteral("--smoke"))) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        if (!window || study.questionCount() || !study.error().isEmpty())
            return 1;
        QObject::connect(window, &QQuickWindow::frameSwapped, &app, &QCoreApplication::quit, Qt::QueuedConnection);
        QTimer::singleShot(5000, &app, [&] { app.exit(2); });
    }
    return app.exec();
}
