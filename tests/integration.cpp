#include "analytics.hpp"
#include "app.hpp"
#include "app_settings.hpp"
#include "exam.hpp"
#include "history.hpp"
#include "kernel_client.hpp"
#include "question_bank.hpp"
#include "study_sets.hpp"
#include "transfer.hpp"
#include "workspace.hpp"

#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QProcess>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>
#include <cstdio>
#include <functional>

Q_IMPORT_QML_PLUGIN(Hasu_MotionPlugin)

namespace {

QStringList problems;

void collectMessage(QtMsgType type, const QMessageLogContext &, const QString &message) {
    if (type != QtWarningMsg && type != QtCriticalMsg)
        return;
    const auto lower = message.toLower();
    if (lower.contains(QStringLiteral("qml")) || lower.contains(QStringLiteral("typeerror"))
        || lower.contains(QStringLiteral("referenceerror"))
        || lower.contains(QStringLiteral("is not a function"))
        || lower.contains(QStringLiteral("unable to assign"))
        || lower.contains(QStringLiteral("cannot assign"))) {
        problems.append(message);
    }
    std::fprintf(stderr, "%s\n", qPrintable(message));
}

QQuickItem *findItem(QQuickItem *parent, const QString &name) {
    if (!parent)
        return nullptr;
    if (parent->objectName() == name)
        return parent;
    for (auto *child : parent->childItems()) {
        if (auto *found = findItem(child, name))
            return found;
    }
    return nullptr;
}

bool waitUntil(const std::function<bool()> &predicate, int timeout = 8000) {
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeout) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
        if (predicate())
            return true;
        QTest::qWait(25);
    }
    return predicate();
}

QQuickItem *waitForItem(QQuickWindow *window, const QString &name, int timeout = 6000) {
    QQuickItem *found = nullptr;
    waitUntil([&] {
        found = findItem(window->contentItem(), name);
        return found != nullptr;
    }, timeout);
    return found;
}

bool waitForStack(QQuickWindow *window, int timeout = 6000) {
    auto *stack = window->findChild<QQuickItem *>(QStringLiteral("stack"));
    return waitUntil([&] {
        return stack && stack->property("depth").toInt() > 0
               && !stack->property("busy").toBool();
    }, timeout);
}

bool clickItem(QQuickWindow *window, QQuickItem *item) {
    if (!item || !item->isVisible() || !item->isEnabled())
        return false;
    const auto point = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    if (!window->geometry().contains(point))
        return false;
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
    QCoreApplication::processEvents();
    return true;
}

bool clickNamed(QQuickWindow *window, const QString &name) {
    return clickItem(window, waitForItem(window, name));
}

