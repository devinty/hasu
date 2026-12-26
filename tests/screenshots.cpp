#include "analytics.hpp"
#include "app.hpp"
#include "app_settings.hpp"
#include "due_reviews.hpp"
#include "exam.hpp"
#include "history.hpp"
#include "kernel_client.hpp"
#include "question_bank.hpp"
#include "study_collections.hpp"
#include "study_sets.hpp"
#include "transfer.hpp"
#include "workspace.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRectF>
#include <QSettings>
#include <QSignalSpy>
#include <QSize>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

Q_IMPORT_QML_PLUGIN(Hasu_MotionPlugin)

// Renders every Desktop screen with the offscreen platform and stores PNGs.
// The test is deterministic: reduced motion disables transitions and the image
// size matches the fixed window. Synthetic fixtures are created here only and
// are never written into the application or its resources.
namespace {

QStringList failures;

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

QRectF rectInItem(QQuickItem *item, QQuickItem *coordinateItem) {
    return item->mapRectToItem(coordinateItem, item->boundingRect());
}

bool contained(QQuickItem *item, QQuickItem *container) {
    const QRectF bounds(0, 0, container->width(), container->height());
    return bounds.adjusted(-0.75, -0.75, 0.75, 0.75).contains(rectInItem(item, container));
}

QQuickItem *currentScreen(QQuickWindow *window) {
    auto *stack = window->findChild<QQuickItem *>(QStringLiteral("stack"));
    return stack ? stack->property("currentItem").value<QQuickItem *>() : nullptr;
}

bool revealItem(QQuickItem *viewport, QQuickItem *item) {
    if (!viewport || !item)
        return false;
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
    auto contentY = flickable->property("contentY").toReal();
    if (position.y() < 0)
        contentY += position.y();
    else if (position.y() + item->height() > viewport->height())
        contentY += position.y() + item->height() - viewport->height();
    const auto maximum = std::max<qreal>(
            0, flickable->property("contentHeight").toReal() - flickable->height());
    flickable->setProperty("contentY", std::clamp<qreal>(contentY, 0, maximum));
    QCoreApplication::processEvents();
    const auto visible = item->mapToItem(viewport, QPointF(0, 0));
    return visible.y() >= 0 && visible.y() + item->height() <= viewport->height();
}

bool verifyScreenGeometry(QQuickWindow *window, const QString &name) {
    auto *screen = currentScreen(window);
    if (!screen || screen->width() <= 0 || screen->height() <= 0
        || !contained(screen, window->contentItem())) {
        failures.append(QStringLiteral("%1: current screen root is collapsed or clipped").arg(name));
        return false;
    }

    QList<QQuickItem *> pending{window->contentItem()};
    const QRectF viewport(0, 0, window->contentItem()->width(), window->contentItem()->height());
    while (!pending.isEmpty()) {
        auto *parent = pending.takeLast();
        for (auto *item : parent->childItems()) {
            pending.append(item);
            if (!item->isVisible())
                continue;
            const auto truncatedIndex = item->metaObject()->indexOfProperty("truncated");
            const auto elideIndex = item->metaObject()->indexOfProperty("elide");
            if (truncatedIndex >= 0 && item->property("truncated").toBool()
                && (elideIndex < 0 || item->property("elide").toInt() == 0))
                failures.append(QStringLiteral("%1: text is truncated at %2")
                                    .arg(name, item->objectName()));
            if (!item->isEnabled() || item->metaObject()->indexOfSignal("clicked()") < 0)
                continue;
            const auto bounds = rectInItem(item, window->contentItem());
            if (item->width() < 18 || item->height() < 18) {
                failures.append(QStringLiteral("%1: interactive control %2 is collapsed")
                                    .arg(name, item->objectName()));
                continue;
            }
            if (viewport.adjusted(-0.75, -0.75, 0.75, 0.75).contains(bounds))
                continue;
            bool scrollable = false;
            for (auto *ancestor = item->parentItem(); ancestor; ancestor = ancestor->parentItem()) {
                if (ancestor->clip()) {
                    scrollable = true;
                    break;
                }
            }
            if (!scrollable)
                failures.append(QStringLiteral("%1: interactive control %2 is clipped")
                                    .arg(name, item->objectName()));
        }
    }
    return true;
}

bool verifyTransferGeometry(QQuickWindow *window, const QString &name) {
    auto *screen = currentScreen(window);
    auto *cards = findItem(screen, QStringLiteral("transferCardsLayout"));
    auto *importCard = findItem(screen, QStringLiteral("importSurface"));
    auto *exportCard = findItem(screen, QStringLiteral("exportSurface"));
    auto *browse = findItem(screen, QStringLiteral("browseImportButton"));
    auto *importButton = findItem(screen, QStringLiteral("importButton"));
    auto *pathField = findItem(screen, QStringLiteral("importPathField"));
    auto *exportButton = findItem(screen, QStringLiteral("exportButton"));
    if (!cards || !importCard || !exportCard || !browse || !importButton || !pathField
        || !exportButton) {
        failures.append(QStringLiteral("%1: transfer controls are missing").arg(name));
        return false;
    }

    const auto columns = cards->property("columns").toInt();
    const auto importBounds = rectInItem(importCard, cards);
    const auto exportBounds = rectInItem(exportCard, cards);
    const auto expectedColumns = cards->width() < 1000 ? 1 : 2;
    const auto balanced = std::abs(importBounds.width() - exportBounds.width()) <= 1.0;
    const auto browseContained = contained(browse, importCard);
    const auto importButtonContained = contained(importButton, importCard);
    const auto pathContained = contained(pathField, importCard);
    const auto exportButtonContained = contained(exportButton, exportCard);
    const auto visibleControls = browseContained && importButtonContained && pathContained
                                 && exportButtonContained;
    bool arrangement = columns == expectedColumns && balanced
                       && importBounds.width() > (columns == 2 ? 400 : 600)
                       && exportBounds.width() > (columns == 2 ? 400 : 600);
    if (columns == 2) {
        arrangement = arrangement && std::abs(importBounds.y() - exportBounds.y()) <= 1.0
                      && exportBounds.left() >= importBounds.right() + 16;
    } else {
        arrangement = arrangement && std::abs(importBounds.x() - exportBounds.x()) <= 1.0
                      && exportBounds.top() >= importBounds.bottom() + 16;
    }
    if (!arrangement || !visibleControls || !browse->isEnabled()) {
        failures.append(QStringLiteral(
                                "%1: transfer geometry columns=%2/%3 grid=%4 cards=%5x%6@%7,%8 and %9x%10@%11,%12 controls=%13,%14,%15,%16 browseEnabled=%17")
                                .arg(name)
                                .arg(columns)
                                .arg(expectedColumns)
                                .arg(cards->width())
                                .arg(importBounds.width())
                                .arg(importBounds.height())
                                .arg(importBounds.x())
                                .arg(importBounds.y())
                                .arg(exportBounds.width())
                                .arg(exportBounds.height())
                                .arg(exportBounds.x())
                                .arg(exportBounds.y())
                                .arg(browseContained)
                                .arg(importButtonContained)
                                .arg(pathContained)
                                .arg(exportButtonContained)
                                .arg(browse->isEnabled()));
        return false;
    }
    return true;
}

bool verifySurfaceRow(QQuickWindow *window, const QString &name, const QStringList &surfaceNames,
                      qreal minimumWidth, bool equalWidths) {
    auto *screen = currentScreen(window);
    QList<QRectF> bounds;
    for (const auto &surfaceName : surfaceNames) {
        auto *surface = findItem(screen, surfaceName);
        if (!surface || !surface->isVisible() || surface->width() < minimumWidth
            || surface->height() <= 0) {
            failures.append(QStringLiteral("%1: surface %2 is missing or collapsed")
                                .arg(name, surfaceName));
            return false;
        }
        bounds.append(rectInItem(surface, screen));
    }
    for (int index = 1; index < bounds.size(); ++index) {
        if (bounds.at(index).left() < bounds.at(index - 1).right() - 1.0
            || (equalWidths
                && std::abs(bounds.at(index).width() - bounds.first().width()) > 1.0)) {
            failures.append(QStringLiteral("%1: surfaces overlap or have imbalanced widths")
                                .arg(name));
            return false;
        }
    }
    return true;
}

bool waitUntil(const std::function<bool()> &predicate, int timeout = 10000) {
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeout) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
        if (predicate())
            return true;
        QTest::qWait(20);
    }
    return predicate();
}

