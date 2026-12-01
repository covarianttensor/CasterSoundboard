#ifndef SYSTEMDIAGNOSTICS_H
#define SYSTEMDIAGNOSTICS_H

#include <QString>
#include <QVariantMap>

/**
 * @brief Collects safe, privacy-conscious platform and runtime diagnostics for bug reports.
 *
 * Detects host Linux distribution (including inside Flatpak via /run/host/os-release),
 * desktop environment and version, display server & Qt QPA backend, packaging format
 * (Flatpak/Snap/AppImage/Nix/Native), runtime/build Qt versions, PipeWire/PulseAudio server
 * version via pactl, and external tool availability (pactl, ffmpeg).
 */
class SystemDiagnostics
{
public:
    /**
     * @brief Collects system & runtime diagnostics as a QVariantMap suitable for QML.
     * Static environment fields (distro, DE, package format) are cached across calls unless
     * forceRefresh is true.
     */
    static QVariantMap collect(bool forceRefresh = false);

    // --- Pure static helpers (directly unit-testable) ---

    static QString parseOsReleasePrettyName(const QString &osReleaseContent);

    static QString detectPackageFormat(bool hasFlatpakInfo,
                                       const QString &snapEnv,
                                       const QString &appImageEnv,
                                       const QString &appDirPath);

    static QString formatDisplayServer(const QString &xdgSessionType,
                                       const QString &waylandDisplay,
                                       const QString &x11Display,
                                       const QString &qtPlatformName);

    static QString parsePactlServerName(const QString &pactlInfoOutput);

    static QString parseDesktopVersion(const QString &desktopHint,
                                       const QString &versionCommandOutput);

    static QString sanitizePathForDiagnostics(const QString &filePath,
                                              const QString &homePath);
};

#endif // SYSTEMDIAGNOSTICS_H
