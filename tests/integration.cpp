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
#include <QFile>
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
#include <cstdlib>
#include <cstdio>
#include <functional>

Q_IMPORT_QML_PLUGIN(Hasu_MotionPlugin)

namespace {

QStringList problems;

#define INTEGRATION_ASSERT(condition)                                                        \
    do {                                                                                     \
        if (!(condition)) {                                                                  \
            std::fprintf(stderr, "Integration assertion failed at %s:%d: %s\n", __FILE__, \
                         __LINE__, #condition);                                               \
            return EXIT_FAILURE;                                                             \
        }                                                                                    \
    } while (false)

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
    INTEGRATION_ASSERT(client.open(hasu::databasePath(directory)));
    const auto summary = client.call(QStringLiteral("workspace.summary"));
    INTEGRATION_ASSERT(summary.ok
                       && summary.document.object().value(QStringLiteral("questionCount")).toInt()
                              == 2);
    const auto last = summary.document.object().value(QStringLiteral("lastResult")).toObject();
    INTEGRATION_ASSERT(last.value(QStringLiteral("points")).toDouble() == 1
                       && last.value(QStringLiteral("correct")).toInt() == 1);
    const auto history = client.call(QStringLiteral("attempt.history"));
    INTEGRATION_ASSERT(history.ok && history.document.array().size() == 1);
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
        INTEGRATION_ASSERT(reopened.themeMode() == 1 && !reopened.dark()
                           && reopened.reducedMotion() && reopened.onboarded()
                           && reopened.workspacePath() == workspacePath);
        reopened.setThemeMode(2);
    }
    {
        AppSettings updated;
        INTEGRATION_ASSERT(updated.themeMode() == 2 && updated.dark()
                           && updated.reducedMotion() && updated.onboarded()
                           && updated.workspacePath() == workspacePath);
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
    INTEGRATION_ASSERT(workspace.isValid() && isolated.isValid() && config.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, config.path());
    { QSettings raw; raw.clear(); }
    INTEGRATION_ASSERT(verifySettingsPersistence(
                           QDir(config.path()).filePath(QStringLiteral("saved-workspace")))
                       == 0);

    qInstallMessageHandler(collectMessage);

    AppSettings settings;
    App controller(&settings, workspace.path(), true);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.workspace()->isOpen(); }));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->loaded() && controller.sets()->loaded()
               && controller.history()->loaded() && controller.analytics()->loaded();
    }));
    INTEGRATION_ASSERT(controller.workspace()->compatible() && !controller.workspace()->busy());
    INTEGRATION_ASSERT(controller.workspace()->questionCount() == 0
                       && controller.bank()->count() == 0);

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlEngine::warnings, [](const QList<QQmlError> &warnings) {
        for (const auto &warning : warnings)
            problems.append(warning.toString());
    });
    exposeApp(&engine, &controller);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    INTEGRATION_ASSERT(!engine.rootObjects().isEmpty());
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    INTEGRATION_ASSERT(window && QTest::qWaitForWindowExposed(window));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));
    auto *navigationIsland = waitForItem(window, QStringLiteral("navigationIsland"));
    auto *dashboardScroll = waitForItem(window, QStringLiteral("dashboardScroll"));
    INTEGRATION_ASSERT(navigationIsland && dashboardScroll);
    window->resize(1024, 680);
    QCoreApplication::processEvents();
    const auto islandPosition = navigationIsland->mapToItem(window->contentItem(), QPointF(0, 0));
    INTEGRATION_ASSERT(islandPosition.x() >= 0 && islandPosition.y() >= 0
                       && islandPosition.x() + navigationIsland->width()
                              <= window->contentItem()->width()
                       && islandPosition.y() + navigationIsland->height()
                              <= window->contentItem()->height());
    const auto scrollPosition = dashboardScroll->mapToItem(window->contentItem(), QPointF(0, 0));
    INTEGRATION_ASSERT(scrollPosition.y() + dashboardScroll->height() <= islandPosition.y());
    auto *dashboardNavigation = waitForItem(window, QStringLiteral("nav-dashboard"));
    INTEGRATION_ASSERT(dashboardNavigation && dashboardNavigation->property("active").toBool());
    auto *accuracyRing = waitForItem(window, QStringLiteral("dashboardAccuracyRing"));
    INTEGRATION_ASSERT(accuracyRing
                       && accuracyRing->property("caption").toString()
                              == QStringLiteral("No graded answers"));
    window->resize(1360, 860);
    QCoreApplication::processEvents();

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] { return window->property("screen").toString() == "bank"; },
                                 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *bankEmptyState = waitForItem(window, QStringLiteral("bankEmptyState"));
    INTEGRATION_ASSERT(bankEmptyState && bankEmptyState->isVisible()
                       && bankEmptyState->property("text").toString()
                              == QStringLiteral("No questions yet. Import a file to begin."));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-progress")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "progress";
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *historyEmptyState = waitForItem(window, QStringLiteral("historyEmptyState"));
    auto *progressAnalyticsState = waitForItem(window, QStringLiteral("progressAnalyticsState"));
    INTEGRATION_ASSERT(historyEmptyState && historyEmptyState->isVisible()
                       && historyEmptyState->property("text").toString()
                              == QStringLiteral(
                                      "Attempts appear here after Kernel records a completed examination.")
                       && progressAnalyticsState && !progressAnalyticsState->isVisible());
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));

    QTemporaryFile cancellationFixture;
    INTEGRATION_ASSERT(cancellationFixture.open());
    QByteArray cancellationPayload("[");
    for (int i = 0; i < 20000; ++i) {
        if (i > 0)
            cancellationPayload.append(',');
        cancellationPayload += R"({"uid":"cancel-)";
        cancellationPayload += QByteArray::number(i);
        cancellationPayload += R"(","prompt":"Cancellation fixture","choices":["A","B"],"correct":[0],"section":"Cancellation","type":"choice"})";
    }
    cancellationPayload.append(']');
    cancellationFixture.write(cancellationPayload);
    cancellationFixture.flush();
    QSignalSpy cancelledImport(controller.transfer(), &Transfer::imported);
    controller.transfer()->importUrl(QUrl::fromLocalFile(cancellationFixture.fileName()));
    controller.transfer()->cancel();
    INTEGRATION_ASSERT(waitUntil([&] { return !controller.transfer()->busy(); }, 10000));
    INTEGRATION_ASSERT(controller.transfer()->error().contains(QStringLiteral("cancel"),
                                                              Qt::CaseInsensitive));
    INTEGRATION_ASSERT(cancelledImport.isEmpty());
    controller.bank()->load();
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->loaded() && !controller.bank()->busy(); }));
    INTEGRATION_ASSERT(controller.bank()->count() == 0);

    // Import through the worker and confirm the original payload survives.
    QTemporaryFile fixture;
    INTEGRATION_ASSERT(fixture.open());
    fixture.write(R"([{"uid":"integration","prompt":"Which label is second?","choices":["One","Two"],"correct":[1],"section":"Demo","type":"choice"},{"uid":"descriptive","prompt":"Explain your reasoning in detail.","section":"Demo","type":"descriptive"}])");
    fixture.flush();
    bool sawTransferProgress = false;
    QObject::connect(controller.transfer(), &Transfer::progressChanged, &controller, [&] {
        sawTransferProgress = sawTransferProgress
                              || (controller.transfer()->busy()
                                  && controller.transfer()->progress() > 0.0);
    });
    QSignalSpy imported(controller.transfer(), &Transfer::imported);
    controller.transfer()->importUrl(QUrl::fromLocalFile(fixture.fileName()));
    INTEGRATION_ASSERT(waitUntil([&] { return imported.count() == 1; }));
    INTEGRATION_ASSERT(sawTransferProgress);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->count() == 2; }));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.workspace()->questionCount() == 2; }));
    const auto row = controller.bank()->at(0).value(QStringLiteral("row")).toLongLong();
    INTEGRATION_ASSERT(controller.bank()->recordForRow(row).value(QStringLiteral("uid")).toString()
                       == QStringLiteral("integration"));
    QTemporaryDir exportDirectory;
    INTEGRATION_ASSERT(exportDirectory.isValid());
    const auto exportPath = QDir(exportDirectory.path()).filePath(QStringLiteral("questions.json"));
    QSignalSpy exported(controller.transfer(), &Transfer::exported);
    sawTransferProgress = false;
    controller.transfer()->exportUrl(QUrl::fromLocalFile(exportPath));
    INTEGRATION_ASSERT(waitUntil([&] { return exported.count() == 1; }));
    INTEGRATION_ASSERT(sawTransferProgress);
    const auto exportResult = exported.takeFirst();
    INTEGRATION_ASSERT(exportResult.at(0).toInt() == 2
                       && exportResult.at(1).toString() == exportPath);
    QFile exportedFile(exportPath);
    INTEGRATION_ASSERT(exportedFile.open(QIODevice::ReadOnly));
    const auto exportedDocument = QJsonDocument::fromJson(exportedFile.readAll());
    INTEGRATION_ASSERT(exportedDocument.object().value(QStringLiteral("questions")).toArray().size()
                       == 2);
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] { return window->property("screen").toString() == "bank"; },
                                 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *bankSearch = waitForItem(window, QStringLiteral("bankSearch"));
    bankEmptyState = waitForItem(window, QStringLiteral("bankEmptyState"));
    INTEGRATION_ASSERT(bankSearch && bankEmptyState);
    bankSearch->setProperty("text", QStringLiteral("no matching prompt"));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bankFilter()->rowCount() == 0; }));
    INTEGRATION_ASSERT(bankEmptyState->isVisible()
                       && bankEmptyState->property("text").toString()
                              == QStringLiteral("Nothing matches this search."));
    bankSearch->setProperty("text", QString());
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bankFilter()->rowCount() == 2; }));
    auto *bankList = waitForItem(window, QStringLiteral("bankList"));
    INTEGRATION_ASSERT(bankList && bankList->property("activeFocusOnTab").toBool());
    bankList->forceActiveFocus();
    INTEGRATION_ASSERT(waitUntil([&] { return bankList->property("activeFocus").toBool(); }));
    QTest::keyClick(window, Qt::Key_Down);
    INTEGRATION_ASSERT(waitUntil([&] { return bankList->property("currentIndex").toInt() == 1; }));
    QTest::keyClick(window, Qt::Key_Up);
    INTEGRATION_ASSERT(waitUntil([&] { return bankList->property("currentIndex").toInt() == 0; }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));

    // Dashboard -> setup -> exam.
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("dashboardStart")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "examSetup";
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("startExamination")));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->active(); }));
    INTEGRATION_ASSERT(waitUntil([&] { return window->property("screen").toString() == "exam"; },
                                 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(waitForItem(window, QStringLiteral("option-1")));
    INTEGRATION_ASSERT(!controller.exam()->current().value(QStringLiteral("prompt")).toString()
                            .isEmpty());
    INTEGRATION_ASSERT(!controller.exam()->delivered().first().toMap().contains(
            QStringLiteral("correct")));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("option-1")));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->answeredCount() == 1; }, 2000));
    auto *examNavigator = waitForItem(window, QStringLiteral("examNavigator"));
    INTEGRATION_ASSERT(examNavigator && examNavigator->property("activeFocusOnTab").toBool());
    examNavigator->forceActiveFocus();
    INTEGRATION_ASSERT(waitUntil([&] { return examNavigator->property("activeFocus").toBool(); }));
    QTest::keyClick(window, Qt::Key_Right);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->index() == 1; }));
    QTest::keyClick(window, Qt::Key_Left);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->index() == 0; }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nextQuestion")));
    auto *descriptiveAnswer = waitForItem(window, QStringLiteral("typedAnswer"));
    INTEGRATION_ASSERT(descriptiveAnswer && descriptiveAnswer->isVisible());
    INTEGRATION_ASSERT(clickItem(window, descriptiveAnswer));
    const QString longAnswer = QStringLiteral("first line has detail\nsecond line has more detail");
    INTEGRATION_ASSERT(descriptiveAnswer->property("activeFocus").toBool());
    descriptiveAnswer->setProperty("text", longAnswer);
    QCoreApplication::processEvents();
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.exam()->current().value(QStringLiteral("typed")).toString() == longAnswer;
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("submitExamination")));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->completed(); }));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "results";
    }, 4000));
    const auto result = controller.exam()->result();
    INTEGRATION_ASSERT(result.value(QStringLiteral("points")).toDouble() == 1
                       && result.value(QStringLiteral("maxPoints")).toDouble() == 1
                       && result.value(QStringLiteral("correct")).toInt() == 1
                       && result.value(QStringLiteral("pending")).toInt() == 1
                       && result.value(QStringLiteral("total")).toInt() == 2);
    INTEGRATION_ASSERT(result.value(QStringLiteral("states")).toList().first().toString()
                       == QStringLiteral("correct"));
    INTEGRATION_ASSERT(waitForItem(window, QStringLiteral("resultsDone")));

    // Leave the immediate review without treating the attempt as active.
    controller.exam()->reset();
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.history()->count() == 1; }));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.analytics()->graded() == 1; }));
    INTEGRATION_ASSERT(controller.analytics()->accuracy() == 1.0);
    accuracyRing = waitForItem(window, QStringLiteral("dashboardAccuracyRing"));
    INTEGRATION_ASSERT(waitUntil([&] {
        return accuracyRing && accuracyRing->property("title").toString()
                   == QStringLiteral("100%");
    }));

    // Every top-level screen instantiates without QML errors.
    const QStringList tabs{QStringLiteral("bank"), QStringLiteral("sets"), QStringLiteral("progress"),
                           QStringLiteral("settings")};
    for (const auto &tab : tabs) {
        INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-") + tab));
        INTEGRATION_ASSERT(waitUntil([&] {
            return window->property("screen").toString() == tab;
        }, 4000));
        QTest::qWait(150);
        if (tab == QStringLiteral("progress")) {
            auto *attempt = waitForItem(window, QStringLiteral("historyAttempt-0"));
            INTEGRATION_ASSERT(attempt && attempt->property("activeFocusOnTab").toBool());
            attempt->forceActiveFocus();
            INTEGRATION_ASSERT(waitUntil([&] { return attempt->property("activeFocus").toBool(); }));
            QTest::keyClick(window, Qt::Key_Return);
            INTEGRATION_ASSERT(waitUntil([&] {
                return window->property("screen").toString() == "results";
            }, 4000));
            INTEGRATION_ASSERT(QMetaObject::invokeMethod(window, "back"));
            INTEGRATION_ASSERT(waitUntil([&] {
                return window->property("screen").toString() == "progress";
            }, 4000));
            INTEGRATION_ASSERT(waitForStack(window));
        }
    }

    // Transfer and the four-stage study-set wizard instantiate and save.
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("dashboardImport")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "transfer";
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(dashboardNavigation && dashboardNavigation->property("active").toBool());
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-sets")));
    INTEGRATION_ASSERT(waitUntil([&] { return window->property("screen").toString() == "sets"; },
                                 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("newSet")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "setWizard";
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *setsNavigation = waitForItem(window, QStringLiteral("nav-sets"));
    INTEGRATION_ASSERT(setsNavigation && setsNavigation->property("active").toBool());
    for (int step = 0; step < 3; ++step) {
        INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("wizardNext")));
        QTest::qWait(120);
    }
    auto *nameField = waitForItem(window, QStringLiteral("setName"));
    INTEGRATION_ASSERT(nameField);
    nameField->setProperty("text", QStringLiteral("Integration set"));
    QCoreApplication::processEvents();
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("wizardNext")));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.sets()->count() == 1; }, 5000));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.sets()->loaded() && !controller.sets()->busy(); }));
    INTEGRATION_ASSERT(waitUntil([&] { return window->property("screen").toString() == "sets"; },
                                 4000));
    INTEGRATION_ASSERT(waitForStack(window));

    // Historical review reads the persisted attempt and the preserved bank row.
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *recent = waitForItem(window, QStringLiteral("recentAttempt-0"));
    INTEGRATION_ASSERT(recent);
    dashboardScroll = waitForItem(window, QStringLiteral("dashboardScroll"));
    INTEGRATION_ASSERT(dashboardScroll);
    INTEGRATION_ASSERT(scrollIntoView(dashboardScroll, recent));
    const auto recentPosition = recent->mapToItem(dashboardScroll, QPointF(0, 0));
    if (recentPosition.y() < 0 || recentPosition.y() + recent->height() > dashboardScroll->height()) {
        std::fprintf(stderr, "recent y=%f h=%f viewport=%f\n", recentPosition.y(),
                     recent->height(), dashboardScroll->height());
        INTEGRATION_ASSERT(recentPosition.y() >= 0
                           && recentPosition.y() + recent->height() <= dashboardScroll->height());
    }
    INTEGRATION_ASSERT(clickItem(window, recent));
    INTEGRATION_ASSERT(waitUntil([&] { return window->property("screen").toString() == "results"; },
                                 4000));
    INTEGRATION_ASSERT(waitForItem(window, QStringLiteral("resultsDone")));
    INTEGRATION_ASSERT(waitUntil([&] { return !controller.history()->busy(); }));
    QSignalSpy reviewSpy(controller.history(), &HistoryModel::reviewCompleted);
    auto *resultsRoot = waitForItem(window, QStringLiteral("historicalResultsScreenRoot"));
    const auto reviewRows = controller.history()->at(0).value(QStringLiteral("rows")).toList();
    const auto reviewedItems = resultsRoot ? resultsRoot->property("items").toList() : QVariantList{};
    INTEGRATION_ASSERT(resultsRoot && reviewRows.size() == 2 && reviewedItems.size() == 2);
    INTEGRATION_ASSERT(reviewedItems.at(1).toMap().value(QStringLiteral("answer")).toString()
                       == longAnswer);
    const auto reviewRow = reviewRows.first().toLongLong();
    INTEGRATION_ASSERT(QMetaObject::invokeMethod(
            resultsRoot, "rate", Qt::DirectConnection,
            Q_ARG(QVariant, QVariant::fromValue<qlonglong>(reviewRow)),
            Q_ARG(QVariant, QVariant(QStringLiteral("Good")))));
    INTEGRATION_ASSERT(waitUntil([&] { return reviewSpy.count() == 1; }, 5000));
    const auto reviewResult = reviewSpy.takeFirst().at(1).toMap();
    INTEGRATION_ASSERT(reviewResult.value(QStringLiteral("ok")).toBool());
    INTEGRATION_ASSERT(waitUntil([&] { return !controller.history()->busy(); }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-settings")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "settings";
    }, 4000));

    // Workspace switching clears every projection.
    QSignalSpy opened(controller.workspace(), &Workspace::opened);
    QTemporaryDir superseded;
    INTEGRATION_ASSERT(superseded.isValid());
    INTEGRATION_ASSERT(waitUntil([&] { return !controller.sets()->busy(); }));
    QSignalSpy staleReview(controller.history(), &HistoryModel::reviewCompleted);
    const auto staleReviewJob = controller.history()->rate(reviewRow, QStringLiteral("Hard"));
    INTEGRATION_ASSERT(staleReviewJob != 0);
    QSignalSpy staleSave(controller.sets(), &StudySets::saveFinished);
    const auto staleJob = controller.sets()->save(QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Stale workspace set")},
        {QStringLiteral("count"), 1}});
    INTEGRATION_ASSERT(staleJob != 0);
    INTEGRATION_ASSERT(controller.changeWorkspace(QUrl::fromLocalFile(superseded.path())));
    INTEGRATION_ASSERT(waitUntil([&] { return staleReview.count() == 1; }));
    const auto staleReviewResult = staleReview.takeFirst();
    INTEGRATION_ASSERT(staleReviewResult.at(0).toULongLong() == staleReviewJob
                       && !staleReviewResult.at(1).toMap().value(QStringLiteral("ok")).toBool());
    INTEGRATION_ASSERT(waitUntil([&] { return staleSave.count() == 1; }));
    const auto staleResult = staleSave.takeFirst();
    INTEGRATION_ASSERT(staleResult.at(0).toULongLong() == staleJob
                       && !staleResult.at(1).toMap().value(QStringLiteral("ok")).toBool());
    const auto openedBeforeFinalSwitch = opened.count();
    INTEGRATION_ASSERT(controller.changeWorkspace(QUrl::fromLocalFile(isolated.path())));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.workspace()->isOpen() && !controller.workspace()->busy()
               && controller.workspace()->path() == isolated.path();
    }, 4000));
    INTEGRATION_ASSERT(opened.count() == openedBeforeFinalSwitch + 1);
    INTEGRATION_ASSERT(settings.workspacePath() == isolated.path());
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->count() == 0; }));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.history()->count() == 0; }));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.sets()->loaded() && !controller.sets()->busy()
               && controller.sets()->count() == 0;
    }));
    INTEGRATION_ASSERT(controller.workspace()->questionCount() == 0);

    INTEGRATION_ASSERT(!controller.changeWorkspace(QUrl()));
    INTEGRATION_ASSERT(!controller.error().isEmpty());
    auto *dismissError = waitForItem(window, QStringLiteral("dismissError"));
    INTEGRATION_ASSERT(dismissError && dismissError->property("activeFocusOnTab").toBool());
    dismissError->forceActiveFocus();
    INTEGRATION_ASSERT(waitUntil([&] { return dismissError->property("activeFocus").toBool(); }));
    QTest::keyClick(window, Qt::Key_Return);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.error().isEmpty(); }));

    // Onboarding is reachable again and returns to the dashboard.
    controller.resetOnboarding();
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "onboarding";
    }, 4000));
    controller.completeOnboarding();
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));

    controller.workspace()->closeWorkspace();
    INTEGRATION_ASSERT(waitUntil([&] {
        return !controller.workspace()->isOpen() && !controller.workspace()->busy();
    }));
    INTEGRATION_ASSERT(controller.workspace()->path().isEmpty()
                       && controller.workspace()->questionCount() == 0);

    // Relaunch verification runs in a child process against the original folder.
    QProcess restart;
    restart.setProcessChannelMode(QProcess::ForwardedChannels);
    restart.start(QCoreApplication::applicationFilePath(),
                  {QStringLiteral("--verify-restart"), workspace.path()});
    if (!restart.waitForFinished(8000)) {
        restart.kill();
        restart.waitForFinished();
        std::fprintf(stderr, "Integration assertion failed at %s:%d: restart child timed out\n",
                     __FILE__, __LINE__);
        return EXIT_FAILURE;
    }
    if (restart.exitStatus() != QProcess::NormalExit || restart.exitCode() != 0) {
        std::fprintf(stderr, "Integration assertion failed at %s:%d: restart child exited %d\n",
                     __FILE__, __LINE__, restart.exitCode());
        return EXIT_FAILURE;
    }

    if (!problems.isEmpty()) {
        std::fprintf(stderr, "%lld QML problem(s)\n", static_cast<long long>(problems.size()));
        for (const auto &problem : problems)
            std::fprintf(stderr, "  %s\n", qPrintable(problem));
        return EXIT_FAILURE;
    }
    return 0;
}