void navigate(QQuickWindow *window, const QString &function, const QString &argument) {
    const QByteArray name = function.toLatin1();
    QMetaObject::invokeMethod(window, name.constData(), Q_ARG(QVariant, QVariant(argument)));
}

bool settle(QQuickWindow *window, const QString &screen) {
    return waitUntil([&] {
        return window->property("screen").toString() == screen
               && !window->findChild<QQuickItem *>(QStringLiteral("stack"))
                       ->property("busy")
                       .toBool();
    });
}

QString outputDirectory() {
    const auto fromEnvironment = qEnvironmentVariable("HASU_SCREENSHOT_DIR");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;
    return QCoreApplication::applicationDirPath() + QStringLiteral("/screenshots");
}

bool shoot(QQuickWindow *window, const QString &name, const QString &suffix = {}) {
    QTest::qWait(180);
    QCoreApplication::processEvents();
    const auto image = window->grabWindow();
    if (image.isNull()) {
        failures.append(QStringLiteral("%1: empty grab").arg(name + suffix));
        return false;
    }
    if (image.width() < 640 || image.height() < 480) {
        failures.append(QStringLiteral("%1: unexpected size %2x%3")
                            .arg(name + suffix)
                            .arg(image.width())
                            .arg(image.height()));
        return false;
    }
    const auto path = outputDirectory() + QStringLiteral("/") + name + suffix
                      + QStringLiteral(".png");
    if (!image.save(path)) {
        failures.append(QStringLiteral("%1: could not save %2").arg(name + suffix, path));
        return false;
    }
    std::printf("%s\n", qPrintable(path));
    return true;
}

} // namespace

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("HasuDesktopTests"));
    QCoreApplication::setApplicationName(QStringLiteral("desktop-screenshots"));

    QTemporaryDir workspace;
    QTemporaryDir config;
    if (!workspace.isValid() || !config.isValid())
        return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, config.path());
    { QSettings raw; raw.clear(); }

    if (!QDir().mkpath(outputDirectory()))
        return 2;

    AppSettings settings;
    settings.setReducedMotion(true);
    App controller(&settings, workspace.path(), true);

    QQmlApplicationEngine engine;
    exposeApp(&engine, &controller);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 3;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window || !QTest::qWaitForWindowExposed(window))
        return 4;
    if (!waitUntil([&] { return controller.workspace()->isOpen(); }))
        return 27;
    if (!settle(window, QStringLiteral("dashboard")))
        return 5;

    // First-launch wizard.
    controller.resetOnboarding();
    if (!settle(window, QStringLiteral("onboarding")))
        return 6;
    shoot(window, QStringLiteral("01-onboarding"));
    controller.completeOnboarding();
    if (!settle(window, QStringLiteral("dashboard")))
        return 7;

    // Synthetic two-question fixture, imported through the public transfer API.
    QTemporaryFile fixture;
    if (!fixture.open())
        return 8;
    fixture.write(R"([
        {"uid":"shot-1","prompt":"Which structure stores the pending write set?",
         "choices":["Journal","Heap","Stack","Cache"],"correct":[0],
         "section":"Storage","topic":"Durability","type":"choice","scenario":"A database restarts after a crash."},
        {"uid":"shot-2","prompt":"What is 7 × 8?","correct":[56],
         "section":"Arithmetic","topic":"Multiplication","type":"numerical"}
    ])");
    fixture.flush();
    controller.transfer()->importUrl(QUrl::fromLocalFile(fixture.fileName()));
    if (!waitUntil([&] { return controller.bank()->count() == 2; }))
        return 9;

    // A saved study set makes the sets screen show its populated state.
    QSignalSpy savedSpy(controller.sets(), &StudySets::saveFinished);
    const auto saveJob = controller.sets()->save(QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Weekend review")},
        {QStringLiteral("count"), 2},
        {QStringLiteral("types"), QVariantList{QStringLiteral("choice"),
                                               QStringLiteral("numerical")}},
        {QStringLiteral("mode"), QStringLiteral("equal")},
        {QStringLiteral("groups"),
         QVariantList{QVariantMap{{QStringLiteral("section"), QStringLiteral("Storage")}},
                      QVariantMap{{QStringLiteral("section"), QStringLiteral("Arithmetic")}}}}});
    if (saveJob == 0 || !waitUntil([&] { return savedSpy.count() == 1; }))
        return 10;
    if (!savedSpy.takeFirst().at(1).toMap().value(QStringLiteral("ok")).toBool())
        return 29;
    if (!waitUntil([&] { return controller.sets()->count() == 1 && !controller.sets()->busy(); }))
        return 30;
    const QVariantList collectionRows{
            controller.bank()->at(0).value(QStringLiteral("rowId")).toString(),
            controller.bank()->at(1).value(QStringLiteral("rowId")).toString()};
    if (controller.collections()->save(QStringLiteral("Weekend questions"), collectionRows) == 0
        || !waitUntil([&] {
               return controller.collections()->count() == 1
                      && !controller.collections()->busy();
           }))
        return 31;
    // Let the import toast fade so screenshots show the settled interface.
    QTest::qWait(3900);

    settings.setThemeMode(1);
    shoot(window, QStringLiteral("02-dashboard"), QStringLiteral("-light"));
    settings.setThemeMode(2);
    shoot(window, QStringLiteral("02-dashboard"), QStringLiteral("-dark"));
    settings.setThemeMode(0);

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("bank"));
    if (!settle(window, QStringLiteral("bank")))
        return 11;
    shoot(window, QStringLiteral("03-bank"));

    auto *bankScreen = currentScreen(window);
    const auto bankRow = controller.bank()->at(0);
    const auto rowId = bankRow.value(QStringLiteral("rowId")).toString();
    const auto revision = bankRow.value(QStringLiteral("revision")).toInt();
    const auto sourceJson = bankRow.value(QStringLiteral("sourceJson")).toString();
    if (!QMetaObject::invokeMethod(
                bankScreen, "openEditor", Qt::DirectConnection,
                Q_ARG(QVariant, QVariant(rowId)), Q_ARG(QVariant, QVariant(revision)),
                Q_ARG(QVariant, QVariant(sourceJson)), Q_ARG(QVariant, QVariant(false))))
        return 35;
    auto *editorDialog = bankScreen->findChild<QObject *>(QStringLiteral("editQuestionDialog"));
    if (!editorDialog
        || !waitUntil([&] { return editorDialog->property("visible").toBool(); }))
        return 36;
    settings.setThemeMode(2);
    QTest::qWait(80);
    shoot(window, QStringLiteral("03-bank-editor-dark"));
    settings.setThemeMode(1);
    QTest::qWait(80);
    shoot(window, QStringLiteral("03-bank-editor-light"));
    settings.setThemeMode(2);
    QTest::qWait(80);
    auto *promptEditor = editorDialog->findChild<QQuickItem *>(
            QStringLiteral("questionPromptEditor"));
    auto *saveQuestion = editorDialog->findChild<QQuickItem *>(
            QStringLiteral("saveQuestionRevision"));
    if (!promptEditor || !saveQuestion)
        return 37;
    promptEditor->setProperty("text", QStringLiteral("Which structure stores the pending write set?"));
    QSignalSpy revisedQuestion(controller.bank(), &QuestionBank::mutationFinished);
    if (!QMetaObject::invokeMethod(saveQuestion, "click", Qt::DirectConnection)
        || !waitUntil([&] { return revisedQuestion.count() == 1; }))
        return 38;
    if (!revisedQuestion.takeFirst().at(1).toBool()
        || !waitUntil([&] {
               return !controller.bank()->busy()
                      && controller.bank()->at(0).value(QStringLiteral("revision")).toInt() > revision;
           }))
        return 39;
    QTest::qWait(3900);
    const auto revisedRow = controller.bank()->at(0);
    const auto revisedId = revisedRow.value(QStringLiteral("rowId")).toString();
    controller.bank()->loadRevisions(revisedId);
    if (!waitUntil([&] { return controller.bank()->revisionHistory().size() >= 2; }))
        return 40;
    auto *revisionsDialog = bankScreen->findChild<QObject *>(
            QStringLiteral("questionRevisionDialog"));
    if (!revisionsDialog || !QMetaObject::invokeMethod(revisionsDialog, "open",
                                                       Qt::DirectConnection))
        return 41;
    QTest::qWait(150);
    shoot(window, QStringLiteral("03-bank-revisions-dark"));
    settings.setThemeMode(1);
    QTest::qWait(80);
    shoot(window, QStringLiteral("03-bank-revisions-light"));
    settings.setThemeMode(2);
    QTest::qWait(80);
    QMetaObject::invokeMethod(revisionsDialog, "close", Qt::DirectConnection);

    auto *moveToTrash = bankScreen->findChild<QQuickItem *>(QStringLiteral("questionVisibility"));
    if (!moveToTrash || !QMetaObject::invokeMethod(moveToTrash, "click", Qt::DirectConnection))
        return 42;
    auto *trashConfirmation = bankScreen->findChild<QObject *>(
            QStringLiteral("questionTrashConfirmation"));
    if (!trashConfirmation
        || !waitUntil([&] { return trashConfirmation->property("visible").toBool(); }))
        return 43;
    shoot(window, QStringLiteral("03-bank-trash-confirmation-dark"));
    settings.setThemeMode(1);
    QTest::qWait(80);
    shoot(window, QStringLiteral("03-bank-trash-confirmation-light"));
    settings.setThemeMode(2);
    QTest::qWait(80);
    QMetaObject::invokeMethod(trashConfirmation, "close", Qt::DirectConnection);
    if (controller.bank()->setDeleted(revisedId,
                                      controller.bank()->at(0).value(QStringLiteral("revision")).toInt(),
                                      true) == 0
        || !waitUntil([&] {
               return !controller.bank()->busy()
                      && controller.bank()->count() == 1;
           }))
        return 44;
    auto *trashToggle = bankScreen->findChild<QQuickItem *>(QStringLiteral("bankTrashToggle"));
    if (!trashToggle || !QMetaObject::invokeMethod(trashToggle, "click", Qt::DirectConnection)
        || !waitUntil([&] {
               return controller.bank()->deletedOnly() && controller.bank()->count() == 1;
           }))
        return 45;
    shoot(window, QStringLiteral("03-bank-trash"));
    if (controller.bank()->setDeleted(revisedId,
                                      controller.bank()->at(0).value(QStringLiteral("revision")).toInt(),
                                      false) == 0
        || !waitUntil([&] {
               return !controller.bank()->busy()
                      && controller.bank()->deletedOnly() && controller.bank()->count() == 0;
           }))
        return 46;
    if (!QMetaObject::invokeMethod(trashToggle, "click", Qt::DirectConnection)
        || !waitUntil([&] {
               return !controller.bank()->deletedOnly() && !controller.bank()->busy()
                      && controller.bank()->count() == 2;
           }))
        return 47;

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("transfer"));
    if (!settle(window, QStringLiteral("transfer")))
        return 12;
    shoot(window, QStringLiteral("04-transfer"));

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("sets"));
    if (!settle(window, QStringLiteral("sets")))
        return 13;
    auto *setsScreen = currentScreen(window);
    auto *collectionsPane = findItem(setsScreen, QStringLiteral("studyCollectionsPane"));
    if (!collectionsPane
        || !QMetaObject::invokeMethod(collectionsPane, "selectCollection", Qt::DirectConnection,
                                      Q_ARG(QVariant, QVariant(QStringLiteral("Weekend questions"))))
        || !waitUntil([&] {
               return collectionsPane->property("activeId").toString()
                              == QStringLiteral("Weekend questions")
                      && collectionsPane->property("memberIds").toList().size() == 2;
           }))
        return 32;
    shoot(window, QStringLiteral("05-sets"));
    auto *addQuestionsTab = findItem(collectionsPane, QStringLiteral("questionCollectionAddTab"));
    if (!addQuestionsTab || !QMetaObject::invokeMethod(addQuestionsTab, "click",
                                                       Qt::DirectConnection)
        || !waitUntil([&] { return collectionsPane->property("detailTab").toInt() == 1; }))
        return 59;
    shoot(window, QStringLiteral("05-sets-add-questions"));
    auto *membersTab = findItem(collectionsPane, QStringLiteral("questionCollectionMembersTab"));
    if (!membersTab || !QMetaObject::invokeMethod(membersTab, "click", Qt::DirectConnection)
        || !waitUntil([&] { return collectionsPane->property("detailTab").toInt() == 0; }))
        return 60;
    auto *libraryTabs = findItem(setsScreen, QStringLiteral("studyLibraryTabs"));
    if (!libraryTabs)
        return 33;
    libraryTabs->setProperty("currentIndex", 1);
    if (!waitUntil([&] { return libraryTabs->property("currentIndex").toInt() == 1; }))
        return 34;
    shoot(window, QStringLiteral("05-sets-profiles"));

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("setWizard"));
    if (!settle(window, QStringLiteral("setWizard")))
        return 14;
    auto *wizard = findItem(window->contentItem(), QStringLiteral("setWizardRoot"));
    if (!wizard)
        return 15;
    for (int step = 0; step < 4; ++step) {
        wizard->setProperty("step", step);
        QTest::qWait(150);
        shoot(window, QStringLiteral("06-setWizard-%1").arg(step + 1));
    }
    navigate(window, QStringLiteral("showRoot"), QStringLiteral("dashboard"));
    if (!settle(window, QStringLiteral("dashboard")))
        return 16;

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("examSetup"));
    if (!settle(window, QStringLiteral("examSetup")))
        return 17;
    shoot(window, QStringLiteral("07-examSetup"));

    controller.exam()->configure(QVariantMap{{QStringLiteral("count"), 2}});
    controller.exam()->start();
    if (!waitUntil([&] { return controller.exam()->active(); }))
        return 18;
    if (!settle(window, QStringLiteral("exam")))
        return 19;
    shoot(window, QStringLiteral("08-exam"));
    controller.exam()->toggleChoice(0);
    controller.exam()->goTo(1);
    QTest::qWait(120);
    shoot(window, QStringLiteral("09-exam-answered"));
    controller.exam()->submit();
    if (!waitUntil([&] { return controller.exam()->completed(); }))
        return 20;
    if (!settle(window, QStringLiteral("results")))
        return 21;
    shoot(window, QStringLiteral("10-results"));
    controller.exam()->reset();

    const auto dueRowId = controller.bank()->at(0).value(QStringLiteral("rowId")).toString();
    hasu::Client reviewSeeder;
    if (!reviewSeeder.open(hasu::databasePath(workspace.path())))
        return 48;
    const auto seededDue = reviewSeeder.call(
            QStringLiteral("review.record"),
            QJsonDocument(QJsonObject{{QStringLiteral("row"), QJsonValue(dueRowId.toLongLong())},
                                      {QStringLiteral("rating"), QStringLiteral("Again")},
                                      {QStringLiteral("now"),
                                       QDateTime::currentMSecsSinceEpoch() - 86400000LL}}));
    reviewSeeder.close();
    if (!seededDue.ok)
        return 49;
    controller.dueReviews()->reload();
    if (!waitUntil([&] {
            return controller.dueReviews()->count() == 1 && !controller.dueReviews()->busy();
        }))
        return 50;

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("progress"));
    if (!settle(window, QStringLiteral("progress")))
        return 22;
    waitUntil([&] { return controller.analytics()->graded() > 0; });
    shoot(window, QStringLiteral("11-progress"));

    controller.exam()->startReview(controller.dueReviews()->rowIds());
    if (!waitUntil([&] {
            return controller.exam()->active() && controller.exam()->reviewSession();
        }) || !settle(window, QStringLiteral("exam")))
        return 51;
    shoot(window, QStringLiteral("09a-spaced-review"));
    controller.exam()->toggleChoice(0);
    controller.exam()->submit();
    if (!waitUntil([&] { return controller.exam()->completed(); })
        || !settle(window, QStringLiteral("results")))
        return 52;
    shoot(window, QStringLiteral("10a-spaced-review-results"));
    auto *dueResults = currentScreen(window);
    auto *dueResultsScroll = findItem(dueResults, QStringLiteral("resultsScrollView"));
    auto *dueRatingAction = findItem(dueResults, QStringLiteral("reviewRating-Good"));
    if (!revealItem(dueResultsScroll, dueRatingAction))
        return 57;
    shoot(window, QStringLiteral("10a-spaced-review-actions"));
    auto *reviewRating = findItem(currentScreen(window), QStringLiteral("reviewRating-Good"));
    QSignalSpy reviewRecorded(controller.history(), &HistoryModel::reviewCompleted);
    if (!reviewRating || !QMetaObject::invokeMethod(reviewRating, "tapped", Qt::DirectConnection)
        || !waitUntil([&] { return reviewRecorded.count() == 1; }))
        return 53;

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("progress"));
    if (!settle(window, QStringLiteral("progress"))
        || !waitUntil([&] {
               return controller.history()->loaded() && controller.history()->count() > 0
                      && !controller.history()->busy();
           }))
        return 54;
    auto *progressScreen = currentScreen(window);
    auto *attempt = findItem(progressScreen, QStringLiteral("historyAttempt-0"));
    if (!attempt || !QMetaObject::invokeMethod(attempt, "openReview", Qt::DirectConnection)
        || !settle(window, QStringLiteral("results")))
        return 55;
    auto *historicalResults = currentScreen(window);
    if (!waitUntil([&] {
            return historicalResults->property("historical").toBool()
                   && !historicalResults->property("reviewDetails").toMap().isEmpty();
        }))
        return 56;
    shoot(window, QStringLiteral("10b-historical-review"));
    auto *historicalScroll = findItem(historicalResults, QStringLiteral("resultsScrollView"));
    auto *historicalRating = findItem(historicalResults, QStringLiteral("reviewRating-Good"));
    if (!revealItem(historicalScroll, historicalRating))
        return 58;
    shoot(window, QStringLiteral("10b-historical-review-actions"));

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("settings"));
    if (!settle(window, QStringLiteral("settings")))
        return 23;
    shoot(window, QStringLiteral("12-settings"));

    const QList<QSize> responsiveSizes{QSize(1024, 768), QSize(1280, 720), QSize(1366, 768),
                                       QSize(1920, 1080)};
    const QList<QPair<int, QString>> themes{{1, QStringLiteral("light")},
                                            {2, QStringLiteral("dark")}};
    const QList<QPair<QString, QString>> rootScreens{
            {QStringLiteral("dashboard"), QStringLiteral("02-dashboard")},
            {QStringLiteral("bank"), QStringLiteral("03-bank")},
            {QStringLiteral("transfer"), QStringLiteral("04-transfer")},
            {QStringLiteral("sets"), QStringLiteral("05-sets")},
            {QStringLiteral("setWizard"), QStringLiteral("06-setWizard")},
            {QStringLiteral("examSetup"), QStringLiteral("07-examSetup")},
            {QStringLiteral("progress"), QStringLiteral("11-progress")}};
    auto captureResponsive = [&](const QString &screen, const QString &name,
                                 const QString &suffix) {
        if (!settle(window, screen)) {
            failures.append(QStringLiteral("%1: screen did not settle").arg(name + suffix));
            return;
        }
        if (screen == QStringLiteral("transfer")) {
            auto *activeScreen = currentScreen(window);
            auto *cards = findItem(activeScreen, QStringLiteral("transferCardsLayout"));
            auto *importCard = findItem(activeScreen, QStringLiteral("importSurface"));
            auto *exportCard = findItem(activeScreen, QStringLiteral("exportSurface"));
            if (!waitUntil([&] {
                    return cards && importCard && exportCard && cards->width() > 0
                           && importCard->width() > 0 && exportCard->width() > 0;
                }))
                failures.append(QStringLiteral("%1: transfer layout did not receive geometry")
                                    .arg(name + suffix));
        }
        if (screen == QStringLiteral("sets")) {
            auto *setsScreen = currentScreen(window);
            auto *collectionsPane = findItem(setsScreen, QStringLiteral("studyCollectionsPane"));
            if (!collectionsPane
                || !QMetaObject::invokeMethod(
                        collectionsPane, "selectCollection", Qt::DirectConnection,
                        Q_ARG(QVariant, QVariant(QStringLiteral("Weekend questions"))))
                || !waitUntil([&] {
                       return collectionsPane->property("activeId").toString()
                                      == QStringLiteral("Weekend questions")
                              && collectionsPane->property("memberIds").toList().size() == 2;
                   })) {
                failures.append(QStringLiteral("%1: collection details did not load")
                                    .arg(name + suffix));
            } else {
                auto *memberViewport = findItem(collectionsPane,
                                                QStringLiteral("questionCollectionMembers"));
                if (!memberViewport) {
                    failures.append(QStringLiteral("%1: ordered member rows were not created")
                                        .arg(name + suffix));
                } else {
                    if (!waitUntil([&] {
                            return memberViewport->height() > 0
                                   && memberViewport->property("contentHeight").toReal() > 0;
                        })) {
                        failures.append(QStringLiteral("%1: member list geometry did not settle")
                                            .arg(name + suffix));
                        verifyScreenGeometry(window, name + suffix);
                        return;
                    }
                    const auto contentHeight =
                            memberViewport->property("contentHeight").toReal();
                    if (contentHeight > memberViewport->height())
                        memberViewport->setProperty(
                                "contentY", contentHeight - memberViewport->height());
                    QQuickItem *secondMember = nullptr;
                    if (!waitUntil([&] {
                            secondMember = findItem(
                                    collectionsPane, QStringLiteral("questionCollectionMember-1"));
                            return secondMember != nullptr;
                        })) {
                        failures.append(QStringLiteral("%1: ordered member rows were not created")
                                            .arg(name + suffix));
                        verifyScreenGeometry(window, name + suffix);
                        return;
                    }
                    const auto memberPosition =
                            secondMember->mapToItem(memberViewport, QPointF(0, 0));
                    if (memberPosition.y() < -0.75
                        || memberPosition.y() + secondMember->height()
                                   > memberViewport->height() + 0.75) {
                        failures.append(QStringLiteral("%1: second member is clipped")
                                            .arg(name + suffix));
                    }
                }
            }
        }
        verifyScreenGeometry(window, name + suffix);
        if (screen == QStringLiteral("dashboard")) {
            verifySurfaceRow(window, name + suffix,
                             {QStringLiteral("dashboardStudySurface"),
                              QStringLiteral("dashboardAccuracySurface")},
                             300, false);
        } else if (screen == QStringLiteral("bank")) {
            verifySurfaceRow(window, name + suffix,
                             {QStringLiteral("bankListSurface"), QStringLiteral("bankDetail")},
                             300, false);
        } else if (screen == QStringLiteral("exam")) {
            verifySurfaceRow(window, name + suffix,
                             {QStringLiteral("examQuestionSurface"),
                              QStringLiteral("examNavigatorSurface")},
                             200, false);
        } else if (screen == QStringLiteral("examSetup")) {
            verifySurfaceRow(window, name + suffix,
                             {QStringLiteral("examOptionsSurface"),
                              QStringLiteral("examSummarySurface")},
                             250, false);
        } else if (screen == QStringLiteral("progress")) {
            verifySurfaceRow(window, name + suffix,
                             {QStringLiteral("progressAccuracySurface"),
                              QStringLiteral("progressRetentionSurface"),
                              QStringLiteral("progressEvidenceSurface")},
                             200, true);
        }
        if (screen == QStringLiteral("transfer"))
            verifyTransferGeometry(window, name + suffix);
        shoot(window, name, suffix);
    };

    for (const auto &size : responsiveSizes) {
        window->resize(size);
        if (!waitUntil([&] { return window->width() == size.width()
                                    && window->height() == size.height(); })) {
            failures.append(QStringLiteral("Window did not resize to %1x%2")
                                .arg(size.width())
                                .arg(size.height()));
            continue;
        }
        for (const auto &theme : themes) {
            settings.setThemeMode(theme.first);
            QCoreApplication::processEvents();
            const auto suffix = QStringLiteral("-%1x%2-%3")
                                        .arg(size.width())
                                        .arg(size.height())
                                        .arg(theme.second);

            controller.resetOnboarding();
            captureResponsive(QStringLiteral("onboarding"),
                              QStringLiteral("responsive-01-onboarding"), suffix);
            controller.completeOnboarding();
            if (!settle(window, QStringLiteral("dashboard"))) {
                failures.append(QStringLiteral("Dashboard did not resume after onboarding %1")
                                    .arg(suffix));
                continue;
            }

            for (const auto &screen : rootScreens) {
                navigate(window, QStringLiteral("showRoot"), screen.first);
                if (!settle(window, screen.first)) {
                    failures.append(QStringLiteral("%1 did not settle %2")
                                        .arg(screen.first, suffix));
                    continue;
                }
                if (screen.first == QStringLiteral("setWizard")) {
                    auto *wizard = findItem(window->contentItem(), QStringLiteral("setWizardRoot"));
                    if (wizard)
                        wizard->setProperty("step", 0);
                }
                captureResponsive(screen.first,
                                  QStringLiteral("responsive-") + screen.second, suffix);
            }

            controller.exam()->configure(QVariantMap{{QStringLiteral("count"), 2}});
            controller.exam()->start();
            if (!waitUntil([&] { return controller.exam()->active(); })) {
                failures.append(QStringLiteral("Examination did not start %1").arg(suffix));
                continue;
            }
            captureResponsive(QStringLiteral("exam"), QStringLiteral("responsive-08-exam"),
                              suffix);
            controller.exam()->submit();
            if (!waitUntil([&] { return controller.exam()->completed(); })) {
                failures.append(QStringLiteral("Examination did not complete %1").arg(suffix));
                controller.exam()->reset();
                continue;
            }
            captureResponsive(QStringLiteral("results"), QStringLiteral("responsive-10-results"),
                              suffix);
            controller.exam()->reset();

            for (const auto &screen : {QStringLiteral("progress"), QStringLiteral("settings")}) {
                navigate(window, QStringLiteral("showRoot"), screen);
                captureResponsive(screen,
                                  screen == QStringLiteral("progress")
                                          ? QStringLiteral("responsive-11-progress")
                                          : QStringLiteral("responsive-12-settings"),
                                  suffix);
            }
        }
    }
    settings.setThemeMode(0);

    // Empty workspace: the first-launch and empty-bank states must stay legible.
    QTemporaryDir empty;
    if (!empty.isValid() || !controller.changeWorkspace(QUrl::fromLocalFile(empty.path())))
        return 24;
    if (!waitUntil([&] {
            return controller.workspace()->isOpen()
                   && controller.workspace()->path() == empty.path();
        }))
        return 28;
    navigate(window, QStringLiteral("showRoot"), QStringLiteral("dashboard"));
    if (!settle(window, QStringLiteral("dashboard")))
        return 25;
    shoot(window, QStringLiteral("13-dashboard-empty"));
    navigate(window, QStringLiteral("showRoot"), QStringLiteral("bank"));
    if (!settle(window, QStringLiteral("bank")))
        return 31;
    verifyScreenGeometry(window, QStringLiteral("14-bank-empty"));
    shoot(window, QStringLiteral("14-bank-empty"));
    navigate(window, QStringLiteral("showRoot"), QStringLiteral("sets"));
    if (!settle(window, QStringLiteral("sets")))
        return 32;
    verifyScreenGeometry(window, QStringLiteral("15-sets-empty"));
    shoot(window, QStringLiteral("15-sets-empty"));

    if (!failures.isEmpty()) {
        std::fprintf(stderr, "%lld screenshot problem(s)\n",
                     static_cast<long long>(failures.size()));
        for (const auto &failure : failures)
            std::fprintf(stderr, "  %s\n", qPrintable(failure));
        return 26;
    }
    return 0;
}
