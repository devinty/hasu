#include "app.hpp"

#include "analytics.hpp"
#include "app_settings.hpp"
#include "exam.hpp"
#include "history.hpp"
#include "kernel_worker.hpp"
#include "question_bank.hpp"
#include "study_sets.hpp"
#include "transfer.hpp"
#include "workspace.hpp"

#include <QQmlContext>
#include <QQmlEngine>

App::App(AppSettings *settings, const QString &initialWorkspace, bool forceOnboarded,
         QObject *parent)
    : QObject(parent),
      settings_(settings),
      worker_(new KernelWorker(this)),
      workspace_(new Workspace(worker_, this)),
      bank_(new QuestionBank(worker_, workspace_, this)),
      filter_(new BankFilter(this)),
      sets_(new StudySets(worker_, workspace_, this)),
      history_(new HistoryModel(worker_, workspace_, this)),
      analytics_(new Analytics(worker_, workspace_, this)),
      exam_(new Exam(worker_, workspace_, this)),
      transfer_(new Transfer(worker_, workspace_, this)) {
    filter_->setSourceModel(bank_);
    if (forceOnboarded && !settings_->onboarded())
        settings_->setOnboarded(true);

    connect(workspace_, &Workspace::opened, this, [this] {
        settings_->setWorkspacePath(workspace_->path());
        reloadAll();
    });
    connect(workspace_, &Workspace::changed, this, [this] {
        emit readyChanged();
        emit errorChanged();
    });
    connect(workspace_, &Workspace::closed, this, [this] {
        emit readyChanged();
        emit errorChanged();
    });
    connect(settings_, &AppSettings::changed, this, [this] {
        emit firstRunChanged();
        emit errorChanged();
    });
    connect(transfer_, &Transfer::imported, this, [this] {
        bank_->load();
        workspace_->refreshSummary();
    });
    connect(exam_, &Exam::sessionCompleted, this, [this] {
        workspace_->refreshSummary();
        history_->load();
        analytics_->load();
    });
    connect(exam_, &Exam::failed, this, [this](const QString &message) { setError(message); });

    if (!initialWorkspace.isEmpty()) {
        workspace_->openWorkspace(QUrl::fromLocalFile(initialWorkspace));
    } else if (!settings_->workspacePath().isEmpty()) {
        workspace_->openWorkspace(QUrl::fromLocalFile(settings_->workspacePath()));
    }
}

App::~App() { worker_->stop(); }

bool App::firstRun() const { return !settings_->onboarded(); }

bool App::ready() const { return workspace_->isOpen() && !workspace_->busy(); }

QString App::error() const { return error_.isEmpty() ? workspace_->error() : error_; }

QString App::version() const { return settings_->version(); }

QString App::suggestedWorkspace() const { return settings_->suggestedWorkspace(); }

void App::reloadAll() {
    bank_->load();
    history_->load();
    analytics_->load();
    sets_->reload();
    exam_->reset();
    error_.clear();
    emit errorChanged();
    emit readyChanged();
}

void App::completeOnboarding() {
    settings_->setOnboarded(true);
    emit firstRunChanged();
}

void App::resetOnboarding() {
    settings_->setOnboarded(false);
    emit firstRunChanged();
}

bool App::changeWorkspace(const QUrl &url) {
    if (exam_->active()) {
        setError(tr("Finish or leave the current examination before switching workspaces."));
        return false;
    }
    if (!workspace_->openWorkspace(url))
        return false;
    error_.clear();
    emit errorChanged();
    return true;
}

void App::refreshAll() {
    workspace_->refreshSummary();
    reloadAll();
}

void App::clearError() {
    error_.clear();
    workspace_->clearError();
    emit errorChanged();
}

void App::setError(const QString &error) {
    error_ = error;
    emit errorChanged();
}

void exposeApp(QQmlEngine *engine, App *app) {
    auto *context = engine->rootContext();
    context->setContextProperty(QStringLiteral("app"), app);
    context->setContextProperty(QStringLiteral("settings"), app->settings());
    context->setContextProperty(QStringLiteral("workspace"), app->workspace());
    context->setContextProperty(QStringLiteral("bank"), app->bank());
    context->setContextProperty(QStringLiteral("bankFilter"), app->bankFilter());
    context->setContextProperty(QStringLiteral("sets"), app->sets());
    context->setContextProperty(QStringLiteral("history"), app->history());
    context->setContextProperty(QStringLiteral("analytics"), app->analytics());
    context->setContextProperty(QStringLiteral("exam"), app->exam());
    context->setContextProperty(QStringLiteral("transfer"), app->transfer());
}
