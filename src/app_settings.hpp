#pragma once

#include <QObject>
#include <QSettings>

// User preferences owned by Desktop and persisted with QSettings. Motion's
// Theme stays a pure token singleton; this class maps stored preferences and
// the system colour scheme onto it.
class AppSettings : public QObject {
    Q_OBJECT
    Q_PROPERTY(int themeMode READ themeMode WRITE setThemeMode NOTIFY changed)
    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY changed)
    Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY changed)
    Q_PROPERTY(bool onboarded READ onboarded WRITE setOnboarded NOTIFY changed)
    Q_PROPERTY(QString workspacePath READ workspacePath WRITE setWorkspacePath NOTIFY changed)
    Q_PROPERTY(QString suggestedWorkspace READ suggestedWorkspace CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
public:
    explicit AppSettings(QObject *parent = nullptr);

    int themeMode() const { return themeMode_; }
    bool dark() const;
    bool reducedMotion() const { return reducedMotion_; }
    bool onboarded() const { return onboarded_; }
    QString workspacePath() const { return workspacePath_; }
    QString suggestedWorkspace() const;
    QString version() const;

    void setThemeMode(int mode);
    void setDark(bool dark);
    void setReducedMotion(bool reduced);
    void setOnboarded(bool onboarded);
    void setWorkspacePath(const QString &path);
    Q_INVOKABLE void resetOnboarding();

signals:
    void changed();

private:
    void store();

    QSettings settings_;
    int themeMode_ = 0;
    bool reducedMotion_ = false;
    bool onboarded_ = false;
    QString workspacePath_;
};
