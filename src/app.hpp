#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

#include "update_service.hpp"

class AppSettings;
class Analytics;
class BankFilter;
class Exam;
class DueReviews;
class HistoryModel;
class LearningBreakdown;
class KernelWorker;
class QuestionBank;
class QJSEngine;
class QQmlEngine;
class StudySets;
class StudyCollections;
class Transfer;
class Workspace;

// Composition root for Desktop. Owns the worker, workspace and presentation
// models, and coordinates refreshes after imports, examinations and workspace
// switches. Kernel remains the only authority for study behaviour.
class App : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool firstRun READ firstRun NOTIFY firstRunChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString suggestedWorkspace READ suggestedWorkspace CONSTANT)
Q_PROPERTY(QObject *updateService READ updateService NOTIFY updateServiceChanged)
public:
    App(AppSettings *settings, const QString &initialWorkspace, bool forceOnboarded,
        QObject *parent = nullptr);
    ~App() override;

    bool firstRun() const;
    bool ready() const;
    QString error() const;
    QString version() const;
    QString suggestedWorkspace() const;

    QObject *updateService() const { return updateService_; }
    Q_SIGNAL void updateServiceChanged();
    AppSettings *settings() const { return settings_; }
    Workspace *workspace() const { return workspace_; }
    QuestionBank *bank() const { return bank_; }
    BankFilter *bankFilter() const { return filter_; }
    StudySets *sets() const { return sets_; }
    StudyCollections *collections() const { return collections_; }
    HistoryModel *history() const { return history_; }
    LearningBreakdown *breakdown() const { return breakdown_; }
    DueReviews *dueReviews() const { return dueReviews_; }
    Analytics *analytics() const { return analytics_; }
    Exam *exam() const { return exam_; }
    Transfer *transfer() const { return transfer_; }

    Q_INVOKABLE void completeOnboarding();
    Q_INVOKABLE void resetOnboarding();
    Q_INVOKABLE bool changeWorkspace(const QUrl &url);
    Q_INVOKABLE void refreshAll();
    Q_INVOKABLE void clearError();

signals:
    void firstRunChanged();
    void readyChanged();
    void errorChanged();

private:
    void reloadAll();
    void setError(const QString &error);

    AppSettings *settings_;
    KernelWorker *worker_;
    Workspace *workspace_;
    QuestionBank *bank_;
    BankFilter *filter_;
    StudySets *sets_;
    StudyCollections *collections_;
    HistoryModel *history_;
    LearningBreakdown *breakdown_;
    DueReviews *dueReviews_;
    Analytics *analytics_;
    Exam *exam_;
    Transfer *transfer_;
    UpdateService *updateService_;
    QString error_;
};

// Registers the controllers as QML context properties. Shared by the
// application and the rendered integration tests.
void exposeApp(QQmlEngine *engine, App *app);
