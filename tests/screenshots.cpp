#include "analytics.hpp"
#include "app.hpp"
#include "app_settings.hpp"
#include "exam.hpp"
#include "question_bank.hpp"
#include "study_sets.hpp"
#include "transfer.hpp"
#include "workspace.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QJsonObject>
#include <QQmlApplicationEngine>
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

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("transfer"));
    if (!settle(window, QStringLiteral("transfer")))
        return 12;
    shoot(window, QStringLiteral("04-transfer"));

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("sets"));
    if (!settle(window, QStringLiteral("sets")))
        return 13;
    shoot(window, QStringLiteral("05-sets"));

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

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("progress"));
    if (!settle(window, QStringLiteral("progress")))
        return 22;
    waitUntil([&] { return controller.analytics()->graded() > 0; });
    shoot(window, QStringLiteral("11-progress"));

    navigate(window, QStringLiteral("showRoot"), QStringLiteral("settings"));
    if (!settle(window, QStringLiteral("settings")))
        return 23;
    shoot(window, QStringLiteral("12-settings"));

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

    if (!failures.isEmpty()) {
        std::fprintf(stderr, "%lld screenshot problem(s)\n",
                     static_cast<long long>(failures.size()));
        for (const auto &failure : failures)
            std::fprintf(stderr, "  %s\n", qPrintable(failure));
        return 26;
    }
    return 0;
}
