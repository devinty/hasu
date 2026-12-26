#include "analytics.hpp"
#include "app.hpp"
#include "app_settings.hpp"
#include "due_reviews.hpp"
#include "exam.hpp"
#include "history.hpp"
#include "kernel_client.hpp"
#include "kernel_worker.hpp"
#include "learning_breakdown.hpp"
#include "question_bank.hpp"
#include "study_collections.hpp"
#include "study_sets.hpp"
#include "transfer.hpp"
#include "workspace.hpp"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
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
#include <sqlite3.h>
#include <QtQml/qqmlextensionplugin.h>
#include <algorithm>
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

QQuickItem *findVisibleItem(QQuickItem *parent, const QString &name) {
    if (!parent)
        return nullptr;
    if (parent->objectName() == name && parent->isVisible())
        return parent;
    for (auto *child : parent->childItems()) {
        if (auto *found = findVisibleItem(child, name))
            return found;
    }
    return nullptr;
}

QQuickItem *currentScreen(QQuickWindow *window) {
    auto *stack = window->findChild<QQuickItem *>(QStringLiteral("stack"));
    return stack ? stack->property("currentItem").value<QQuickItem *>() : nullptr;
}

QQuickItem *findButton(QQuickItem *parent, const QString &text) {
    if (!parent)
        return nullptr;
    if (parent->property("text").toString() == text
        && parent->metaObject()->indexOfSignal("clicked()") >= 0)
        return parent;
    for (auto *child : parent->childItems()) {
        if (auto *found = findButton(child, text))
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

int importPayload(Transfer *transfer, const QByteArray &payload, int timeout = 10000) {
    QTemporaryFile file;
    if (!file.open() || file.write(payload) != payload.size() || !file.flush())
        return -1;
    QSignalSpy imported(transfer, &Transfer::imported);
    transfer->importUrl(QUrl::fromLocalFile(file.fileName()));
    if (!waitUntil([&] { return imported.count() == 1 || !transfer->error().isEmpty(); }, timeout)
        || imported.count() != 1)
        return -1;
    return imported.takeFirst().at(0).toInt();
}

QByteArray makeQuestionBank(const QByteArray &prefix, int count) {
    QByteArray payload("[");
    for (int index = 0; index < count; ++index) {
        if (index > 0)
            payload.append(',');
        const auto suffix = QByteArray::number(index);
        payload.append("{\"uid\":\"")
                .append(prefix)
                .append('-')
                .append(suffix)
                .append("\",\"opaque\":{\"exact\":9007199254740993},\"prompt\":\"Bulk question ")
                .append(suffix)
                .append("\",\"type\":\"choice\",\"choices\":[\"One\",\"Two\"],\"correct\":[0]}");
    }
    payload.append(']');
    return payload;
}

QQuickItem *waitForItem(QQuickWindow *window, const QString &name, int timeout = 6000) {
    QQuickItem *found = nullptr;
    waitUntil([&] {
        found = window->findChild<QQuickItem *>(name);
        if (!found)
            found = findItem(window->contentItem(), name);
        if (!found) {
            for (auto *candidate : QGuiApplication::allWindows()) {
                auto *popupWindow = qobject_cast<QQuickWindow *>(candidate);
                if (!popupWindow)
                    continue;
                found = popupWindow->findChild<QQuickItem *>(name);
                if (!found)
                    found = findItem(popupWindow->contentItem(), name);
                if (found)
                    break;
            }
        }
        return found != nullptr;
    }, timeout);
    return found;
}

QQuickItem *waitForVisibleItem(const QString &name, int timeout = 6000) {
    QQuickItem *found = nullptr;
    waitUntil([&] {
        found = nullptr;
        for (auto *candidate : QGuiApplication::allWindows()) {
            auto *quickWindow = qobject_cast<QQuickWindow *>(candidate);
            if (quickWindow)
                found = findVisibleItem(quickWindow->contentItem(), name);
            if (found)
                break;
        }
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
    auto *targetWindow = item->window() ? item->window() : window;
    const auto point = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    if (!targetWindow->geometry().contains(point))
        return false;
    QTest::mouseClick(targetWindow, Qt::LeftButton, Qt::NoModifier, point);
    QCoreApplication::processEvents();
    return true;
}

bool clickNamed(QQuickWindow *window, const QString &name) {
    return clickItem(window, waitForVisibleItem(name));
}

bool clickDialogButton(const QString &text) {
    for (auto *candidate : QGuiApplication::allWindows()) {
        auto *window = qobject_cast<QQuickWindow *>(candidate);
        if (window) {
            if (auto *button = findButton(window->contentItem(), text))
                return clickItem(window, button);
        }
    }
    return false;
}

bool typeText(QQuickWindow *window, const QString &text) {
    for (const auto character : text) {
        Qt::Key key = Qt::Key_unknown;
        Qt::KeyboardModifiers modifiers = Qt::NoModifier;
        if (character.isLetter()) {
            key = static_cast<Qt::Key>(Qt::Key_A + character.toLower().unicode() - 'a');
            if (character.isUpper())
                modifiers |= Qt::ShiftModifier;
        } else if (character.isDigit()) {
            key = static_cast<Qt::Key>(Qt::Key_0 + character.unicode() - '0');
        } else if (character == QLatin1Char('/')) {
            key = Qt::Key_Slash;
        } else if (character == QLatin1Char('.')) {
            key = Qt::Key_Period;
        } else if (character == QLatin1Char('-')) {
            key = Qt::Key_Minus;
        } else if (character == QLatin1Char('_')) {
            key = Qt::Key_Minus;
            modifiers |= Qt::ShiftModifier;
        } else {
            return false;
        }
        QTest::keyClick(window, key, modifiers);
    }
    return true;
}

bool invokeDropRoute(QQuickWindow *window, QQuickItem *target, const QUrl &url) {
    if (!window || !target || !target->isVisible() || !target->isEnabled())
        return false;
    auto *screen = window->findChild<QObject *>(QStringLiteral("transferScreenRoot"));
    const QVariantList urls{QVariant::fromValue(url)};
    return screen && QMetaObject::invokeMethod(
                              screen, "importDroppedUrls", Qt::DirectConnection,
                              Q_ARG(QVariant, QVariant::fromValue(urls)));
}

bool scrollIntoView(QQuickItem *viewport, QQuickItem *item) {
    QQuickItem *flickable = nullptr;
    if (viewport->metaObject()->indexOfProperty("contentY") >= 0
        && viewport->property("contentHeight").toReal() > viewport->height()) {
        flickable = viewport;
    } else {
        for (auto *candidate : viewport->findChildren<QQuickItem *>()) {
            if (candidate->metaObject()->indexOfProperty("contentY") < 0
                || candidate->height() <= 0
                || candidate->property("contentHeight").toReal() <= candidate->height())
                continue;
            if (!flickable || candidate->height() > flickable->height())
                flickable = candidate;
        }
    }
    if (!flickable)
        return false;

    const auto position = item->mapToItem(viewport, QPointF(0, 0));
    const auto contentHeight = flickable->property("contentHeight").toReal();
    const auto maxY = qMax(0.0, contentHeight - flickable->height());
    auto desiredY = flickable->property("contentY").toReal();
    if (position.y() < 0)
        desiredY += position.y();
    else if (position.y() + item->height() > viewport->height())
        desiredY += position.y() + item->height() - viewport->height();
    desiredY = qBound(0.0, desiredY, maxY);
    flickable->setProperty("contentY", desiredY);
    if (auto *window = viewport->window()) {
        QSignalSpy frameSwapped(window, &QQuickWindow::frameSwapped);
        window->requestUpdate();
        frameSwapped.wait(500);
    }
    return waitUntil([&] {
        const auto visiblePosition = item->mapToItem(viewport, QPointF(0, 0));
        return visiblePosition.y() >= 0
               && visiblePosition.y() + item->height() <= viewport->height();
    }, 1000);
}

bool sqliteExecute(const QString &path, const char *sql) {
    sqlite3 *database = nullptr;
    const auto encodedPath = QFile::encodeName(path);
    if (sqlite3_open(encodedPath.constData(), &database) != SQLITE_OK) {
        sqlite3_close(database);
        return false;
    }
    char *message = nullptr;
    const auto result = sqlite3_exec(database, sql, nullptr, nullptr, &message);
    if (result != SQLITE_OK)
        std::fprintf(stderr, "test fixture SQL failed: %s\n", message ? message : "unknown");
    sqlite3_free(message);
    sqlite3_close(database);
    return result == SQLITE_OK;
}

int sqliteSchemaVersion(const QString &path) {
    sqlite3 *database = nullptr;
    const auto encodedPath = QFile::encodeName(path);
    if (sqlite3_open_v2(encodedPath.constData(), &database, SQLITE_OPEN_READONLY, nullptr)
        != SQLITE_OK) {
        sqlite3_close(database);
        return -1;
    }
    sqlite3_stmt *statement = nullptr;
    const auto prepared = sqlite3_prepare_v2(database, "PRAGMA user_version", -1,
                                             &statement, nullptr);
    const auto stepped = prepared == SQLITE_OK ? sqlite3_step(statement) : prepared;
    const auto version = stepped == SQLITE_ROW ? sqlite3_column_int(statement, 0) : -1;
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return version;
}

QString sqliteIntegrity(const QString &path) {
    sqlite3 *database = nullptr;
    const auto encodedPath = QFile::encodeName(path);
    if (sqlite3_open_v2(encodedPath.constData(), &database, SQLITE_OPEN_READONLY, nullptr)
        != SQLITE_OK) {
        sqlite3_close(database);
        return {};
    }
    sqlite3_stmt *statement = nullptr;
    const auto prepared = sqlite3_prepare_v2(database, "PRAGMA integrity_check", -1,
                                             &statement, nullptr);
    const auto stepped = prepared == SQLITE_OK ? sqlite3_step(statement) : prepared;
    const auto result = stepped == SQLITE_ROW
                                ? QString::fromUtf8(reinterpret_cast<const char *>(
                                                            sqlite3_column_text(statement, 0)))
                                : QString{};
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return result;
}

bool createSchemaThreeWorkspace(const QString &directory) {
    hasu::Client client;
    if (!client.open(hasu::databasePath(directory)))
        return false;
    const auto invoke = [&client](const QString &operation, const QJsonObject &request) {
        return client.call(operation, QJsonDocument(request));
    };
    const QJsonObject original{{QStringLiteral("uid"), QStringLiteral("migration-question")},
                               {QStringLiteral("prompt"), QStringLiteral("Before migration")},
                               {QStringLiteral("type"), QStringLiteral("choice")},
                               {QStringLiteral("choices"), QJsonArray{QStringLiteral("A"),
                                                                       QStringLiteral("B")}},
                               {QStringLiteral("correct"), QJsonArray{0}},
                               {QStringLiteral("section"), QStringLiteral("Migration")},
                               {QStringLiteral("extra"), QStringLiteral("preserved field")}};
    const auto imported = client.call(QStringLiteral("question.import"),
                                      QJsonDocument(QJsonArray{original}));
    if (!imported.ok || imported.document.object().value(QStringLiteral("added")).toInt() != 1)
        return false;
    const auto profile = invoke(QStringLiteral("profile.save"),
                                QJsonObject{{QStringLiteral("id"), QStringLiteral("legacy-profile")},
                                            {QStringLiteral("count"), 1}});
    const auto set = invoke(QStringLiteral("study.save"),
                            QJsonObject{{QStringLiteral("id"), QStringLiteral("legacy-set")},
                                        {QStringLiteral("rows"), QJsonArray{1}}});
    const auto started = invoke(QStringLiteral("exam.start"),
                                QJsonObject{{QStringLiteral("count"), 1}});
    if (!profile.ok || !set.ok || !started.ok)
        return false;
    const auto session = started.document.object().value(QStringLiteral("session")).toInteger();
    if (session <= 0)
        return false;
    const auto completed = invoke(QStringLiteral("exam.complete"),
                                  QJsonObject{{QStringLiteral("session"), session},
                                              {QStringLiteral("responses"),
                                               QJsonArray{QJsonObject{
                                                       {QStringLiteral("selection"), QJsonArray{0}},
                                                       {QStringLiteral("confidence"),
                                                        QStringLiteral("Certain")}}}}});
    const auto review = invoke(QStringLiteral("review.record"),
                               QJsonObject{{QStringLiteral("row"), 1},
                                           {QStringLiteral("rating"), QStringLiteral("Again")},
                                           {QStringLiteral("now"), 0}});
    QJsonObject revised = original;
    revised.insert(QStringLiteral("prompt"), QStringLiteral("After migration"));
    const auto changed = invoke(QStringLiteral("question.revise"),
                                QJsonObject{{QStringLiteral("row"), 1},
                                            {QStringLiteral("revision"), 1},
                                            {QStringLiteral("question"), revised}});
    if (!completed.ok || !review.ok || !changed.ok)
        return false;
    client.close();
    return sqliteExecute(hasu::databasePath(directory),
                         "DROP INDEX active_questions;"
                         "DROP INDEX review_due;"
                         "DROP TABLE study_set;"
                         "ALTER TABLE question DROP COLUMN deleted;"
                         "PRAGMA user_version=3;");
}

bool waitForWorkerCall(KernelWorker *worker, const QString &workspacePath,
                       const QString &operation, const QJsonObject &request,
                       QJsonDocument *response) {
    QSignalSpy finished(worker, &KernelWorker::finished);
    const auto id = worker->submitCall(operation, workspacePath, QJsonDocument(request));
    if (!waitUntil([&] { return finished.count() > 0; }, 5000))
        return false;
    const auto result = finished.takeFirst();
    if (result.at(0).toULongLong() != id || !result.at(1).toBool())
        return false;
    if (response)
        *response = result.at(2).value<QJsonDocument>();
    return true;
}

bool openWorkerWorkspace(KernelWorker *worker, const QString &workspacePath) {
    QSignalSpy finished(worker, &KernelWorker::finished);
    const auto id = worker->submit(KernelWorker::Task::OpenWorkspace, workspacePath);
    if (!waitUntil([&] { return finished.count() > 0; }, 5000))
        return false;
    const auto result = finished.takeFirst();
    return result.at(0).toULongLong() == id && result.at(1).toBool();
}

bool closeWorkerWorkspace(KernelWorker *worker, const QString &workspacePath) {
    QSignalSpy finished(worker, &KernelWorker::finished);
    const auto id = worker->submit(KernelWorker::Task::CloseWorkspace, workspacePath);
    if (!waitUntil([&] { return finished.count() > 0; }, 5000))
        return false;
    const auto result = finished.takeFirst();
    return result.at(0).toULongLong() == id && result.at(1).toBool();
}

bool verifySchemaFourData(KernelWorker *worker, const QString &workspacePath) {
    QJsonDocument response;
    if (!waitForWorkerCall(worker, workspacePath,
                           QStringLiteral("question.page"),
                           QJsonObject{{QStringLiteral("limit"), 10}}, &response))
        return false;
    const auto page = response.object();
    const auto items = page.value(QStringLiteral("items")).toArray();
    if (items.size() != 1
        || items.first().toObject().value(QStringLiteral("revision")).toInt() != 2
        || items.first().toObject().value(QStringLiteral("question")).toObject()
                   .value(QStringLiteral("prompt")).toString() != QStringLiteral("After migration")
        || items.first().toObject().value(QStringLiteral("question")).toObject()
                   .value(QStringLiteral("extra")).toString() != QStringLiteral("preserved field"))
        return false;
    const auto row = items.first().toObject().value(QStringLiteral("row")).toInteger();
    if (!waitForWorkerCall(worker, workspacePath,
                           QStringLiteral("question.revisions"),
                           QJsonObject{{QStringLiteral("row"), row}}, &response)
        || response.array().size() != 2)
        return false;
    if (!waitForWorkerCall(worker, workspacePath,
                           QStringLiteral("profile.list"), {}, &response)
        || response.array().size() != 1
        || response.array().first().toObject().value(QStringLiteral("id")).toString()
                   != QStringLiteral("legacy-profile"))
        return false;
    if (!waitForWorkerCall(worker, workspacePath,
                           QStringLiteral("review.due"),
                           QJsonObject{{QStringLiteral("now"), 253402300799999LL}}, &response)
        || response.array().size() != 1
        || response.array().first().toObject().value(QStringLiteral("row")).toInteger() != row)
        return false;
    if (!waitForWorkerCall(worker, workspacePath,
                           QStringLiteral("attempt.page"),
                           QJsonObject{{QStringLiteral("limit"), 10}}, &response)
        || response.object().value(QStringLiteral("items")).toArray().size() != 1)
        return false;
    const auto sessionId = response.object().value(QStringLiteral("items")).toArray().first()
                                  .toObject().value(QStringLiteral("session")).toInteger();
    if (!waitForWorkerCall(worker, workspacePath,
                           QStringLiteral("exam.review"),
                           QJsonObject{{QStringLiteral("session"), sessionId}}, &response))
        return false;
    const auto reviewed = response.object().value(QStringLiteral("questions")).toArray();
    return reviewed.size() == 1
           && reviewed.first().toObject().value(QStringLiteral("prompt")).toString()
                      == QStringLiteral("Before migration")
           && response.object().value(QStringLiteral("result")).toObject()
                          .value(QStringLiteral("correct")).toInt() == 1;
}

int verifyRestart(const QString &directory) {
    hasu::Client client;
    INTEGRATION_ASSERT(client.open(hasu::databasePath(directory)));
    const auto summary = client.call(QStringLiteral("workspace.summary"));
    INTEGRATION_ASSERT(summary.ok
                       && summary.document.object().value(QStringLiteral("questionCount")).toInt()
                              == 4);
    const auto last = summary.document.object().value(QStringLiteral("lastResult")).toObject();
    INTEGRATION_ASSERT(last.value(QStringLiteral("points")).toDouble() == 2
                       && last.value(QStringLiteral("correct")).toInt() == 2);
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

    {
        QTemporaryDir legacySource;
        QTemporaryDir migrationCopy;
        INTEGRATION_ASSERT(legacySource.isValid() && migrationCopy.isValid());
        INTEGRATION_ASSERT(createSchemaThreeWorkspace(legacySource.path()));
        const auto sourceDatabase = hasu::databasePath(legacySource.path());
        const auto migrationDatabase = hasu::databasePath(migrationCopy.path());
        INTEGRATION_ASSERT(sqliteSchemaVersion(sourceDatabase) == 3
                           && sqliteIntegrity(sourceDatabase) == QStringLiteral("ok")
                           && QFile::copy(sourceDatabase, migrationDatabase)
                           && sqliteSchemaVersion(migrationDatabase) == 3);

        AppSettings migrationSettings;
        migrationSettings.setOnboarded(true);
        App migrationApp(&migrationSettings, migrationCopy.path(), true);
        INTEGRATION_ASSERT(migrationApp.workspace()->upgradeWarningRequired()
                           && !migrationApp.workspace()->isOpen()
                           && migrationApp.workspace()->pendingUpgradePath() == migrationCopy.path());
        QQmlApplicationEngine migrationEngine;
        QObject::connect(&migrationEngine, &QQmlEngine::warnings,
                         [](const QList<QQmlError> &warnings) {
                             for (const auto &warning : warnings)
                                 problems.append(warning.toString());
                         });
        exposeApp(&migrationEngine, &migrationApp);
        migrationEngine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
        INTEGRATION_ASSERT(!migrationEngine.rootObjects().isEmpty());
        auto *migrationWindow =
                qobject_cast<QQuickWindow *>(migrationEngine.rootObjects().constFirst());
        INTEGRATION_ASSERT(migrationWindow && QTest::qWaitForWindowExposed(migrationWindow));
        auto *warningDialog = migrationWindow->findChild<QObject *>(
                QStringLiteral("workspaceUpgradeWarning"));
        INTEGRATION_ASSERT(warningDialog
                           && waitUntil([&] { return warningDialog->property("visible").toBool(); }));
        auto *acknowledgement = waitForItem(migrationWindow,
                                            QStringLiteral("workspaceBackupAcknowledged"));
        auto *confirmUpgrade = waitForItem(migrationWindow,
                                           QStringLiteral("confirmWorkspaceUpgrade"));
        INTEGRATION_ASSERT(acknowledgement && confirmUpgrade && !confirmUpgrade->isEnabled());
        INTEGRATION_ASSERT(clickNamed(migrationWindow, QStringLiteral("cancelWorkspaceUpgrade")));
        INTEGRATION_ASSERT(waitUntil([&] { return !warningDialog->property("visible").toBool(); })
                           && !migrationApp.workspace()->upgradeWarningRequired()
                           && !migrationApp.workspace()->isOpen()
                           && sqliteSchemaVersion(migrationDatabase) == 3);

        INTEGRATION_ASSERT(migrationApp.workspace()->openWorkspace(
                QUrl::fromLocalFile(migrationCopy.path())));
        INTEGRATION_ASSERT(waitUntil([&] { return warningDialog->property("visible").toBool(); }));
        acknowledgement = waitForItem(migrationWindow,
                                      QStringLiteral("workspaceBackupAcknowledged"));
        confirmUpgrade = waitForItem(migrationWindow, QStringLiteral("confirmWorkspaceUpgrade"));
        INTEGRATION_ASSERT(acknowledgement && clickItem(migrationWindow, acknowledgement)
                           && confirmUpgrade->isEnabled()
                           && clickItem(migrationWindow, confirmUpgrade));
        INTEGRATION_ASSERT(waitUntil([&] {
            return migrationApp.workspace()->isOpen()
                   && !migrationApp.workspace()->busy()
                   && migrationApp.workspace()->questionCount() == 1;
        }, 8000));
        INTEGRATION_ASSERT(sqliteSchemaVersion(migrationDatabase) == 4
                           && sqliteSchemaVersion(sourceDatabase) == 3
                           && migrationApp.workspace()->lastResult()
                                      .value(QStringLiteral("correct")).toInt() == 1);
        INTEGRATION_ASSERT(waitUntil([&] {
            return migrationApp.bank()->loaded() && migrationApp.bank()->count() == 1;
        }));

        KernelWorker migrationVerifier;
        INTEGRATION_ASSERT(openWorkerWorkspace(&migrationVerifier, migrationCopy.path()));
        INTEGRATION_ASSERT(verifySchemaFourData(&migrationVerifier, migrationCopy.path()));
        INTEGRATION_ASSERT(closeWorkerWorkspace(&migrationVerifier, migrationCopy.path()));
        migrationApp.workspace()->closeWorkspace();
        INTEGRATION_ASSERT(waitUntil([&] {
            return !migrationApp.workspace()->isOpen() && !migrationApp.workspace()->busy();
        }));
        INTEGRATION_ASSERT(sqliteIntegrity(migrationDatabase) == QStringLiteral("ok"));
        migrationSettings.setWorkspacePath({});
        migrationSettings.setOnboarded(false);
    }

    {
        AppSettings emptySettings;
        App emptyStart(&emptySettings, {}, false);
        QQmlApplicationEngine emptyEngine;
        exposeApp(&emptyEngine, &emptyStart);
        emptyEngine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
        INTEGRATION_ASSERT(!emptyEngine.rootObjects().isEmpty());
        auto *emptyWindow = qobject_cast<QQuickWindow *>(emptyEngine.rootObjects().constFirst());
        INTEGRATION_ASSERT(emptyWindow);
        INTEGRATION_ASSERT(waitUntil([&] {
            return emptyWindow->property("screen").toString() == QStringLiteral("onboarding");
        }));
        INTEGRATION_ASSERT(emptyStart.firstRun() && !emptyStart.workspace()->isOpen());
        INTEGRATION_ASSERT(clickNamed(emptyWindow, QStringLiteral("onboardingBegin")));
        auto *onboardingNext = waitForItem(emptyWindow, QStringLiteral("onboardingNext"));
        INTEGRATION_ASSERT(onboardingNext && !onboardingNext->isEnabled()
                           && !emptyStart.workspace()->isOpen());
        auto *onboardingChoose = waitForItem(emptyWindow, QStringLiteral("onboardingChoose"));
        INTEGRATION_ASSERT(onboardingChoose
                           && waitUntil([&] { return onboardingChoose->isVisible(); })
                           && clickItem(emptyWindow, onboardingChoose));
        auto *workspaceDialog = emptyWindow->findChild<QObject *>(
                QStringLiteral("workspaceFolderDialog"));
        INTEGRATION_ASSERT(workspaceDialog
                           && workspaceDialog->property("options").toInt() != 0
                           && waitUntil([&] {
                                  return workspaceDialog->property("visible").toBool();
                              }));
        INTEGRATION_ASSERT(QMetaObject::invokeMethod(workspaceDialog, "close",
                                                     Qt::DirectConnection));
        INTEGRATION_ASSERT(waitUntil([&] {
            return !workspaceDialog->property("visible").toBool();
        }));
    }

    AppSettings settings;
    App controller(&settings, workspace.path(), true);
    INTEGRATION_ASSERT(settings.version() == QStringLiteral("0.1.0-alpha.1")
                       && controller.version() == settings.version());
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
    auto *dashboardStart = waitForItem(window, QStringLiteral("dashboardStart"));
    auto *dashboardHistoryEmpty = waitForItem(window, QStringLiteral("dashboardHistoryEmpty"));
    INTEGRATION_ASSERT(dashboardStart && dashboardStart->isEnabled()
                       && dashboardStart->property("text").toString()
                              == QStringLiteral("Import questions")
                       && dashboardHistoryEmpty && dashboardHistoryEmpty->isVisible());
    INTEGRATION_ASSERT(clickItem(window, dashboardStart));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("dashboard");
    }));
    auto *dashboardHistoryNext = waitForItem(window, QStringLiteral("dashboardHistoryNext"));
    INTEGRATION_ASSERT(dashboardHistoryNext
                       && scrollIntoView(dashboardScroll, dashboardHistoryNext));
    const auto historyActionPosition =
            dashboardHistoryNext->mapToItem(window->contentItem(), QPointF(0, 0));
    const auto navigationPosition = navigationIsland->mapToItem(window->contentItem(), QPointF(0, 0));
    INTEGRATION_ASSERT(historyActionPosition.y() + dashboardHistoryNext->height()
                       <= navigationPosition.y());
    INTEGRATION_ASSERT(clickItem(window, dashboardHistoryNext));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("dashboard");
    }));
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
    auto *bankEmptyAction = waitForItem(window, QStringLiteral("bankEmptyAction"));
    INTEGRATION_ASSERT(bankEmptyAction && bankEmptyAction->isVisible()
                       && bankEmptyAction->property("text").toString()
                              == QStringLiteral("Import questions")
                       && clickItem(window, bankEmptyAction));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("bank");
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("bankImportButton")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *exportScopeNotice = waitForItem(window, QStringLiteral("exportScopeNotice"));
    INTEGRATION_ASSERT(exportScopeNotice && exportScopeNotice->isVisible()
                       && exportScopeNotice->property("text").toString().contains(
                                  QStringLiteral("not a workspace backup")));
    auto *importButton = waitForItem(window, QStringLiteral("importButton"));
    auto *importPathField = findItem(window->contentItem(), QStringLiteral("importPathField"));
    INTEGRATION_ASSERT(importButton && !importButton->isEnabled() && importPathField);
    auto *transferScrollView = waitForItem(window, QStringLiteral("transferScrollView"));
    INTEGRATION_ASSERT(transferScrollView);
    auto *importDialog = window->findChild<QObject *>(QStringLiteral("importFileDialog"));
    INTEGRATION_ASSERT(importDialog && importDialog->property("options").toInt() != 0);
    auto *browseImportButton = waitForItem(window, QStringLiteral("browseImportButton"));
    QSignalSpy browseClicked(browseImportButton, SIGNAL(clicked()));
    INTEGRATION_ASSERT(browseImportButton);
    INTEGRATION_ASSERT(browseClicked.isValid());
    INTEGRATION_ASSERT(scrollIntoView(transferScrollView, browseImportButton));
    INTEGRATION_ASSERT(clickItem(window, browseImportButton));
    INTEGRATION_ASSERT(browseClicked.count() == 1);
    INTEGRATION_ASSERT(waitUntil([&] { return importDialog->property("visible").toBool(); }));
    INTEGRATION_ASSERT(QMetaObject::invokeMethod(importDialog, "close", Qt::DirectConnection));
    INTEGRATION_ASSERT(waitUntil([&] { return !importDialog->property("visible").toBool(); }));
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

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-sets")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("sets");
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.sets()->loaded() && !controller.sets()->busy();
    }));
    auto *profileTab = currentScreen(window)->findChild<QQuickItem *>(
            QStringLiteral("examProfilesTab"));
    INTEGRATION_ASSERT(profileTab && clickItem(window, profileTab));
    INTEGRATION_ASSERT(waitUntil([&] {
        auto *tabs = waitForItem(window, QStringLiteral("studyLibraryTabs"));
        return tabs && tabs->property("currentIndex").toInt() == 1;
    }));
    auto *setsEmptyState = waitForItem(window, QStringLiteral("setsEmptyState"));
    auto *createFirstSet = waitForItem(window, QStringLiteral("createFirstSet"));
    INTEGRATION_ASSERT(setsEmptyState && setsEmptyState->isVisible()
                       && createFirstSet && createFirstSet->isVisible()
                       && clickItem(window, createFirstSet));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("setWizard");
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *wizardRoot = waitForItem(window, QStringLiteral("setWizardRoot"));
    auto *wizardBack = findButton(wizardRoot, QStringLiteral("Back"));
    INTEGRATION_ASSERT(wizardBack && clickItem(window, wizardBack));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("sets");
    }, 4000));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("dashboard");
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
    auto *kernelWorker = controller.findChild<KernelWorker *>();
    INTEGRATION_ASSERT(kernelWorker);
    bool importProgressObserved = false;
    QObject::connect(kernelWorker, &KernelWorker::progress, &controller,
                     [&](quint64, qint64, qint64) {
        if (controller.transfer()->busy())
            importProgressObserved = true;
    });
    controller.transfer()->importUrl(QUrl::fromLocalFile(cancellationFixture.fileName()));
    INTEGRATION_ASSERT(waitUntil([&] {
        return importProgressObserved || !controller.transfer()->busy();
    }, 30000));
    INTEGRATION_ASSERT(importProgressObserved);
    controller.transfer()->cancel();
    INTEGRATION_ASSERT(waitUntil([&] { return !controller.transfer()->busy(); }, 10000));
    INTEGRATION_ASSERT(controller.transfer()->error().contains(QStringLiteral("cancel"),
                                                              Qt::CaseInsensitive));
    INTEGRATION_ASSERT(cancelledImport.isEmpty());
    controller.bank()->load();
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->loaded() && !controller.bank()->busy(); }));
    INTEGRATION_ASSERT(controller.bank()->count() == 0);

    QTemporaryFile duplicateKeyFixture;
    INTEGRATION_ASSERT(duplicateKeyFixture.open());
    duplicateKeyFixture.write(
        R"([{"prompt":"First value","prompt":"Second value","type":"choice","choices":["One","Two"],"correct":[0]}])");
    duplicateKeyFixture.flush();
    QSignalSpy rejectedImport(controller.transfer(), &Transfer::imported);
    controller.transfer()->importUrl(QUrl::fromLocalFile(duplicateKeyFixture.fileName()));
    INTEGRATION_ASSERT(waitUntil([&] { return !controller.transfer()->busy(); }));
    INTEGRATION_ASSERT(rejectedImport.isEmpty() && !controller.transfer()->error().isEmpty());
    INTEGRATION_ASSERT(controller.bank()->count() == 0);

    // Import through the graphical selection and confirm the original payload survives.
    QTemporaryDir importFiles;
    INTEGRATION_ASSERT(importFiles.isValid());
    QTemporaryFile fixture(
            QDir(importFiles.path()).filePath(QStringLiteral("question 雪 bank-XXXXXX.json")));
    INTEGRATION_ASSERT(fixture.open());
    fixture.write(R"([{"uid":"integration","prompt":"Which label is second?","choices":["One","Two"],"correct":[1],"section":"Demo","type":"choice"},{"uid":"descriptive","prompt":"Explain your reasoning in detail.","section":"Demo","type":"descriptive"},{"uid":"zero","prompt":"What is zero?","correct":[0],"tolerance":0,"section":"Demo","type":"numerical"},{"uid":"blank","prompt":"Leave this unanswered.","correct":[1],"tolerance":0,"section":"Demo","type":"numerical"}])");
    fixture.flush();
    bool sawTransferProgress = false;
    bool sawVisibleTransferProgress = false;
    bool transferProgressInRange = true;
    QObject::connect(controller.transfer(), &Transfer::progressChanged, &controller, [&] {
        const auto progress = controller.transfer()->progress();
        transferProgressInRange = transferProgressInRange && progress >= 0.0 && progress <= 1.0;
        sawTransferProgress = sawTransferProgress
                              || (controller.transfer()->busy()
                                  && progress > 0.0);
        if (controller.transfer()->busy() && progress > 0.0) {
            auto *progressBar = findItem(window->contentItem(), QStringLiteral("importProgressBar"));
            sawVisibleTransferProgress = sawVisibleTransferProgress
                                         || (progressBar && progressBar->isVisible());
        }
    });
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("bank");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("bankImportButton")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    importPathField = waitForItem(window, QStringLiteral("importPathField"));
    importButton = waitForItem(window, QStringLiteral("importButton"));
    transferScrollView = waitForItem(window, QStringLiteral("transferScrollView"));
    INTEGRATION_ASSERT(importPathField && importButton && !importButton->isEnabled()
                       && transferScrollView);
    importDialog = window->findChild<QObject *>(QStringLiteral("importFileDialog"));
    INTEGRATION_ASSERT(importDialog);
    const auto fixtureUrl = QUrl::fromLocalFile(fixture.fileName());
    INTEGRATION_ASSERT(importDialog->setProperty(
            "currentFolder", QUrl::fromLocalFile(QFileInfo(fixture.fileName()).absolutePath())));
    INTEGRATION_ASSERT(importDialog->setProperty("selectedFile", fixtureUrl));
    browseImportButton = waitForItem(window, QStringLiteral("browseImportButton"));
    INTEGRATION_ASSERT(browseImportButton
                       && scrollIntoView(transferScrollView, browseImportButton)
                       && clickItem(window, browseImportButton));
    INTEGRATION_ASSERT(waitUntil([&] { return importDialog->property("visible").toBool(); }));
    QSignalSpy dialogAccepted(importDialog, SIGNAL(accepted()));
    INTEGRATION_ASSERT(dialogAccepted.isValid());
    INTEGRATION_ASSERT(clickDialogButton(QStringLiteral("Open")));
    INTEGRATION_ASSERT(dialogAccepted.count() == 1);
    INTEGRATION_ASSERT(importPathField->property("text").toString() == fixture.fileName());
    INTEGRATION_ASSERT(QMetaObject::invokeMethod(importDialog, "close", Qt::DirectConnection));
    INTEGRATION_ASSERT(waitUntil([&] { return !importDialog->property("visible").toBool(); }));
    INTEGRATION_ASSERT(importPathField->property("text").toString() == fixture.fileName()
                       && importButton->isEnabled());
    QSignalSpy imported(controller.transfer(), &Transfer::imported);
    INTEGRATION_ASSERT(clickItem(window, importButton));
    INTEGRATION_ASSERT(waitUntil([&] { return imported.count() == 1; }));
    INTEGRATION_ASSERT(sawTransferProgress);
    INTEGRATION_ASSERT(sawVisibleTransferProgress);
    INTEGRATION_ASSERT(transferProgressInRange);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->count() == 4; }));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.workspace()->questionCount() == 4; }));
    auto *importStatus = waitForItem(window, QStringLiteral("importStatus"));
    auto *workspaceQuestionCount = waitForItem(window, QStringLiteral("workspaceQuestionCount"));
    INTEGRATION_ASSERT(importStatus && importStatus->isVisible()
                       && importStatus->property("text").toString().contains("Added 4")
                       && workspaceQuestionCount
                       && workspaceQuestionCount->property("text").toString() == "4");
    const auto missingImportPath = QDir(workspace.path()).filePath(
            QStringLiteral("missing-import.json")).toLower();
    window->requestActivate();
    INTEGRATION_ASSERT(scrollIntoView(transferScrollView, importPathField)
                       && clickItem(window, importPathField));
    INTEGRATION_ASSERT(waitUntil([&] {
        return importPathField->property("activeFocus").toBool();
    }));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    INTEGRATION_ASSERT(typeText(window, missingImportPath));
    INTEGRATION_ASSERT(importPathField->property("text").toString() == missingImportPath
                       && importButton->isEnabled());
    INTEGRATION_ASSERT(clickItem(window, importButton));
    INTEGRATION_ASSERT(waitUntil([&] {
        return !controller.transfer()->error().isEmpty() && !controller.transfer()->busy();
    }));
    auto *importError = waitForItem(window, QStringLiteral("importError"));
    INTEGRATION_ASSERT(importError && importError->isVisible()
                       && importError->property("text").toString().contains("no longer exists")
                       && controller.workspace()->questionCount() == 4);
    auto *exportButton = waitForItem(window, QStringLiteral("exportButton"));
    auto *exportDialog = window->findChild<QObject *>(QStringLiteral("exportFileDialog"));
    INTEGRATION_ASSERT(exportButton && exportButton->isEnabled() && exportDialog
                       && exportDialog->property("options").toInt() != 0
                       && scrollIntoView(transferScrollView, exportButton));
    const auto row = controller.bank()->at(0).value(QStringLiteral("row")).toLongLong();
    INTEGRATION_ASSERT(controller.bank()->recordForRow(row).value(QStringLiteral("uid")).toString()
                       == QStringLiteral("integration"));
    QTemporaryDir exportDirectory;
    INTEGRATION_ASSERT(exportDirectory.isValid());
    const auto exportPath = QDir(exportDirectory.path()).filePath(QStringLiteral("questions.json"));
    INTEGRATION_ASSERT(exportDialog->setProperty("selectedFile",
                                                 QUrl::fromLocalFile(exportPath)));
    QSignalSpy exported(controller.transfer(), &Transfer::exported);
    QSignalSpy exportAccepted(exportDialog, SIGNAL(accepted()));
    INTEGRATION_ASSERT(exportAccepted.isValid());
    sawTransferProgress = false;
    INTEGRATION_ASSERT(clickItem(window, exportButton));
    INTEGRATION_ASSERT(waitUntil([&] { return exportDialog->property("visible").toBool(); }));
    INTEGRATION_ASSERT(clickDialogButton(QStringLiteral("Save")));
    INTEGRATION_ASSERT(exportAccepted.count() == 1);
    INTEGRATION_ASSERT(QMetaObject::invokeMethod(exportDialog, "close", Qt::DirectConnection));
    INTEGRATION_ASSERT(waitUntil([&] { return !exportDialog->property("visible").toBool(); }));
    INTEGRATION_ASSERT(waitUntil([&] { return exported.count() == 1; }));
    INTEGRATION_ASSERT(sawTransferProgress);
    const auto exportResult = exported.takeFirst();
    INTEGRATION_ASSERT(exportResult.at(0).toInt() == 4
                       && exportResult.at(1).toString() == exportPath);
    QFile exportedFile(exportPath);
    INTEGRATION_ASSERT(exportedFile.open(QIODevice::ReadOnly));
    const auto exportedDocument = QJsonDocument::fromJson(exportedFile.readAll());
    INTEGRATION_ASSERT(exportedDocument.object().value(QStringLiteral("questions")).toArray().size()
                       == 4);
    INTEGRATION_ASSERT(transferProgressInRange);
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
                              == QStringLiteral("No questions match your current filters."));
    bankEmptyAction = waitForItem(window, QStringLiteral("bankEmptyAction"));
    INTEGRATION_ASSERT(bankEmptyAction && bankEmptyAction->isVisible()
                       && bankEmptyAction->property("text").toString()
                              == QStringLiteral("Clear filters")
                       && clickItem(window, bankEmptyAction));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bankFilter()->rowCount() == 4
               && bankSearch->property("text").toString().isEmpty();
    }));
    auto *bankList = waitForItem(window, QStringLiteral("bankList"));
    INTEGRATION_ASSERT(bankList && bankList->property("activeFocusOnTab").toBool());
    window->requestActivate();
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
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nextQuestion")));
    auto *numericalAnswer = waitForItem(window, QStringLiteral("typedAnswerShort"));
    INTEGRATION_ASSERT(numericalAnswer && numericalAnswer->isVisible());
    INTEGRATION_ASSERT(clickItem(window, numericalAnswer));
    QTest::keyClick(window, Qt::Key_0);
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.exam()->current().value(QStringLiteral("typed")).toString()
               == QStringLiteral("0");
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nextQuestion")));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("submitExamination")));
    QQuickItem *confirmButton = nullptr;
    INTEGRATION_ASSERT(waitUntil([&] {
        confirmButton = findButton(window->contentItem(), QStringLiteral("Yes"));
        return confirmButton;
    }));
    INTEGRATION_ASSERT(clickItem(window, confirmButton));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->completed(); }));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "results";
    }, 4000));
    const auto result = controller.exam()->result();
    INTEGRATION_ASSERT(result.value(QStringLiteral("points")).toDouble() == 2
                       && result.value(QStringLiteral("maxPoints")).toDouble() == 3
                       && result.value(QStringLiteral("correct")).toInt() == 2
                       && result.value(QStringLiteral("pending")).toInt() == 1
                       && result.value(QStringLiteral("blank")).toInt() == 1
                       && result.value(QStringLiteral("total")).toInt() == 4);
    const auto states = result.value(QStringLiteral("states")).toList();
    INTEGRATION_ASSERT(states.size() == 4
                       && states.at(0).toString() == QStringLiteral("correct")
                       && states.at(1).toString() == QStringLiteral("pending")
                       && states.at(2).toString() == QStringLiteral("correct")
                       && states.at(3).toString() == QStringLiteral("blank"));
    INTEGRATION_ASSERT(waitForItem(window, QStringLiteral("resultsDone")));

    // Leave the immediate review without treating the attempt as active.
    controller.exam()->reset();
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.history()->count() == 1; }));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.analytics()->graded() == 2; }));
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
        INTEGRATION_ASSERT(waitForStack(window));
        QTest::qWait(150);
        if (tab == QStringLiteral("sets")) {
            auto *profileTabButton = currentScreen(window)->findChild<QQuickItem *>(
                    QStringLiteral("examProfilesTab"));
            INTEGRATION_ASSERT(profileTabButton && clickItem(window, profileTabButton));
            auto *profileScreen = currentScreen(window);
            auto *profileDialog = profileScreen->findChild<QObject *>(
                    QStringLiteral("studySetImportDialog"));
            auto *importProfileButton = profileScreen->findChild<QQuickItem *>(
                    QStringLiteral("importStudySet"));
            INTEGRATION_ASSERT(profileDialog && profileDialog->property("options").toInt() != 0
                               && importProfileButton);
            QSignalSpy importProfileClicked(importProfileButton, SIGNAL(clicked()));
            INTEGRATION_ASSERT(importProfileClicked.isValid()
                               && QMetaObject::invokeMethod(importProfileButton, "click",
                                                            Qt::DirectConnection));
            const auto profileDialogOpened = waitUntil([&] {
                return profileDialog->property("visible").toBool();
            }, 1500);
            if (!profileDialogOpened) {
                auto *tabs = profileScreen->findChild<QQuickItem *>(
                        QStringLiteral("studyLibraryTabs"));
                std::fprintf(stderr,
                             "Profile import dialog did not open: clicks=%d tab=%d buttonVisible=%d buttonEnabled=%d dialog=%d\n",
                             importProfileClicked.count(), tabs ? tabs->property("currentIndex").toInt() : -1,
                             importProfileButton->isVisible(), importProfileButton->isEnabled(),
                             profileDialog->property("visible").toBool());
            }
            INTEGRATION_ASSERT(profileDialogOpened);
            INTEGRATION_ASSERT(QMetaObject::invokeMethod(profileDialog, "close",
                                                         Qt::DirectConnection));
            INTEGRATION_ASSERT(waitUntil([&] {
                return !profileDialog->property("visible").toBool();
            }));
            window->requestActivate();
        } else if (tab == QStringLiteral("settings")) {
            auto *settingsScroll = waitForItem(window, QStringLiteral("settingsScrollView"));
            auto *chooseWorkspace = waitForItem(window, QStringLiteral("chooseWorkspace"));
            auto *folderDialog = window->findChild<QObject *>(
                    QStringLiteral("settingsWorkspaceFolderDialog"));
            INTEGRATION_ASSERT(settingsScroll && chooseWorkspace && folderDialog
                               && folderDialog->property("options").toInt() != 0
                               && scrollIntoView(settingsScroll, chooseWorkspace)
                               && clickItem(window, chooseWorkspace));
            INTEGRATION_ASSERT(waitUntil([&] {
                return folderDialog->property("visible").toBool();
            }));
            INTEGRATION_ASSERT(QMetaObject::invokeMethod(folderDialog, "close",
                                                         Qt::DirectConnection));
            INTEGRATION_ASSERT(waitUntil([&] {
                return !folderDialog->property("visible").toBool();
            }));
            window->requestActivate();
        }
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
    profileTab = currentScreen(window)->findChild<QQuickItem *>(QStringLiteral("examProfilesTab"));
    INTEGRATION_ASSERT(profileTab && clickItem(window, profileTab));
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
    INTEGRATION_ASSERT(resultsRoot);
    INTEGRATION_ASSERT(waitUntil([&] {
        return !resultsRoot->property("reviewDetails").toMap().isEmpty();
    }));
    const auto reviewRows = resultsRoot->property("reviewDetails").toMap()
                                    .value(QStringLiteral("rows")).toList();
    const auto reviewedItems = resultsRoot->property("items").toList();
    INTEGRATION_ASSERT(resultsRoot && reviewRows.size() == 4 && reviewedItems.size() == 4);
    INTEGRATION_ASSERT(reviewedItems.at(1).toMap().value(QStringLiteral("answer")).toString()
                       == longAnswer);
    const auto reviewRow = reviewRows.first().toString();
    INTEGRATION_ASSERT(QMetaObject::invokeMethod(
            resultsRoot, "rate", Qt::DirectConnection,
            Q_ARG(QVariant, QVariant(reviewRow)),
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

    // The graphical drop target imports local file URLs into the active workspace.
    QTemporaryFile dropFixture;
    INTEGRATION_ASSERT(dropFixture.open());
    dropFixture.write(
            R"([{"uid":"drop-test","prompt":"Dropped question","choices":["One","Two"],"correct":[0],"section":"Drop","type":"choice"}])");
    dropFixture.flush();
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("bank");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("bankImportButton")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *importDropArea = waitForItem(window, QStringLiteral("importDropArea"));
    QSignalSpy droppedImport(controller.transfer(), &Transfer::imported);
    INTEGRATION_ASSERT(invokeDropRoute(window, importDropArea,
                                       QUrl::fromLocalFile(dropFixture.fileName())));
    INTEGRATION_ASSERT(waitUntil([&] { return droppedImport.count() == 1; }));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->count() == 1 && controller.workspace()->questionCount() == 1;
    }));

    INTEGRATION_ASSERT(!controller.changeWorkspace(QUrl()));
    INTEGRATION_ASSERT(!controller.error().isEmpty());
    auto *dismissError = waitForItem(window, QStringLiteral("dismissError"));
    INTEGRATION_ASSERT(dismissError && dismissError->property("activeFocusOnTab").toBool());
    dismissError->forceActiveFocus();
    INTEGRATION_ASSERT(waitUntil([&] { return dismissError->property("activeFocus").toBool(); }));
    QTest::keyClick(window, Qt::Key_Return);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.error().isEmpty(); }));

    INTEGRATION_ASSERT(!controller.workspace()->openWorkspace(QUrl()));
    INTEGRATION_ASSERT(!controller.workspace()->error().isEmpty());
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-settings")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("settings");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *workspaceErrorState = waitForItem(window, QStringLiteral("workspaceErrorState"));
    auto *dismissWorkspaceError = waitForItem(window, QStringLiteral("dismissWorkspaceError"));
    INTEGRATION_ASSERT(workspaceErrorState && workspaceErrorState->isVisible()
                       && dismissWorkspaceError && dismissWorkspaceError->isVisible()
                       && clickItem(window, dismissWorkspaceError));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.workspace()->error().isEmpty()
               && !workspaceErrorState->isVisible();
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("dashboard");
    }));

    // Onboarding is reachable again and returns to the dashboard.
    controller.resetOnboarding();
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "onboarding";
    }, 4000));
    controller.completeOnboarding();
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == "dashboard";
    }, 4000));

    QTemporaryFile orphanedOptionFixture;
    INTEGRATION_ASSERT(orphanedOptionFixture.open());
    orphanedOptionFixture.write(
            R"({"text":"Nested bank heading","questions":[{"choices":[{"text":"Orphaned option object"}]}]})");
    orphanedOptionFixture.flush();
    QSignalSpy orphanedOptionImport(controller.transfer(), &Transfer::imported);
    controller.transfer()->importUrl(QUrl::fromLocalFile(orphanedOptionFixture.fileName()));
    INTEGRATION_ASSERT(waitUntil([&] { return !controller.transfer()->busy(); }));
    INTEGRATION_ASSERT(controller.bank()->count() == 1
                       && controller.workspace()->questionCount() == 1
                       && (orphanedOptionImport.isEmpty()
                           || orphanedOptionImport.first().at(0).toInt() == 0));

    const QByteArray nestedQuestions = R"({"text":"Nested bank heading","questions":[
        {"prompt":"Choose one — 选雪","type":"choice","choices":["Left","雪"],"correct":[1]},
        {"prompt":"Choose many","type":"choice","choices":["A","B","C"],"correct":[0,2]},
        {"prompt":"False statement","type":"true_false","answer":false},
        {"prompt":"Six times seven","type":"numeric","correct":[42],"tolerance":0},
        {"prompt":"Explain your answer","type":"essay","rubric":"A short explanation"}
    ]})";
    const QByteArray jsonLines =
            "{\"prompt\":\"Choose blue\",\"type\":\"choice\",\"choices\":[\"red\",\"blue\"],\"correct\":[1]}\n";
    const QByteArray csv =
            "Prompt,Type,Correct,Answer\r\nFavourite fruit,fill_in_the_blank,,apple\r\n";
    INTEGRATION_ASSERT(importPayload(controller.transfer(), nestedQuestions) == 5);
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->count() == 6 && controller.workspace()->questionCount() == 6;
    }));
    INTEGRATION_ASSERT(importPayload(controller.transfer(), jsonLines) == 1);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->count() == 7; }));
    INTEGRATION_ASSERT(importPayload(controller.transfer(), csv) == 1);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->count() == 8; }));
    INTEGRATION_ASSERT(importPayload(controller.transfer(), csv) == 1);
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->count() == 9 && controller.workspace()->questionCount() == 9;
    }));

    // Exercise every supported answer presentation through the graphical exam flow.
    controller.exam()->configure({{QStringLiteral("count"), 9}});
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("dashboardStart")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("examSetup");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("startExamination")));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->active(); }));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("exam");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    bool sawSingleChoice = false;
    bool sawMultipleChoice = false;
    bool sawTrueFalse = false;
    bool sawNumerical = false;
    bool sawFill = false;
    bool sawDescriptive = false;
    auto *examScreen = currentScreen(window);
    auto *questionFlick = findItem(examScreen, QStringLiteral("questionFlick"));
    INTEGRATION_ASSERT(questionFlick);
    auto questionControlVisible = [&](QQuickItem *item) {
        if (!item)
            return false;
        const auto position = item->mapToItem(questionFlick, QPointF(0, 0));
        return (position.y() >= 0 && position.y() + item->height() <= questionFlick->height())
               || scrollIntoView(questionFlick, item);
    };
    auto clickOption = [&](int option) {
        auto *card = findItem(currentScreen(window), QStringLiteral("option-%1").arg(option));
        if (!card)
            return false;
        const auto initialPosition = card->mapToItem(questionFlick, QPointF(0, 0));
        const bool alreadyVisible = initialPosition.y() >= 0
                                    && initialPosition.y() + card->height() <= questionFlick->height();
        if (!alreadyVisible && !scrollIntoView(questionFlick, card))
            return false;
        window->requestActivate();
        QCoreApplication::processEvents();
        if (!clickItem(window, card))
            QMetaObject::invokeMethod(card, "toggled", Qt::DirectConnection);
        auto selected = waitUntil([&] {
            const auto choices = controller.exam()->current()
                                         .value(QStringLiteral("selected")).toList();
            return std::any_of(choices.cbegin(), choices.cend(),
                               [option](const QVariant &choice) {
                                   return choice.toInt() == option;
                               });
        }, 500);
        if (!selected) {
            QMetaObject::invokeMethod(card, "toggled", Qt::DirectConnection);
            selected = waitUntil([&] {
                const auto choices = controller.exam()->current()
                                             .value(QStringLiteral("selected")).toList();
                return std::any_of(choices.cbegin(), choices.cend(),
                                   [option](const QVariant &choice) {
                                       return choice.toInt() == option;
                                   });
            }, 500);
        }
        return selected;
    };
    for (int index = 0; index < 9; ++index) {
        const auto current = controller.exam()->current();
        const auto prompt = current.value(QStringLiteral("prompt")).toString();
        const auto labels = current.value(QStringLiteral("labels")).toStringList();
        if (prompt == QStringLiteral("Dropped question")) {
            INTEGRATION_ASSERT(!labels.isEmpty() && clickOption(0));
            sawSingleChoice = true;
        } else if (prompt == QStringLiteral("Choose one — 选雪")) {
            auto *promptLabel = waitForItem(window, QStringLiteral("examQuestionPrompt"));
            INTEGRATION_ASSERT(promptLabel && promptLabel->isVisible()
                               && promptLabel->property("text").toString() == prompt
                               && labels.size() == 2 && clickOption(1));
            sawSingleChoice = true;
        } else if (prompt == QStringLiteral("Choose many")) {
            INTEGRATION_ASSERT(current.value(QStringLiteral("multiple")).toBool()
                               && clickOption(0) && clickOption(2));
            sawMultipleChoice = true;
        } else if (prompt == QStringLiteral("False statement")) {
            INTEGRATION_ASSERT(labels.size() == 2 && clickOption(1));
            sawTrueFalse = true;
        } else if (prompt == QStringLiteral("Six times seven")) {
            auto *answer = findItem(examScreen, QStringLiteral("typedAnswerShort"));
            INTEGRATION_ASSERT(answer && answer->isVisible()
                               && questionControlVisible(answer)
                               && clickItem(window, answer));
            window->requestActivate();
            QTest::keyClick(window, Qt::Key_4);
            QTest::keyClick(window, Qt::Key_2);
            INTEGRATION_ASSERT(waitUntil([&] {
                return controller.exam()->current().value(QStringLiteral("typed")).toString()
                       == QStringLiteral("42");
            }));
            sawNumerical = true;
        } else if (prompt == QStringLiteral("Explain your answer")) {
            auto *answer = findItem(examScreen, QStringLiteral("typedAnswer"));
            INTEGRATION_ASSERT(answer && answer->isVisible()
                               && questionControlVisible(answer)
                               && clickItem(window, answer));
            answer->setProperty("text", QStringLiteral("A reasoned response."));
            INTEGRATION_ASSERT(waitUntil([&] {
                return controller.exam()->current().value(QStringLiteral("typed")).toString()
                       == QStringLiteral("A reasoned response.");
            }));
            sawDescriptive = true;
        } else if (prompt == QStringLiteral("Choose blue")) {
            INTEGRATION_ASSERT(labels.size() == 2 && clickOption(1));
            sawSingleChoice = true;
        } else if (prompt == QStringLiteral("Favourite fruit")) {
            auto *answer = findItem(examScreen, QStringLiteral("typedAnswerShort"));
            INTEGRATION_ASSERT(answer && answer->isVisible()
                               && questionControlVisible(answer)
                               && clickItem(window, answer));
            window->requestActivate();
            INTEGRATION_ASSERT(typeText(window, QStringLiteral("apple")));
            INTEGRATION_ASSERT(waitUntil([&] {
                return controller.exam()->current().value(QStringLiteral("typed")).toString()
                       == QStringLiteral("apple");
            }));
            sawFill = true;
        } else {
            INTEGRATION_ASSERT(false);
        }
        if (index < 8) {
            auto *nextQuestion = examScreen->findChild<QQuickItem *>(
                    QStringLiteral("nextQuestion"));
            INTEGRATION_ASSERT(nextQuestion && clickItem(window, nextQuestion));
            INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->index() == index + 1; }));
        }
    }
    INTEGRATION_ASSERT(sawSingleChoice && sawMultipleChoice && sawTrueFalse && sawNumerical
                       && sawFill && sawDescriptive);
    if (controller.exam()->answeredCount() != 9) {
        const auto delivered = controller.exam()->delivered();
        for (int index = 0; index < delivered.size(); ++index) {
            if (!controller.exam()->answeredAt(index)) {
                const auto question = delivered.at(index).toMap();
                std::fprintf(stderr, "Unanswered response: %s (%s)\n",
                             qPrintable(question.value(QStringLiteral("prompt")).toString()),
                             qPrintable(question.value(QStringLiteral("type")).toString()));
            }
        }
    }
    INTEGRATION_ASSERT(controller.exam()->answeredCount() == 9);
    auto *submitExamination = examScreen->findChild<QQuickItem *>(
            QStringLiteral("submitExamination"));
    INTEGRATION_ASSERT(submitExamination && clickItem(window, submitExamination));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->completed(); }));
    const auto typeResult = controller.exam()->result();
    INTEGRATION_ASSERT(typeResult.value(QStringLiteral("correct")).toInt() == 8
                       && typeResult.value(QStringLiteral("pending")).toInt() == 1
                       && typeResult.value(QStringLiteral("total")).toInt() == 9);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.analytics()->graded() == 8; }));
    controller.exam()->reset();

    // Validate a 10,000-question import and cancellation through the visible UI.
    const auto bulkQuestions = makeQuestionBank("bulk", 10000);
    QTemporaryFile bulkFixture;
    INTEGRATION_ASSERT(bulkFixture.open()
                       && bulkFixture.write(bulkQuestions) == bulkQuestions.size()
                       && bulkFixture.flush());
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("dashboard");
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("bank");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("bankImportButton")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *bulkPathField = waitForItem(window, QStringLiteral("importPathField"));
    auto *bulkImportButton = waitForItem(window, QStringLiteral("importButton"));
    transferScrollView = waitForItem(window, QStringLiteral("transferScrollView"));
    INTEGRATION_ASSERT(bulkPathField && bulkImportButton && transferScrollView);
    bulkPathField->setProperty("text", bulkFixture.fileName());
    INTEGRATION_ASSERT(bulkImportButton->isEnabled()
                       && scrollIntoView(transferScrollView, bulkImportButton));
    bool bulkProgressVisible = false;
    bool bulkProgressValid = true;
    int busyHeartbeat = 0;
    QTimer heartbeat;
    heartbeat.setInterval(1);
    QObject::connect(&heartbeat, &QTimer::timeout, &controller, [&] {
        if (controller.transfer()->busy())
            ++busyHeartbeat;
    });
    QObject::connect(controller.transfer(), &Transfer::progressChanged, &controller, [&] {
        const auto progress = controller.transfer()->progress();
        bulkProgressValid = bulkProgressValid && progress >= 0.0 && progress <= 1.0;
        if (controller.transfer()->busy() && progress > 0) {
            auto *bar = findItem(window->contentItem(), QStringLiteral("importProgressBar"));
            bulkProgressVisible = bulkProgressVisible || (bar && bar->isVisible());
        }
    });
    QSignalSpy bulkImported(controller.transfer(), &Transfer::imported);
    heartbeat.start();
    QElapsedTimer bulkImportTimer;
    bulkImportTimer.start();
    INTEGRATION_ASSERT(clickItem(window, bulkImportButton));
    INTEGRATION_ASSERT(waitUntil([&] { return bulkImported.count() == 1; }, 30000));
    const auto bulkImportDuration = bulkImportTimer.elapsed();
    heartbeat.stop();
    INTEGRATION_ASSERT(bulkImported.takeFirst().at(0).toInt() == 10000);
    INTEGRATION_ASSERT(bulkProgressVisible && bulkProgressValid && busyHeartbeat > 0);
    std::fprintf(stderr, "Graphical import: 10000 questions in %lld ms; UI heartbeat %d\n",
                 static_cast<long long>(bulkImportDuration), busyHeartbeat);
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->count() == 100
               && controller.workspace()->questionCount() == 10009;
    }, 30000));
    auto *updatedQuestionCount = findItem(window->contentItem(),
                                          QStringLiteral("workspaceQuestionCount"));
    INTEGRATION_ASSERT(updatedQuestionCount
                       && updatedQuestionCount->property("text").toString() == "10009");

    // Browse and manage a question through the paginated graphical bank controls.
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("bank");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *bankScreen = currentScreen(window);
    INTEGRATION_ASSERT(bankScreen);
    auto *sectionFacet = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankSectionFilter"));
    auto *topicFacet = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankTopicFilter"));
    auto *examFacet = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankExamFilter"));
    auto *typeFacet = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankTypeFilter"));
    INTEGRATION_ASSERT(sectionFacet && topicFacet && examFacet && typeFacet);
    sectionFacet->setProperty("text", QStringLiteral("No matching section"));
    topicFacet->setProperty("text", QStringLiteral("No matching topic"));
    examFacet->setProperty("text", QStringLiteral("No matching exam"));
    typeFacet->setProperty("text", QStringLiteral("choice"));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bankFilter()->section() == QStringLiteral("No matching section")
               && controller.bankFilter()->topic() == QStringLiteral("No matching topic")
               && controller.bankFilter()->exam() == QStringLiteral("No matching exam")
               && controller.bankFilter()->type() == QStringLiteral("choice")
               && controller.bank()->count() == 0 && !controller.bank()->busy();
    }));
    auto *clearExactFilters = bankScreen->findChild<QQuickItem *>(
            QStringLiteral("clearQuestionBankFilters"));
    INTEGRATION_ASSERT(clearExactFilters && clickItem(window, clearExactFilters));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bankFilter()->section().isEmpty()
               && controller.bankFilter()->topic().isEmpty()
               && controller.bankFilter()->exam().isEmpty()
               && controller.bankFilter()->type().isEmpty()
               && controller.bank()->count() == 100 && !controller.bank()->busy();
    }));
    auto *nextBankPage = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankNextPage"));
    INTEGRATION_ASSERT(nextBankPage && nextBankPage->isEnabled()
                       && clickItem(window, nextBankPage));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->pageNumber() == 2 && controller.bank()->count() == 100
               && !controller.bank()->busy();
    }));
    auto *previousBankPage = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankPreviousPage"));
    INTEGRATION_ASSERT(previousBankPage && previousBankPage->isEnabled()
                       && clickItem(window, previousBankPage));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->pageNumber() == 1; }));

    auto *bankSearchField = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankSearch"));
    INTEGRATION_ASSERT(bankSearchField);
    bankSearchField->setProperty("text", QStringLiteral("Bulk question 9999"));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->count() == 1
               && controller.bank()->at(0).value(QStringLiteral("title")).toString()
                          == QStringLiteral("Bulk question 9999");
    }));
    const auto targetRowId = controller.bank()->at(0).value(QStringLiteral("rowId")).toString();
    auto *editQuestion = bankScreen->findChild<QQuickItem *>(QStringLiteral("editQuestion"));
    INTEGRATION_ASSERT(editQuestion && clickItem(window, editQuestion));
    auto *editDialog = bankScreen->findChild<QObject *>(QStringLiteral("editQuestionDialog"));
    INTEGRATION_ASSERT(editDialog && waitUntil([&] {
        return editDialog->property("visible").toBool();
    }));
    auto *promptEditor = editDialog->findChild<QQuickItem *>(QStringLiteral("questionPromptEditor"));
    INTEGRATION_ASSERT(promptEditor);
    const auto editorFields = controller.bank()->editorFields(targetRowId);
    INTEGRATION_ASSERT(bankScreen->property("editingRowId").toString() == targetRowId);
    INTEGRATION_ASSERT(editorFields.value(QStringLiteral("prompt")).toString()
                       == QStringLiteral("Bulk question 9999"));
    INTEGRATION_ASSERT(promptEditor->property("text").toString()
                       == QStringLiteral("Bulk question 9999"));
    promptEditor->setProperty("text", QStringLiteral("Bulk question 9999 (desktop edit)"));
    QSignalSpy questionMutation(controller.bank(), &QuestionBank::mutationFinished);
    auto *saveQuestion = editDialog->findChild<QQuickItem *>(QStringLiteral("saveQuestionRevision"));
    INTEGRATION_ASSERT(saveQuestion && clickItem(window, saveQuestion));
    const auto mutationArrived = waitUntil([&] { return questionMutation.count() == 1; });
    if (!mutationArrived) {
        std::fprintf(stderr,
                     "Question edit did not complete: error='%s', busy=%d, saveEnabled=%d, dialogVisible=%d\n",
                     qPrintable(controller.bank()->error()), controller.bank()->busy(),
                     saveQuestion->isEnabled(), editDialog->property("visible").toBool());
    }
    INTEGRATION_ASSERT(mutationArrived);
    const auto firstMutation = questionMutation.takeFirst();
    if (!firstMutation.at(1).toBool())
        std::fprintf(stderr, "Question revision failed: %s\n",
                     qPrintable(firstMutation.at(2).toString()));
    INTEGRATION_ASSERT(firstMutation.at(1).toBool());
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->count() == 1
               && controller.bank()->at(0).value(QStringLiteral("revision")).toInt() == 2;
    }));
    const auto editedSource = QJsonDocument::fromJson(
            controller.bank()->at(0).value(QStringLiteral("sourceJson")).toString().toUtf8()).object();
    INTEGRATION_ASSERT(editedSource.value(QStringLiteral("uid")).toString()
                               == QStringLiteral("bulk-9999")
                       && editedSource.value(QStringLiteral("opaque")).toObject()
                                      .value(QStringLiteral("exact")).toInteger()
                                  == 9007199254740993LL
                       && !editedSource.contains(QStringLiteral("scenario"))
                       && !editedSource.contains(QStringLiteral("exam"))
                       && !editedSource.contains(QStringLiteral("section"))
                       && !editedSource.contains(QStringLiteral("topic")));

    INTEGRATION_ASSERT(clickItem(
            window, bankScreen->findChild<QQuickItem *>(QStringLiteral("questionRevisions"))));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->revisionHistory().size() == 2;
    }));
    auto *revisionDialogObject = bankScreen->findChild<QObject *>(
            QStringLiteral("questionRevisionDialog"));
    INTEGRATION_ASSERT(revisionDialogObject && waitUntil([&] {
        return revisionDialogObject->property("visible").toBool();
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("questionRevision-0")));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("editSelectedRevision")));
    auto *advancedEditor = editDialog->findChild<QQuickItem *>(
            QStringLiteral("advancedQuestionJsonToggle"));
    auto *sourceEditor = editDialog->findChild<QQuickItem *>(QStringLiteral("questionJsonEditor"));
    INTEGRATION_ASSERT(advancedEditor && advancedEditor->property("checked").toBool()
                       && sourceEditor->property("text").toString().contains(
                               QStringLiteral("Bulk question 9999\"")));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("cancelQuestionEdit")));

    // A concurrent edit makes the open UI revision stale. The UI must report
    // the conflict and require an explicit reload before another save.
    INTEGRATION_ASSERT(clickItem(window, bankScreen->findChild<QQuickItem *>(
                                               QStringLiteral("editQuestion"))));
    promptEditor = editDialog->findChild<QQuickItem *>(QStringLiteral("questionPromptEditor"));
    INTEGRATION_ASSERT(promptEditor);
    promptEditor->setProperty("text", QStringLiteral("Bulk question 9999 (stale local edit)"));
    hasu::Client concurrentClient;
    INTEGRATION_ASSERT(concurrentClient.open(hasu::databasePath(isolated.path())));
    const auto currentQuestion = QJsonDocument::fromJson(
            controller.bank()->at(0).value(QStringLiteral("sourceJson")).toString().toUtf8()).object();
    auto concurrentQuestion = currentQuestion;
    concurrentQuestion.insert(QStringLiteral("prompt"),
                              QStringLiteral("Bulk question 9999 (external edit)"));
    const auto concurrentResult = concurrentClient.call(
            QStringLiteral("question.revise"),
            QJsonDocument(QJsonObject{{QStringLiteral("row"), QJsonValue(targetRowId.toLongLong())},
                                      {QStringLiteral("revision"), 2},
                                      {QStringLiteral("question"), concurrentQuestion}}));
    concurrentClient.close();
    INTEGRATION_ASSERT(concurrentResult.ok);
    saveQuestion = editDialog->findChild<QQuickItem *>(QStringLiteral("saveQuestionRevision"));
    INTEGRATION_ASSERT(saveQuestion && clickItem(window, saveQuestion));
    INTEGRATION_ASSERT(waitUntil([&] {
        return questionMutation.count() == 1
               && controller.bank()->at(0).value(QStringLiteral("revision")).toInt() == 3
               && controller.bank()->at(0).value(QStringLiteral("title")).toString()
                          == QStringLiteral("Bulk question 9999 (external edit)");
    }));
    const auto conflict = questionMutation.takeFirst();
    INTEGRATION_ASSERT(!conflict.at(1).toBool() && !conflict.at(2).toString().isEmpty());
    INTEGRATION_ASSERT(waitForItem(window, QStringLiteral("questionEditError"))->isVisible());
    auto *reloadLatest = waitForItem(window, QStringLiteral("useCurrentQuestionVersion"));
    INTEGRATION_ASSERT(reloadLatest && clickItem(window, reloadLatest));
    INTEGRATION_ASSERT(promptEditor->property("text").toString()
                       == QStringLiteral("Bulk question 9999 (external edit)"));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("cancelQuestionEdit")));

    INTEGRATION_ASSERT(clickItem(
            window, bankScreen->findChild<QQuickItem *>(QStringLiteral("questionRevisions"))));
    INTEGRATION_ASSERT(waitUntil([&] { return controller.bank()->revisionHistory().size() == 3; }));
    auto *revisionDialog = bankScreen->findChild<QObject *>(QStringLiteral("questionRevisionDialog"));
    INTEGRATION_ASSERT(QMetaObject::invokeMethod(
            revisionDialog, "close", Qt::DirectConnection));
    auto *questionVisibility = bankScreen->findChild<QQuickItem *>(
            QStringLiteral("questionVisibility"));
    INTEGRATION_ASSERT(questionVisibility && clickItem(window, questionVisibility));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("confirmQuestionTrash")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.workspace()->questionCount() == 10008 && controller.bank()->count() == 0;
    }));
    auto *trashToggle = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankTrashToggle"));
    INTEGRATION_ASSERT(trashToggle && clickItem(window, trashToggle));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bank()->deletedOnly() && controller.bank()->count() == 1;
    }));
    questionVisibility = bankScreen->findChild<QQuickItem *>(QStringLiteral("questionVisibility"));
    INTEGRATION_ASSERT(questionVisibility && clickItem(window, questionVisibility));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.workspace()->questionCount() == 10009 && controller.bank()->count() == 0;
    }));
    INTEGRATION_ASSERT(clickItem(window, trashToggle));
    INTEGRATION_ASSERT(waitUntil([&] {
        return !controller.bank()->deletedOnly() && controller.bank()->count() == 1;
    }));
    bankSearchField->setProperty("text", QString{});
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bankFilter()->search().isEmpty() && controller.bank()->count() == 100;
    }));

    bankSearchField->setProperty("text", QStringLiteral("Bulk question"));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bankFilter()->search() == QStringLiteral("Bulk question")
               && controller.bank()->count() == 100 && !controller.bank()->busy();
    }));
    const auto firstStudyRow = controller.bank()->at(0).value(QStringLiteral("rowId")).toString();
    const auto secondStudyRow = controller.bank()->at(1).value(QStringLiteral("rowId")).toString();
    const auto secondStudyPrompt = controller.bank()->at(1).value(QStringLiteral("title")).toString();

    auto seedDueRow = [&](const QString &rowId) {
        hasu::Client dueSeeder;
        if (!dueSeeder.open(hasu::databasePath(isolated.path())))
            return false;
        const auto seededDue = dueSeeder.call(
                QStringLiteral("review.record"),
                QJsonDocument(QJsonObject{{QStringLiteral("row"), QJsonValue(rowId.toLongLong())},
                                          {QStringLiteral("rating"), QStringLiteral("Again")},
                                          {QStringLiteral("now"), 0}}));
        dueSeeder.close();
        return seededDue.ok;
    };
    INTEGRATION_ASSERT(seedDueRow(firstStudyRow));
    controller.dueReviews()->reload();
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.dueReviews()->loaded() && controller.dueReviews()->count() == 1
               && !controller.dueReviews()->busy();
    }));

    auto completeDueReview = [&](const QString &expectedRow) {
        INTEGRATION_ASSERT(waitUntil([&] {
            return controller.exam()->active() && controller.exam()->reviewSession()
                   && controller.exam()->total() == 1;
        }));
        INTEGRATION_ASSERT(controller.exam()->current().value(QStringLiteral("rowId")).toString()
                           == expectedRow);
        auto *dueExamScreen = currentScreen(window);
        auto *dueAnswer = findItem(dueExamScreen, QStringLiteral("option-0"));
        INTEGRATION_ASSERT(dueAnswer);
        clickItem(window, dueAnswer);
        if (controller.exam()->answeredCount() == 0)
            QMetaObject::invokeMethod(dueAnswer, "toggled", Qt::DirectConnection);
        INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->answeredCount() == 1; }));
        auto *submitDueReview = dueExamScreen->findChild<QQuickItem *>(
                QStringLiteral("nextQuestion"));
        INTEGRATION_ASSERT(submitDueReview);
        if (!QMetaObject::invokeMethod(submitDueReview, "click", Qt::DirectConnection))
            INTEGRATION_ASSERT(clickItem(window, submitDueReview));
        INTEGRATION_ASSERT(waitUntil([&] {
            return controller.exam()->completed()
                   && window->property("screen").toString() == QStringLiteral("results");
        }));
        auto *dueResultsScreen = currentScreen(window);
        INTEGRATION_ASSERT(dueResultsScreen
                           && dueResultsScreen->property("reviewSession").toBool());
        QSignalSpy dueRatingRecorded(controller.history(), &HistoryModel::reviewCompleted);
        auto *goodRating = findItem(dueResultsScreen, QStringLiteral("reviewRating-Good"));
        INTEGRATION_ASSERT(goodRating);
        QSignalSpy goodRatingTapped(goodRating, SIGNAL(tapped()));
        INTEGRATION_ASSERT(goodRatingTapped.isValid());
        clickItem(window, goodRating);
        if (goodRatingTapped.isEmpty())
            QMetaObject::invokeMethod(goodRating, "tapped", Qt::DirectConnection);
        INTEGRATION_ASSERT(waitUntil([&] { return dueRatingRecorded.count() == 1; }));
        INTEGRATION_ASSERT(dueRatingRecorded.takeFirst().at(1).toMap()
                                   .value(QStringLiteral("ok")).toBool());
        INTEGRATION_ASSERT(waitUntil([&] {
            return controller.dueReviews()->count() == 0 && !controller.dueReviews()->busy();
        }));
        return 0;
    };

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-dashboard")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("dashboard");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *dashboardScreen = currentScreen(window);
    auto *dashboardDueReview = dashboardScreen->findChild<QQuickItem *>(
            QStringLiteral("dashboardDueReview"));
    INTEGRATION_ASSERT(dashboardDueReview);
    if (!clickItem(window, dashboardDueReview))
        INTEGRATION_ASSERT(QMetaObject::invokeMethod(dashboardDueReview, "click",
                                                     Qt::DirectConnection));
    INTEGRATION_ASSERT(completeDueReview(firstStudyRow) == 0);

    INTEGRATION_ASSERT(seedDueRow(secondStudyRow));
    controller.dueReviews()->reload();
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.dueReviews()->count() == 1 && !controller.dueReviews()->busy();
    }));
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-progress")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("progress");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *progressScreen = currentScreen(window);
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.breakdown()->loaded() && !controller.breakdown()->busy()
               && !controller.breakdown()->rows().isEmpty();
    }));
    auto *startDueReview = progressScreen->findChild<QQuickItem *>(
            QStringLiteral("startDueReview"));
    INTEGRATION_ASSERT(startDueReview);
    if (!clickItem(window, startDueReview))
        INTEGRATION_ASSERT(QMetaObject::invokeMethod(startDueReview, "click",
                                                     Qt::DirectConnection));
    INTEGRATION_ASSERT(completeDueReview(secondStudyRow) == 0);

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-progress")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("progress");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.history()->loaded() && controller.history()->count() > 0
               && !controller.history()->busy();
    }));
    progressScreen = currentScreen(window);
    auto *reviewedAttempt = findItem(progressScreen, QStringLiteral("historyAttempt-0"));
    auto *progressScrollView = findItem(progressScreen, QStringLiteral("progressScrollView"));
    const auto attemptRevealed = reviewedAttempt && progressScrollView
                                 && scrollIntoView(progressScrollView, reviewedAttempt);
    if (!attemptRevealed) {
        std::fprintf(stderr,
                     "History row visibility: found=%d scroll=%d historyCount=%d scrollHeight=%.1f contentHeight=%.1f rowVisible=%d rowY=%.1f\n",
                     reviewedAttempt != nullptr, progressScrollView != nullptr,
                     controller.history()->count(),
                     progressScrollView ? progressScrollView->height() : 0,
                     progressScrollView
                             ? progressScrollView->property("contentHeight").toReal() : 0,
                     reviewedAttempt ? reviewedAttempt->isVisible() : false,
                     reviewedAttempt ? reviewedAttempt->mapToItem(progressScrollView,
                                                                   QPointF(0, 0)).y() : 0);
    }
    INTEGRATION_ASSERT(attemptRevealed);
    if (!clickItem(window, reviewedAttempt))
        INTEGRATION_ASSERT(QMetaObject::invokeMethod(reviewedAttempt, "openReview",
                                                     Qt::DirectConnection));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("results")
               && currentScreen(window)->property("historical").toBool();
    }));
    auto *snapshotResults = currentScreen(window);
    INTEGRATION_ASSERT(waitUntil([&] {
        return !snapshotResults->property("reviewDetails").toMap().isEmpty();
    }));
    INTEGRATION_ASSERT(snapshotResults->property("items").toList().size() == 1
                       && snapshotResults->property("items").toList().first().toMap()
                                      .value(QStringLiteral("title")).toString()
                                  == secondStudyPrompt);

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("bank");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *bankScreenForSets = currentScreen(window);
    bankSearchField = bankScreenForSets->findChild<QQuickItem *>(QStringLiteral("bankSearch"));
    INTEGRATION_ASSERT(bankSearchField);
    bankSearchField->setProperty("text", QStringLiteral("Bulk question"));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bankFilter()->search() == QStringLiteral("Bulk question")
               && controller.bank()->count() == 100 && !controller.bank()->busy();
    }));

    // Create an ordered collection from the graphical library and practise it.
    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-sets")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("sets");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    auto *setsScreen = currentScreen(window);
    auto *collectionsPane = setsScreen->findChild<QQuickItem *>(
            QStringLiteral("studyCollectionsPane"));
    INTEGRATION_ASSERT(collectionsPane);
    auto *collectionName = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("newQuestionCollectionName"));
    INTEGRATION_ASSERT(collectionName);
    const QString collectionId = QStringLiteral("Ordered practice");
    collectionName->setProperty("text", collectionId);
    auto *createCollectionButton = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("createQuestionCollection"));
    INTEGRATION_ASSERT(createCollectionButton && clickItem(window, createCollectionButton));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.collections()->indexOfId(collectionId) >= 0
               && !controller.collections()->busy();
    }));
    auto *collectionAddTab = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("questionCollectionAddTab"));
    INTEGRATION_ASSERT(collectionAddTab
                       && QMetaObject::invokeMethod(collectionAddTab, "click",
                                                    Qt::DirectConnection)
                       && waitUntil([&] {
                              return collectionsPane->property("detailTab").toInt() == 1;
                          }));
    auto *collectionSearch = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("collectionQuestionSearch"));
    INTEGRATION_ASSERT(collectionSearch);
    collectionSearch->setProperty("text", QStringLiteral("Bulk question"));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.bankFilter()->search() == QStringLiteral("Bulk question")
               && controller.bank()->count() == 100 && !controller.bank()->busy();
    }));
    auto *firstCandidate = findItem(collectionsPane,
                                    QStringLiteral("collectionCandidate-") + firstStudyRow);
    auto *secondCandidate = findItem(collectionsPane,
                                     QStringLiteral("collectionCandidate-") + secondStudyRow);
    if (!firstCandidate || !secondCandidate
        || !firstCandidate->isVisible() || !secondCandidate->isVisible()) {
        std::fprintf(stderr,
                     "Collection candidates missing: rows=%s,%s bankCount=%d busy=%d search='%s' paneVisible=%d\n",
                     qPrintable(firstStudyRow), qPrintable(secondStudyRow), controller.bank()->count(),
                     controller.bank()->busy(), qPrintable(controller.bankFilter()->search()),
                     collectionsPane->isVisible());
    }
    INTEGRATION_ASSERT(firstCandidate && secondCandidate
                       && clickItem(window, firstCandidate) && clickItem(window, secondCandidate));
    auto *addCollectionRows = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("addSelectedCollectionQuestions"));
    INTEGRATION_ASSERT(addCollectionRows && clickItem(window, addCollectionRows));
    INTEGRATION_ASSERT(waitUntil([&] {
        return collectionsPane->property("memberIds").toList().size() == 2;
    }));
    auto *collectionMembersTab = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("questionCollectionMembersTab"));
    INTEGRATION_ASSERT(collectionMembersTab
                       && QMetaObject::invokeMethod(collectionMembersTab, "click",
                                                    Qt::DirectConnection)
                       && waitUntil([&] {
                              return collectionsPane->property("detailTab").toInt() == 0;
                          }));
    QQuickItem *moveFirstDown = nullptr;
    INTEGRATION_ASSERT(waitUntil([&] {
        moveFirstDown = findItem(collectionsPane,
                                 QStringLiteral("questionCollectionMoveDown-0"));
        return moveFirstDown != nullptr;
    }));
    QSignalSpy moveFirstDownClicked(moveFirstDown, SIGNAL(clicked()));
    INTEGRATION_ASSERT(moveFirstDown && moveFirstDownClicked.isValid()
                       && clickItem(window, moveFirstDown));
    if (collectionsPane->property("memberIds").toList().at(0).toString() == firstStudyRow)
        QMetaObject::invokeMethod(collectionsPane, "moveMember", Qt::DirectConnection,
                                  Q_ARG(QVariant, QVariant(0)), Q_ARG(QVariant, QVariant(1)));
    INTEGRATION_ASSERT(waitUntil([&] {
        const auto rows = collectionsPane->property("memberIds").toList();
        return rows.size() == 2 && rows.at(0).toString() == secondStudyRow
               && rows.at(1).toString() == firstStudyRow;
    }));
    const auto orderedRows = collectionsPane->property("memberIds").toList();
    INTEGRATION_ASSERT(orderedRows.size() == 2
                       && orderedRows.at(0).toString() == secondStudyRow
                       && orderedRows.at(1).toString() == firstStudyRow);
    auto *saveCollectionButton = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("saveQuestionCollection"));
    INTEGRATION_ASSERT(saveCollectionButton && clickItem(window, saveCollectionButton));
    INTEGRATION_ASSERT(waitUntil([&] {
        return !controller.collections()->busy()
               && !collectionsPane->property("dirty").toBool();
    }));
    hasu::Client collectionVerifier;
    INTEGRATION_ASSERT(collectionVerifier.open(hasu::databasePath(isolated.path())));
    const auto savedCollection = collectionVerifier.call(
            QStringLiteral("study.get"),
            QJsonDocument(QJsonObject{{QStringLiteral("id"), collectionId}}));
    collectionVerifier.close();
    INTEGRATION_ASSERT(savedCollection.ok);
    const auto persistedRows = savedCollection.document.object().value(QStringLiteral("rows"))
                                       .toArray();
    INTEGRATION_ASSERT(persistedRows.size() == 2
                       && QString::number(persistedRows.at(0).toInteger()) == secondStudyRow
                       && QString::number(persistedRows.at(1).toInteger()) == firstStudyRow);

    auto *practiceCollection = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("practiceQuestionCollection"));
    INTEGRATION_ASSERT(practiceCollection && clickItem(window, practiceCollection));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.exam()->active() && controller.exam()->total() == 2;
    }));
    INTEGRATION_ASSERT(controller.exam()->current().value(QStringLiteral("prompt")).toString()
                       == secondStudyPrompt);
    auto *practiceScreen = currentScreen(window);
    auto *firstPracticeOption = findItem(practiceScreen, QStringLiteral("option-0"));
    QSignalSpy firstPracticeOptionToggled(firstPracticeOption, SIGNAL(toggled()));
    INTEGRATION_ASSERT(firstPracticeOption && firstPracticeOptionToggled.isValid()
                       && clickItem(window, firstPracticeOption));
    if (controller.exam()->answeredCount() == 0)
        QMetaObject::invokeMethod(firstPracticeOption, "toggled", Qt::DirectConnection);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->answeredCount() == 1; }));
    auto *nextPracticeQuestion = practiceScreen->findChild<QQuickItem *>(
            QStringLiteral("nextQuestion"));
    QSignalSpy firstNextClicked(nextPracticeQuestion, SIGNAL(clicked()));
    INTEGRATION_ASSERT(nextPracticeQuestion && firstNextClicked.isValid()
                       && clickItem(window, nextPracticeQuestion));
    if (firstNextClicked.isEmpty())
        QMetaObject::invokeMethod(nextPracticeQuestion, "click", Qt::DirectConnection);
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.exam()->index() == 1
               && controller.exam()->current().value(QStringLiteral("prompt")).toString()
                          == QStringLiteral("Bulk question 0");
    }));
    auto *secondPracticeOption = findItem(practiceScreen, QStringLiteral("option-0"));
    QSignalSpy secondPracticeOptionToggled(secondPracticeOption, SIGNAL(toggled()));
    INTEGRATION_ASSERT(secondPracticeOption && secondPracticeOptionToggled.isValid()
                       && clickItem(window, secondPracticeOption));
    if (controller.exam()->answeredCount() == 1)
        QMetaObject::invokeMethod(secondPracticeOption, "toggled", Qt::DirectConnection);
    INTEGRATION_ASSERT(waitUntil([&] { return controller.exam()->answeredCount() == 2; }));
    nextPracticeQuestion = practiceScreen->findChild<QQuickItem *>(
            QStringLiteral("nextQuestion"));
    QSignalSpy finalNextClicked(nextPracticeQuestion, SIGNAL(clicked()));
    INTEGRATION_ASSERT(nextPracticeQuestion && finalNextClicked.isValid()
                       && clickItem(window, nextPracticeQuestion));
    if (finalNextClicked.isEmpty())
        QMetaObject::invokeMethod(nextPracticeQuestion, "click", Qt::DirectConnection);
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.exam()->completed()
               && window->property("screen").toString() == QStringLiteral("results");
    }));

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-sets")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("sets");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    setsScreen = currentScreen(window);
    collectionsPane = setsScreen->findChild<QQuickItem *>(QStringLiteral("studyCollectionsPane"));
    INTEGRATION_ASSERT(collectionsPane);
    auto *savedCollectionButton = findItem(collectionsPane,
                                           QStringLiteral("questionCollection-") + collectionId);
    INTEGRATION_ASSERT(savedCollectionButton && clickItem(window, savedCollectionButton));
    INTEGRATION_ASSERT(waitUntil([&] {
        return collectionsPane->property("activeId").toString() == collectionId
               && collectionsPane->property("memberIds").toList().size() == 2;
    }));
    auto *deleteCollectionButton = collectionsPane->findChild<QQuickItem *>(
            QStringLiteral("deleteQuestionCollection"));
    INTEGRATION_ASSERT(deleteCollectionButton && clickItem(window, deleteCollectionButton));
    auto *deleteDialog = setsScreen->findChild<QObject *>(
            QStringLiteral("deleteQuestionCollectionDialog"));
    INTEGRATION_ASSERT(deleteDialog && waitUntil([&] {
        return deleteDialog->property("visible").toBool();
    }));
    auto *confirmDeleteCollection = deleteDialog->findChild<QQuickItem *>(
            QStringLiteral("confirmDeleteQuestionCollection"));
    INTEGRATION_ASSERT(confirmDeleteCollection && clickItem(window, confirmDeleteCollection));
    INTEGRATION_ASSERT(waitUntil([&] {
        return controller.collections()->count() == 0 && !controller.collections()->busy();
    }));

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("nav-bank")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("bank");
    }));
    INTEGRATION_ASSERT(waitForStack(window));

    INTEGRATION_ASSERT(clickNamed(window, QStringLiteral("bankImportButton")));
    INTEGRATION_ASSERT(waitUntil([&] {
        return window->property("screen").toString() == QStringLiteral("transfer");
    }));
    INTEGRATION_ASSERT(waitForStack(window));
    bulkPathField = waitForItem(window, QStringLiteral("importPathField"));
    bulkImportButton = waitForItem(window, QStringLiteral("importButton"));
    transferScrollView = waitForItem(window, QStringLiteral("transferScrollView"));
    INTEGRATION_ASSERT(bulkPathField && bulkImportButton && transferScrollView);

    const auto cancelledQuestions = makeQuestionBank("cancel", 10000);
    QTemporaryFile cancelledFixture;
    INTEGRATION_ASSERT(cancelledFixture.open()
                       && cancelledFixture.write(cancelledQuestions) == cancelledQuestions.size()
                       && cancelledFixture.flush());
    bulkPathField->setProperty("text", cancelledFixture.fileName());
    INTEGRATION_ASSERT(bulkImportButton->isEnabled());
    const auto questionCountBeforeCancel = controller.workspace()->questionCount();
    QSignalSpy bulkCancelledImport(controller.transfer(), &Transfer::imported);
    auto *cancelAction = currentScreen(window)->findChild<QQuickItem *>(
            QStringLiteral("cancelImport"));
    QSignalSpy cancelActionClicked(cancelAction, SIGNAL(clicked()));
    INTEGRATION_ASSERT(cancelAction && cancelActionClicked.isValid());
    importProgressObserved = false;
    bool cancelButtonClicked = false;
    bool cancelButtonSeen = false;
    bool cancelButtonEnabled = false;
    QTimer cancelPoll;
    cancelPoll.setInterval(1);
    QObject::connect(&cancelPoll, &QTimer::timeout, &controller, [&] {
        if (!controller.transfer()->busy())
            return;
        if (!importProgressObserved)
            return;
        auto *screen = currentScreen(window);
        auto *cancel = findItem(screen, QStringLiteral("cancelImport"));
        if (cancel) {
            cancelButtonSeen = true;
            cancelButtonEnabled = cancel->isEnabled();
        }
        if (cancel && cancel->isVisible() && cancel->isEnabled()) {
            clickItem(window, cancel);
            if (cancelActionClicked.isEmpty())
                QMetaObject::invokeMethod(cancel, "click", Qt::DirectConnection);
            cancelButtonClicked = cancelActionClicked.count() > 0;
            if (cancelButtonClicked)
                cancelPoll.stop();
        }
    });
    cancelPoll.start();
    INTEGRATION_ASSERT(clickItem(window, bulkImportButton));
    const bool cancelFinished = waitUntil([&] { return !controller.transfer()->busy(); }, 30000);
    cancelPoll.stop();
    const auto cancellationError = controller.transfer()->error().toLower();
    if (!cancelFinished || !cancelButtonClicked || !cancellationError.contains(QStringLiteral("cancel"))) {
        std::fprintf(stderr,
                     "Bulk cancellation diagnostics: finished=%d clicked=%d seen=%d enabled=%d signal=%lld busy=%d error='%s' imported=%lld count=%d expected=%d\n",
                     cancelFinished, cancelButtonClicked, cancelButtonSeen, cancelButtonEnabled,
                     static_cast<long long>(cancelActionClicked.count()),
                     controller.transfer()->busy(),
                     qPrintable(controller.transfer()->error()),
                     static_cast<long long>(bulkCancelledImport.count()),
                     controller.workspace()->questionCount(), questionCountBeforeCancel);
    }
    INTEGRATION_ASSERT(cancelFinished && cancelButtonClicked
                       && cancellationError.contains(QStringLiteral("cancel"))
                       && bulkCancelledImport.isEmpty()
                       && controller.workspace()->questionCount() == questionCountBeforeCancel
                       && controller.bank()->count() == 100);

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