int verifyRestart(const QString &directory) {
    hasu::Client client;
    if (!client.open(hasu::databasePath(directory)))
        return 20;
    const auto summary = client.call(QStringLiteral("workspace.summary"));
    if (!summary.ok || summary.document.object().value(QStringLiteral("questionCount")).toInt() != 1)
        return 21;
    const auto last = summary.document.object().value(QStringLiteral("lastResult")).toObject();
    if (last.value(QStringLiteral("points")).toDouble() != 1
        || last.value(QStringLiteral("correct")).toInt() != 1)
        return 22;
    const auto history = client.call(QStringLiteral("attempt.history"));
    if (!history.ok || history.document.array().size() != 1)
        return 23;
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("HasuDesktopTests"));
    QCoreApplication::setApplicationName(QStringLiteral("desktop-integration"));

    if (argc == 3 && QString::fromLocal8Bit(argv[1]) == QStringLiteral("--verify-restart"))
        return verifyRestart(QString::fromLocal8Bit(argv[2]));

    QTemporaryDir workspace;
    QTemporaryDir isolated;
    QTemporaryDir config;
    if (!workspace.isValid() || !isolated.isValid() || !config.isValid())
        return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, config.path());
    { QSettings raw; raw.clear(); }

    qInstallMessageHandler(collectMessage);

    AppSettings settings;
    App controller(&settings, workspace.path(), true);
    if (!waitUntil([&] { return controller.workspace()->isOpen(); }))
        return 2;
    if (!controller.workspace()->compatible() || controller.workspace()->busy())
        return 3;
    if (controller.workspace()->questionCount() != 0 || controller.bank()->count() != 0)
        return 4;

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlEngine::warnings, [](const QList<QQmlError> &warnings) {
        for (const auto &warning : warnings)
            problems.append(warning.toString());
    });
    exposeApp(&engine, &controller);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 5;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window || !QTest::qWaitForWindowExposed(window))
        return 6;
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 7;

    // Import through the worker and confirm the original payload survives.
    QTemporaryFile fixture;
    if (!fixture.open())
        return 8;
    fixture.write(R"([{"uid":"integration","prompt":"Which label is second?","choices":["One","Two"],"correct":[1],"section":"Demo","type":"choice"}])");
    fixture.flush();
    QSignalSpy imported(controller.transfer(), &Transfer::imported);
    controller.transfer()->importUrl(QUrl::fromLocalFile(fixture.fileName()));
    if (!waitUntil([&] { return imported.count() == 1; }))
        return 9;
    if (!waitUntil([&] { return controller.bank()->count() == 1; }))
        return 10;
    if (!waitUntil([&] { return controller.workspace()->questionCount() == 1; }))
        return 11;
    const auto row = controller.bank()->at(0).value(QStringLiteral("row")).toLongLong();
    if (controller.bank()->recordForRow(row).value(QStringLiteral("uid")).toString()
        != QStringLiteral("integration"))
        return 12;

    // Dashboard -> setup -> exam.
    if (!clickNamed(window, QStringLiteral("dashboardStart")))
        return 13;
    if (!waitUntil([&] { return window->property("screen").toString() == "examSetup"; }, 4000))
        return 14;
    if (!waitForStack(window))
        return 15;
    if (!clickNamed(window, QStringLiteral("startExamination")))
        return 16;
    if (!waitUntil([&] { return controller.exam()->active(); }))
        return 17;
    if (!waitUntil([&] { return window->property("screen").toString() == "exam"; }, 4000))
        return 18;
    if (!waitForStack(window))
        return 19;
    if (!waitForItem(window, QStringLiteral("option-1")))
        return 20;
    if (controller.exam()->current().value(QStringLiteral("prompt")).toString().isEmpty())
        return 20;
    if (controller.exam()->delivered().first().toMap().contains(QStringLiteral("correct")))
        return 21;
    if (!clickNamed(window, QStringLiteral("option-1")))
        return 22;
    if (!waitUntil([&] { return controller.exam()->answeredCount() == 1; }, 2000))
        return 23;
    if (!clickNamed(window, QStringLiteral("submitExamination")))
        return 24;
    if (!waitUntil([&] { return controller.exam()->completed(); }))
        return 25;
    if (!waitUntil([&] { return window->property("screen").toString() == "results"; }, 4000))
        return 26;
    const auto result = controller.exam()->result();
    if (result.value(QStringLiteral("points")).toDouble() != 1
        || result.value(QStringLiteral("maxPoints")).toDouble() != 1
        || result.value(QStringLiteral("correct")).toInt() != 1)
        return 27;
    if (result.value(QStringLiteral("states")).toList().first().toString() != QStringLiteral("correct"))
        return 28;
    if (!waitForItem(window, QStringLiteral("resultsDone")))
        return 29;

    // Leave the immediate review without treating the attempt as active.
    controller.exam()->reset();
    if (!clickNamed(window, QStringLiteral("nav-dashboard")))
        return 29;
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 30;
    if (!waitUntil([&] { return controller.history()->count() == 1; }))
        return 31;
    if (!waitUntil([&] { return controller.analytics()->graded() == 1; }))
        return 32;
    if (controller.analytics()->accuracy() != 1.0)
        return 33;

    // Every top-level screen instantiates without QML errors.
    const QStringList tabs{QStringLiteral("bank"), QStringLiteral("sets"), QStringLiteral("progress"),
                           QStringLiteral("settings")};
    for (const auto &tab : tabs) {
        if (!clickNamed(window, QStringLiteral("nav-") + tab))
            return 34;
        if (!waitUntil([&] { return window->property("screen").toString() == tab; }, 4000))
            return 35;
        QTest::qWait(150);
    }

    // Transfer and the four-stage study-set wizard instantiate and save.
    if (!clickNamed(window, QStringLiteral("nav-dashboard")))
        return 53;
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 54;
    if (!waitForStack(window))
        return 55;
    if (!clickNamed(window, QStringLiteral("dashboardImport")))
        return 56;
    if (!waitUntil([&] { return window->property("screen").toString() == "transfer"; }, 4000))
        return 57;
    if (!waitForStack(window))
        return 58;
    if (!clickNamed(window, QStringLiteral("nav-sets")))
        return 59;
    if (!waitUntil([&] { return window->property("screen").toString() == "sets"; }, 4000))
        return 60;
    if (!waitForStack(window))
        return 61;
    if (!clickNamed(window, QStringLiteral("newSet")))
        return 62;
    if (!waitUntil([&] { return window->property("screen").toString() == "setWizard"; }, 4000))
        return 63;
    if (!waitForStack(window))
        return 64;
    for (int step = 0; step < 3; ++step) {
        if (!clickNamed(window, QStringLiteral("wizardNext")))
            return 65;
        QTest::qWait(120);
    }
    auto *nameField = waitForItem(window, QStringLiteral("setName"));
    if (!nameField)
        return 66;
    nameField->setProperty("text", QStringLiteral("Integration set"));
    QCoreApplication::processEvents();
    if (!clickNamed(window, QStringLiteral("wizardNext")))
        return 67;
    if (!waitUntil([&] { return controller.sets()->count() == 1; }, 5000))
        return 68;
    if (!waitUntil([&] { return controller.sets()->loaded() && !controller.sets()->busy(); }))
        return 75;
    if (!waitUntil([&] { return window->property("screen").toString() == "sets"; }, 4000))
        return 69;
    if (!waitForStack(window))
        return 70;

    // Historical review reads the persisted attempt and the preserved bank row.
    if (!clickNamed(window, QStringLiteral("nav-dashboard")))
        return 36;
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 37;
    if (!waitForStack(window))
        return 37;
    auto *recent = waitForItem(window, QStringLiteral("recentAttempt-0"));
    if (!recent)
        return 38;
    // Click the left side: the floating navigation island covers the centre of
    // the first recent-attempt row at this window size.
    const auto recentPoint =
        recent->mapToScene(QPointF(recent->width() * 0.12, recent->height() / 2)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, recentPoint);
    QCoreApplication::processEvents();
    if (!waitUntil([&] { return window->property("screen").toString() == "results"; }, 4000))
        return 39;
    if (!waitForItem(window, QStringLiteral("resultsDone")))
        return 40;
    if (!waitUntil([&] { return !controller.history()->busy(); }))
        return 76;
    QSignalSpy reviewSpy(controller.history(), &HistoryModel::reviewCompleted);
    auto *resultsRoot = waitForItem(window, QStringLiteral("historicalResultsScreenRoot"));
    const auto reviewRows = controller.history()->at(0).value(QStringLiteral("rows")).toList();
    if (!resultsRoot || reviewRows.isEmpty())
        return 77;
    const auto reviewRow = reviewRows.first().toLongLong();
    if (!QMetaObject::invokeMethod(resultsRoot, "rate", Qt::DirectConnection,
                                   Q_ARG(QVariant, QVariant::fromValue<qlonglong>(reviewRow)),
                                   Q_ARG(QVariant, QVariant(QStringLiteral("Good")))))
        return 87;
    if (!waitUntil([&] { return reviewSpy.count() == 1; }, 5000)) {
        return 78;
    }
    const auto reviewResult = reviewSpy.takeFirst().at(1).toMap();
    if (!reviewResult.value(QStringLiteral("ok")).toBool())
        return 79;
    if (!waitUntil([&] { return !controller.history()->busy(); }))
        return 80;
    if (!clickNamed(window, QStringLiteral("nav-settings")))
        return 41;
    if (!waitUntil([&] { return window->property("screen").toString() == "settings"; }, 4000))
        return 42;

    // Workspace switching clears every projection.
    QSignalSpy opened(controller.workspace(), &Workspace::opened);
    QTemporaryDir superseded;
    if (!superseded.isValid())
        return 71;
    if (!waitUntil([&] { return !controller.sets()->busy(); }))
        return 81;
    QSignalSpy staleReview(controller.history(), &HistoryModel::reviewCompleted);
    const auto staleReviewJob = controller.history()->rate(reviewRow, QStringLiteral("Hard"));
    if (staleReviewJob == 0)
        return 88;
    QSignalSpy staleSave(controller.sets(), &StudySets::saveFinished);
    const auto staleJob = controller.sets()->save(QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Stale workspace set")},
        {QStringLiteral("count"), 1}});
    if (staleJob == 0)
        return 82;
    if (!controller.changeWorkspace(QUrl::fromLocalFile(superseded.path())))
        return 72;
    if (!waitUntil([&] { return staleReview.count() == 1; }))
        return 89;
    const auto staleReviewResult = staleReview.takeFirst();
    if (staleReviewResult.at(0).toULongLong() != staleReviewJob
        || staleReviewResult.at(1).toMap().value(QStringLiteral("ok")).toBool())
        return 90;
    if (!waitUntil([&] { return staleSave.count() == 1; }))
        return 83;
    const auto staleResult = staleSave.takeFirst();
    if (staleResult.at(0).toULongLong() != staleJob
        || staleResult.at(1).toMap().value(QStringLiteral("ok")).toBool())
        return 84;
    if (!controller.changeWorkspace(QUrl::fromLocalFile(isolated.path())))
        return 43;
    if (!waitUntil([&] {
            return controller.workspace()->isOpen() && !controller.workspace()->busy()
                   && controller.workspace()->path() == isolated.path();
        }, 4000))
        return 44;
    if (opened.count() != 1)
        return 73;
    if (settings.workspacePath() != isolated.path())
        return 74;
    if (!waitUntil([&] { return controller.bank()->count() == 0; }))
        return 45;
    if (!waitUntil([&] { return controller.history()->count() == 0; }))
        return 46;
    if (!waitUntil([&] {
            return controller.sets()->loaded() && !controller.sets()->busy()
                   && controller.sets()->count() == 0;
        }))
        return 85;
    if (controller.workspace()->questionCount() != 0)
        return 47;

    // Onboarding is reachable again and returns to the dashboard.
    controller.resetOnboarding();
    if (!waitUntil([&] { return window->property("screen").toString() == "onboarding"; }, 4000))
        return 48;
    controller.completeOnboarding();
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 49;

    controller.workspace()->closeWorkspace();
    if (!waitUntil([&] {
            return !controller.workspace()->isOpen() && !controller.workspace()->busy();
        }))
        return 75;
    if (!controller.workspace()->path().isEmpty() || controller.workspace()->questionCount() != 0)
        return 76;

    // Relaunch verification runs in a child process against the original folder.
    QProcess restart;
    restart.start(QCoreApplication::applicationFilePath(),
                  {QStringLiteral("--verify-restart"), workspace.path()});
    if (!restart.waitForFinished(8000)) {
        restart.kill();
        restart.waitForFinished();
        return 50;
    }
    if (restart.exitStatus() != QProcess::NormalExit || restart.exitCode() != 0) {
        std::fprintf(stderr, "restart check failed: %d\n", restart.exitCode());
        return 51;
    }

    if (!problems.isEmpty()) {
        std::fprintf(stderr, "%lld QML problem(s)\n", static_cast<long long>(problems.size()));
        for (const auto &problem : problems)
            std::fprintf(stderr, "  %s\n", qPrintable(problem));
        return 52;
    }
    return 0;
}
