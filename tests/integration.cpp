#include "study.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryFile>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>
#include <cstdio>

Q_IMPORT_QML_PLUGIN(Hasu_MotionPlugin)

static bool click(QQuickWindow *window, QQuickItem *item) {
    if (!item || !item->isVisible() || !item->isEnabled())
        return false;
    auto point = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
    QCoreApplication::processEvents();
    return true;
}

static QQuickItem *findItem(QQuickItem *parent, const QString &name) {
    if (parent->objectName() == name)
        return parent;
    for (auto *child : parent->childItems()) {
        if (auto *found = findItem(child, name))
            return found;
    }
    return nullptr;
}

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    Study study;
    QTemporaryFile fixture;
    if (study.questionCount() || !study.error().isEmpty() || !fixture.open())
        return 1;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("study"), &study);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 2;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window || !QTest::qWaitForWindowExposed(window))
        return 3;
    fixture.write(R"([{"uid":"integration","prompt":"Which label is second?","choices":["One","Two"],"correct":[1]}])");
    fixture.flush();
    if (!study.importFile(QUrl::fromLocalFile(fixture.fileName())) || study.questionCount() != 1)
        return 4;
    auto item = [&](const QString &name) { return findItem(window->contentItem(), name); };
    QTest::qWait(50);
    if (!click(window, item(QStringLiteral("startExamination"))) ||
        study.question().isEmpty() || study.question().contains(QStringLiteral("correct")))
        return 5;
    QTest::qWait(50);
    if (!click(window, item(QStringLiteral("option-1"))) || !click(window, item(QStringLiteral("submitExamination"))))
        return 6;
    if (study.result().value(QStringLiteral("points")).toDouble() != 1 ||
        study.result().value(QStringLiteral("maxPoints")).toDouble() != 1 ||
        study.result().value(QStringLiteral("correct")).toInt() != 1) {
        std::fprintf(stderr, "%s\n", qPrintable(study.error()));
        return 7;
    }
    Study fresh;
    return fresh.questionCount() == 0 && fresh.error().isEmpty() ? 0 : 8;
}
