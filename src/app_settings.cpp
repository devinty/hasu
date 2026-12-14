#include "app_settings.hpp"

#include <QGuiApplication>
#include <QStandardPaths>
#include <QStyleHints>

#ifndef HASU_DESKTOP_VERSION
#define HASU_DESKTOP_VERSION "0.1.0"
#endif

AppSettings::AppSettings(QObject *parent) : QObject(parent) {
    themeMode_ = settings_.value(QStringLiteral("preferences/themeMode"), 0).toInt();
    if (themeMode_ < 0 || themeMode_ > 2)
        themeMode_ = 0;
    reducedMotion_ = settings_.value(QStringLiteral("preferences/reducedMotion"), false).toBool();
    onboarded_ = settings_.value(QStringLiteral("preferences/onboarded"), false).toBool();
    workspacePath_ = settings_.value(QStringLiteral("workspaceDirectory")).toString();
    if (auto *hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, [this] {
            if (themeMode_ == 0)
                emit changed();
        });
    }
}

bool AppSettings::dark() const {
    if (themeMode_ == 1)
        return false;
    if (themeMode_ == 2)
        return true;
    const auto scheme = QGuiApplication::styleHints()
                            ? QGuiApplication::styleHints()->colorScheme()
                            : Qt::ColorScheme::Unknown;
    return scheme == Qt::ColorScheme::Dark || scheme == Qt::ColorScheme::Unknown;
}

QString AppSettings::suggestedWorkspace() const {
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
}

QString AppSettings::version() const { return QStringLiteral(HASU_DESKTOP_VERSION); }

void AppSettings::setThemeMode(int mode) {
    if (mode < 0 || mode > 2 || mode == themeMode_)
        return;
    themeMode_ = mode;
    store();
    emit changed();
}

void AppSettings::setDark(bool dark) { setThemeMode(dark ? 2 : 1); }

void AppSettings::setReducedMotion(bool reduced) {
    if (reduced == reducedMotion_)
        return;
    reducedMotion_ = reduced;
    store();
    emit changed();
}

void AppSettings::setOnboarded(bool onboarded) {
    if (onboarded == onboarded_)
        return;
    onboarded_ = onboarded;
    store();
    emit changed();
}

void AppSettings::setWorkspacePath(const QString &path) {
    if (path == workspacePath_)
        return;
    workspacePath_ = path;
    store();
    emit changed();
}

void AppSettings::resetOnboarding() { setOnboarded(false); }

void AppSettings::store() {
    settings_.setValue(QStringLiteral("preferences/themeMode"), themeMode_);
    settings_.setValue(QStringLiteral("preferences/reducedMotion"), reducedMotion_);
    settings_.setValue(QStringLiteral("preferences/onboarded"), onboarded_);
    settings_.setValue(QStringLiteral("workspaceDirectory"), workspacePath_);
    settings_.sync();
}
