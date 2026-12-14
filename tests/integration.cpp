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

bool scrollIntoView(QQuickItem *viewport, QQuickItem *item) {
    QQuickItem *flickable = nullptr;
    for (auto *candidate : viewport->findChildren<QQuickItem *>()) {
        if (candidate->metaObject()->indexOfProperty("contentY") >= 0) {
            flickable = candidate;
            break;
        }
    }
    if (!flickable)
        return false;

    const auto position = item->mapToItem(viewport, QPointF(0, 0));
    const auto contentHeight = flickable->property("contentHeight").toReal();
    const auto maxY = qMax(0.0, contentHeight - flickable->height());
    const auto desiredY = qBound(0.0, position.y() + item->height() - flickable->height(), maxY);
    flickable->setProperty("contentY", desiredY);
    return waitUntil([&] {
        const auto visiblePosition = item->mapToItem(viewport, QPointF(0, 0));
        return visiblePosition.y() >= 0
               && visiblePosition.y() + item->height() <= viewport->height();
    }, 1000);
}

int verifyRestart(const QString &directory) {
    hasu::Client client;
    if (!client.open(hasu::databasePath(directory)))
        return 20;
    const auto summary = client.call(QStringLiteral("workspace.summary"));
    if (!summary.ok || summary.document.object().value(QStringLiteral("questionCount")).toInt() != 2)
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

int verifySettingsPersistence(const QString &workspacePath) {
    {
        AppSettings settings;
        settings.setThemeMode(1);
        settings.setReducedMotion(true);
        settings.setOnboarded(true);
        settings.setWorkspacePath(workspacePath);
    }
    {
        AppSettings reopened;
        if (reopened.themeMode() != 1 || reopened.dark() || !reopened.reducedMotion()
            || !reopened.onboarded() || reopened.workspacePath() != workspacePath)
            return 1;
        reopened.setThemeMode(2);
    }
    {
        AppSettings updated;
        if (updated.themeMode() != 2 || !updated.dark() || !updated.reducedMotion()
            || !updated.onboarded() || updated.workspacePath() != workspacePath)
            return 2;
        updated.setThemeMode(0);
        updated.setReducedMotion(false);
        updated.setOnboarded(false);
        updated.setWorkspacePath({});
    }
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
    if (verifySettingsPersistence(QDir(config.path()).filePath(QStringLiteral("saved-workspace"))) != 0)
        return 123;

    qInstallMessageHandler(collectMessage);

    AppSettings settings;
    App controller(&settings, workspace.path(), true);
    if (!waitUntil([&] { return controller.workspace()->isOpen(); }))
        return 2;
    if (!waitUntil([&] {
            return controller.bank()->loaded() && controller.sets()->loaded()
                   && controller.history()->loaded() && controller.analytics()->loaded();
        }))
        return 98;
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
    auto *navigationIsland = waitForItem(window, QStringLiteral("navigationIsland"));
    auto *dashboardScroll = waitForItem(window, QStringLiteral("dashboardScroll"));
    if (!navigationIsland || !dashboardScroll)
        return 89;
    window->resize(1024, 680);
    QCoreApplication::processEvents();
    const auto islandPosition = navigationIsland->mapToItem(window->contentItem(), QPointF(0, 0));
    if (islandPosition.x() < 0 || islandPosition.y() < 0
        || islandPosition.x() + navigationIsland->width() > window->contentItem()->width()
        || islandPosition.y() + navigationIsland->height() > window->contentItem()->height())
        return 90;
    const auto scrollPosition = dashboardScroll->mapToItem(window->contentItem(), QPointF(0, 0));
    if (scrollPosition.y() + dashboardScroll->height() > islandPosition.y())
        return 92;
    auto *dashboardNavigation = waitForItem(window, QStringLiteral("nav-dashboard"));
    if (!dashboardNavigation || !dashboardNavigation->property("active").toBool())
        return 93;
    auto *accuracyRing = waitForItem(window, QStringLiteral("dashboardAccuracyRing"));
    if (!accuracyRing || accuracyRing->property("caption").toString() != QStringLiteral("No graded answers"))
        return 99;
    window->resize(1360, 860);
    QCoreApplication::processEvents();

    if (!clickNamed(window, QStringLiteral("nav-bank")))
        return 100;
    if (!waitUntil([&] { return window->property("screen").toString() == "bank"; }, 4000))
        return 101;
    if (!waitForStack(window))
        return 102;
    auto *bankEmptyState = waitForItem(window, QStringLiteral("bankEmptyState"));
    if (!bankEmptyState || !bankEmptyState->isVisible()
        || bankEmptyState->property("text").toString()
               != QStringLiteral("No questions yet. Import a file to begin."))
        return 103;
    if (!clickNamed(window, QStringLiteral("nav-dashboard")))
        return 104;
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 105;
    if (!waitForStack(window))
        return 106;
    if (!clickNamed(window, QStringLiteral("nav-progress")))
        return 124;
    if (!waitUntil([&] { return window->property("screen").toString() == "progress"; }, 4000))
        return 125;
    if (!waitForStack(window))
        return 126;
    auto *historyEmptyState = waitForItem(window, QStringLiteral("historyEmptyState"));
    auto *progressAnalyticsState = waitForItem(window, QStringLiteral("progressAnalyticsState"));
    if (!historyEmptyState || !historyEmptyState->isVisible()
        || historyEmptyState->property("text").toString()
               != QStringLiteral("Attempts appear here after Kernel records a completed examination.")
        || !progressAnalyticsState || progressAnalyticsState->isVisible())
        return 127;
    if (!clickNamed(window, QStringLiteral("nav-dashboard")))
        return 128;
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 129;

    // Import through the worker and confirm the original payload survives.
    QTemporaryFile fixture;
    if (!fixture.open())
        return 8;
    fixture.write(R"([{"uid":"integration","prompt":"Which label is second?","choices":["One","Two"],"correct":[1],"section":"Demo","type":"choice"},{"uid":"descriptive","prompt":"Explain your reasoning in detail.","section":"Demo","type":"descriptive"}])");
    fixture.flush();
    QSignalSpy imported(controller.transfer(), &Transfer::imported);
    controller.transfer()->importUrl(QUrl::fromLocalFile(fixture.fileName()));
    if (!waitUntil([&] { return imported.count() == 1; }))
        return 9;
    if (!waitUntil([&] { return controller.bank()->count() == 2; }))
        return 10;
    if (!waitUntil([&] { return controller.workspace()->questionCount() == 2; }))
        return 11;
    const auto row = controller.bank()->at(0).value(QStringLiteral("row")).toLongLong();
    if (controller.bank()->recordForRow(row).value(QStringLiteral("uid")).toString()
        != QStringLiteral("integration"))
        return 12;
    if (!clickNamed(window, QStringLiteral("nav-bank")))
        return 107;
    if (!waitUntil([&] { return window->property("screen").toString() == "bank"; }, 4000))
        return 108;
    if (!waitForStack(window))
        return 109;
    auto *bankSearch = waitForItem(window, QStringLiteral("bankSearch"));
    bankEmptyState = waitForItem(window, QStringLiteral("bankEmptyState"));
    if (!bankSearch || !bankEmptyState)
        return 110;
    bankSearch->setProperty("text", QStringLiteral("no matching prompt"));
    if (!waitUntil([&] { return controller.bankFilter()->rowCount() == 0; }))
        return 111;
    if (!bankEmptyState->isVisible()
        || bankEmptyState->property("text").toString() != QStringLiteral("Nothing matches this search."))
        return 112;
    bankSearch->setProperty("text", QString());
    if (!waitUntil([&] { return controller.bankFilter()->rowCount() == 2; }))
        return 113;
    if (!clickNamed(window, QStringLiteral("nav-dashboard")))
        return 114;
    if (!waitUntil([&] { return window->property("screen").toString() == "dashboard"; }, 4000))
        return 115;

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
    if (!clickNamed(window, QStringLiteral("nextQuestion")))
        return 117;
    auto *descriptiveAnswer = waitForItem(window, QStringLiteral("typedAnswer"));
    if (!descriptiveAnswer || !descriptiveAnswer->isVisible())
        return 118;
    if (!clickItem(window, descriptiveAnswer))
        return 119;
    const QString longAnswer = QStringLiteral("first line has detail\nsecond line has more detail");
    if (!descriptiveAnswer->property("activeFocus").toBool())
        return 122;
    descriptiveAnswer->setProperty("text", longAnswer);
    QCoreApplication::processEvents();
    if (!waitUntil([&] { return controller.exam()->current().value(QStringLiteral("typed")).toString()
                                  == longAnswer; }))
        return 120;
    if (!clickNamed(window, QStringLiteral("submitExamination")))
        return 24;
    if (!waitUntil([&] { return controller.exam()->completed(); }))
        return 25;
    if (!waitUntil([&] { return window->property("screen").toString() == "results"; }, 4000))
        return 26;
    const auto result = controller.exam()->result();
    if (result.value(QStringLiteral("points")).toDouble() != 1
        || result.value(QStringLiteral("maxPoints")).toDouble() != 1
        || result.value(QStringLiteral("correct")).toInt() != 1
        || result.value(QStringLiteral("pending")).toInt() != 1
        || result.value(QStringLiteral("total")).toInt() != 2)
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
    accuracyRing = waitForItem(window, QStringLiteral("dashboardAccuracyRing"));
    if (!waitUntil([&] {
            return accuracyRing && accuracyRing->property("title").toString() == QStringLiteral("100%");
        }))
        return 116;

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
    if (!dashboardNavigation || !dashboardNavigation->property("active").toBool())
        return 91;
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
    auto *setsNavigation = waitForItem(window, QStringLiteral("nav-sets"));
    if (!setsNavigation || !setsNavigation->property("active").toBool())
        return 94;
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
    dashboardScroll = waitForItem(window, QStringLiteral("dashboardScroll"));
    if (!dashboardScroll)
        return 96;
    if (!scrollIntoView(dashboardScroll, recent))
        return 96;
    const auto recentPosition = recent->mapToItem(dashboardScroll, QPointF(0, 0));
    if (recentPosition.y() < 0 || recentPosition.y() + recent->height() > dashboardScroll->height()) {
        std::fprintf(stderr, "recent y=%f h=%f viewport=%f\n", recentPosition.y(),
                     recent->height(), dashboardScroll->height());
        return 95;
    }
    if (!clickItem(window, recent))
        return 97;
    if (!waitUntil([&] { return window->property("screen").toString() == "results"; }, 4000))
        return 39;
    if (!waitForItem(window, QStringLiteral("resultsDone")))
        return 40;
    if (!waitUntil([&] { return !controller.history()->busy(); }))
        return 76;
    QSignalSpy reviewSpy(controller.history(), &HistoryModel::reviewCompleted);
    auto *resultsRoot = waitForItem(window, QStringLiteral("historicalResultsScreenRoot"));
    const auto reviewRows = controller.history()->at(0).value(QStringLiteral("rows")).toList();
    const auto reviewedItems = resultsRoot ? resultsRoot->property("items").toList() : QVariantList{};
    if (!resultsRoot || reviewRows.size() != 2 || reviewedItems.size() != 2)
        return 77;
    if (reviewedItems.at(1).toMap().value(QStringLiteral("answer")).toString() != longAnswer)
        return 121;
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
