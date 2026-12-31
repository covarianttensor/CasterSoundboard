#ifndef TESTSETTINGSISOLATION_H
#define TESTSETTINGSISOLATION_H

#include <QSettings>
#include <QStandardPaths>
#include <QString>

/**
 * @brief Redirects QSettings away from the user's real Registry (Windows) or config dir (Linux).
 */
inline void isolateTestSettings(const QString &dirPath)
{
    QStandardPaths::setTestModeEnabled(true);
#ifdef Q_OS_WIN
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dirPath);
#else
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dirPath);
#endif
}

#endif // TESTSETTINGSISOLATION_H
