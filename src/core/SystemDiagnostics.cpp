#include "SystemDiagnostics.h"
#include "VideoDecodeConfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
bool isFlatpakSandbox()
{
    return QFile::exists(QStringLiteral("/.flatpak-info"));
}

// Runs a short-lived diagnostic command via $PATH (or flatpak-spawn --host inside Flatpak).
bool runDiagnosticCommand(const QString &program,
                          const QStringList &args,
                          QString *stdoutOut,
                          bool *usedFlatpakHost = nullptr,
                          int timeoutMs = 1000)
{
    if (usedFlatpakHost) {
        *usedFlatpakHost = false;
    }

    QString execPath = QStandardPaths::findExecutable(program);
    QStringList finalArgs = args;

    if (execPath.isEmpty() && isFlatpakSandbox()) {
        const QString spawnPath = QStandardPaths::findExecutable(QStringLiteral("flatpak-spawn"));
        if (!spawnPath.isEmpty()) {
            execPath = spawnPath;
            finalArgs = QStringList{QStringLiteral("--host"), program} + args;
            if (usedFlatpakHost) {
                *usedFlatpakHost = true;
            }
        }
    }

    if (execPath.isEmpty()) {
        return false;
    }

    QProcess proc;
    proc.setProcessChannelMode(QProcess::MergedChannels);
#ifdef Q_OS_WIN
    proc.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
        args->flags |= CREATE_NO_WINDOW;
    });
#endif
    proc.start(execPath, finalArgs);
    if (!proc.waitForStarted(timeoutMs)) {
        return false;
    }
    if (!proc.waitForFinished(timeoutMs)) {
        proc.kill();
        proc.waitForFinished(200);
        return false;
    }

    if (stdoutOut) {
        *stdoutOut = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
    }
    return proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
}

QString readTextFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    return QString::fromUtf8(f.readAll());
}

QString detectHostDistro()
{
    // Inside Flatpak, /etc/os-release describes the Flatpak runtime; /run/host/os-release is the real host OS.
    QString content;
    if (isFlatpakSandbox()) {
        content = readTextFile(QStringLiteral("/run/host/os-release"));
    }
    if (content.isEmpty()) {
        content = readTextFile(QStringLiteral("/etc/os-release"));
    }
    const QString parsed = SystemDiagnostics::parseOsReleasePrettyName(content);
    if (!parsed.isEmpty()) {
        return parsed;
    }
    return QSysInfo::prettyProductName();
}

QString detectDesktopEnvironment()
{
#ifdef Q_OS_WIN
    return QStringLiteral("Windows Desktop (DWM)");
#endif
    const QString xdgDesktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").trimmed();
    const QString desktopSession = qEnvironmentVariable("DESKTOP_SESSION").trimmed();
    const QString combined = (!xdgDesktop.isEmpty() ? xdgDesktop : desktopSession);
    const QString lower = combined.toLower();

    QString out;
    if (lower.contains(QStringLiteral("kde")) || lower.contains(QStringLiteral("plasma"))) {
        if (runDiagnosticCommand(QStringLiteral("plasmashell"), {QStringLiteral("--version")}, &out)) {
            const QString formatted = SystemDiagnostics::parseDesktopVersion(QStringLiteral("KDE Plasma"), out);
            if (!formatted.isEmpty()) return formatted;
        }
        const QString kdeVer = qEnvironmentVariable("KDE_SESSION_VERSION").trimmed();
        return kdeVer.isEmpty() ? QStringLiteral("KDE Plasma") : QStringLiteral("KDE Plasma %1").arg(kdeVer);
    }

    if (lower.contains(QStringLiteral("gnome"))) {
        if (runDiagnosticCommand(QStringLiteral("gnome-shell"), {QStringLiteral("--version")}, &out)) {
            const QString formatted = SystemDiagnostics::parseDesktopVersion(QStringLiteral("GNOME"), out);
            if (!formatted.isEmpty()) return formatted;
        }
        return QStringLiteral("GNOME");
    }

    if (lower.contains(QStringLiteral("hyprland")) || !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")) {
        if (runDiagnosticCommand(QStringLiteral("hyprctl"), {QStringLiteral("version")}, &out)) {
            const QString formatted = SystemDiagnostics::parseDesktopVersion(QStringLiteral("Hyprland"), out);
            if (!formatted.isEmpty()) return formatted;
        }
        return QStringLiteral("Hyprland");
    }

    if (lower.contains(QStringLiteral("sway")) || !qEnvironmentVariableIsEmpty("SWAYSOCK")) {
        if (runDiagnosticCommand(QStringLiteral("sway"), {QStringLiteral("--version")}, &out)) {
            const QString formatted = SystemDiagnostics::parseDesktopVersion(QStringLiteral("Sway"), out);
            if (!formatted.isEmpty()) return formatted;
        }
        return QStringLiteral("Sway");
    }

    if (lower.contains(QStringLiteral("xfce"))) {
        if (runDiagnosticCommand(QStringLiteral("xfce4-session"), {QStringLiteral("--version")}, &out)) {
            const QString formatted = SystemDiagnostics::parseDesktopVersion(QStringLiteral("XFCE"), out);
            if (!formatted.isEmpty()) return formatted;
        }
        return QStringLiteral("XFCE");
    }

    if (lower.contains(QStringLiteral("cinnamon"))) {
        if (runDiagnosticCommand(QStringLiteral("cinnamon"), {QStringLiteral("--version")}, &out)) {
            const QString formatted = SystemDiagnostics::parseDesktopVersion(QStringLiteral("Cinnamon"), out);
            if (!formatted.isEmpty()) return formatted;
        }
        return QStringLiteral("Cinnamon");
    }

    if (lower.contains(QStringLiteral("cosmic"))) {
        return QStringLiteral("COSMIC");
    }

    if (lower.contains(QStringLiteral("mate"))) {
        return QStringLiteral("MATE");
    }

    if (lower.contains(QStringLiteral("lxqt"))) {
        return QStringLiteral("LXQt");
    }

    return combined.isEmpty() ? QStringLiteral("Unknown / Headless") : combined;
}

QString detectToolAvailability(const QString &toolName)
{
    if (QCoreApplication::instance()) {
#ifdef Q_OS_WIN
        const QString bundled = QCoreApplication::applicationDirPath() + QLatin1Char('/') + toolName + QStringLiteral(".exe");
#else
        const QString bundled = QCoreApplication::applicationDirPath() + QLatin1Char('/') + toolName;
#endif
        const QFileInfo fi(bundled);
        if (fi.exists() && fi.isExecutable()) {
            return QStringLiteral("Ready");
        }
    }
    if (!QStandardPaths::findExecutable(toolName).isEmpty()) {
        return QStringLiteral("Ready");
    }
    if (isFlatpakSandbox()) {
        QString out;
        if (runDiagnosticCommand(toolName, {QStringLiteral("--version")}, &out)) {
            return QStringLiteral("Ready (host)");
        }
    }
    return QStringLiteral("Missing");
}
} // namespace

QString SystemDiagnostics::parseOsReleasePrettyName(const QString &osReleaseContent)
{
    if (osReleaseContent.isEmpty()) {
        return QString();
    }

    QString prettyName;
    QString name;
    QString version;

    const QStringList lines = osReleaseContent.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.startsWith(QLatin1Char('#')) || !line.contains(QLatin1Char('='))) {
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        const QString key = line.left(eq).trimmed();
        QString val = line.mid(eq + 1).trimmed();
        if ((val.startsWith(QLatin1Char('"')) && val.endsWith(QLatin1Char('"'))) ||
            (val.startsWith(QLatin1Char('\'')) && val.endsWith(QLatin1Char('\'')))) {
            if (val.size() >= 2) {
                val = val.mid(1, val.size() - 2);
            }
        }
        if (key == QLatin1String("PRETTY_NAME")) {
            prettyName = val;
        } else if (key == QLatin1String("NAME")) {
            name = val;
        } else if (key == QLatin1String("VERSION")) {
            version = val;
        }
    }

    if (!prettyName.isEmpty()) {
        return prettyName;
    }
    if (!name.isEmpty()) {
        return version.isEmpty() ? name : QStringLiteral("%1 %2").arg(name, version);
    }
    return QString();
}

QString SystemDiagnostics::detectPackageFormat(bool hasFlatpakInfo,
                                               const QString &snapEnv,
                                               const QString &appImageEnv,
                                               const QString &appDirPath)
{
    if (hasFlatpakInfo) {
        return QStringLiteral("Flatpak");
    }
    if (!snapEnv.trimmed().isEmpty()) {
        return QStringLiteral("Snap");
    }
    if (!appImageEnv.trimmed().isEmpty()) {
        return QStringLiteral("AppImage");
    }
    if (appDirPath.startsWith(QStringLiteral("/nix/store/"))) {
        return QStringLiteral("Nix");
    }
#ifdef Q_OS_WIN
    return QStringLiteral("Windows");
#else
    return QStringLiteral("Native");
#endif
}

QString SystemDiagnostics::formatDisplayServer(const QString &xdgSessionType,
                                               const QString &waylandDisplay,
                                               const QString &x11Display,
                                               const QString &qtPlatformName)
{
    const QString qpa = qtPlatformName.trimmed();
    const QString session = xdgSessionType.trimmed().toLower();
    const bool hasWayland = (session == QLatin1String("wayland")) || !waylandDisplay.trimmed().isEmpty();
    const bool hasX11 = (session == QLatin1String("x11")) || !x11Display.trimmed().isEmpty();

    if (qpa == QLatin1String("offscreen") || qpa == QLatin1String("minimal")) {
        return QStringLiteral("Offscreen / Headless (Qt QPA: %1)").arg(qpa);
    }

    if (hasWayland) {
        if (qpa.startsWith(QLatin1String("xcb"), Qt::CaseInsensitive)) {
            return QStringLiteral("XWayland (Qt QPA: %1)").arg(qpa);
        }
        return qpa.isEmpty()
            ? QStringLiteral("Wayland")
            : QStringLiteral("Wayland (Qt QPA: %1)").arg(qpa);
    }

    if (hasX11) {
        return qpa.isEmpty()
            ? QStringLiteral("X11")
            : QStringLiteral("X11 (Qt QPA: %1)").arg(qpa);
    }

    if (qpa.compare(QLatin1String("windows"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Windows (Qt QPA: %1)").arg(qpa);
    }

    if (!qpa.isEmpty()) {
        return QStringLiteral("Unknown (Qt QPA: %1)").arg(qpa);
    }
    return QStringLiteral("Headless / Unknown");
}

QString SystemDiagnostics::parsePactlServerName(const QString &pactlInfoOutput)
{
    if (pactlInfoOutput.isEmpty()) {
        return QString();
    }

    QString serverName;
    QString serverVersion;

    const QStringList lines = pactlInfoOutput.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.startsWith(QStringLiteral("Server Name:"), Qt::CaseInsensitive)) {
            serverName = line.mid(12).trimmed();
        } else if (line.startsWith(QStringLiteral("Server Version:"), Qt::CaseInsensitive)) {
            serverVersion = line.mid(15).trimmed();
        }
    }

    if (serverName.isEmpty()) {
        return QString();
    }
    if (!serverVersion.isEmpty() && !serverName.contains(serverVersion, Qt::CaseInsensitive)) {
        // PipeWire already embeds its version in Server Name (e.g. "PulseAudio (on PipeWire 1.4.2)")
        if (!serverName.contains(QStringLiteral("PipeWire"), Qt::CaseInsensitive)) {
            return QStringLiteral("%1 %2").arg(serverName, serverVersion);
        }
    }
    return serverName;
}

QString SystemDiagnostics::parseDesktopVersion(const QString &desktopHint,
                                               const QString &versionCommandOutput)
{
    if (versionCommandOutput.trimmed().isEmpty()) {
        return desktopHint;
    }

    // Match semantic version like 6.3.4, 48.1, 0.49.0, 4.20
    static const QRegularExpression verRe(QStringLiteral(R"(\b(\d+\.\d+(?:\.\d+)?(?:-[A-Za-z0-9.]+)?)\b)"));
    const QRegularExpressionMatch match = verRe.match(versionCommandOutput);
    if (match.hasMatch()) {
        return QStringLiteral("%1 %2").arg(desktopHint, match.captured(1));
    }
    return desktopHint;
}

QString SystemDiagnostics::sanitizePathForDiagnostics(const QString &filePath,
                                                      const QString &homePath)
{
    const QString trimmed = filePath.trimmed();
    if (trimmed.isEmpty()) {
        return QString();
    }

    QString cleanHome = QDir::cleanPath(homePath.trimmed());
    const QString cleanFile = QDir::cleanPath(trimmed);
    if (!cleanHome.isEmpty() && cleanHome != QStringLiteral("/")) {
        if (cleanFile == cleanHome) {
            return QStringLiteral("~");
        }
        if (cleanFile.startsWith(cleanHome + QLatin1Char('/'))) {
            return QStringLiteral("~") + cleanFile.mid(cleanHome.size());
        }
    }
    return cleanFile;
}

QVariantMap SystemDiagnostics::collect(bool forceRefresh)
{
    static bool s_cached = false;
    static QVariantMap s_cache;

    if (!s_cached || forceRefresh) {
        QVariantMap info;

        info.insert(QStringLiteral("distro"), detectHostDistro());
        info.insert(QStringLiteral("kernel"), QSysInfo::kernelVersion());
        info.insert(QStringLiteral("arch"), QSysInfo::currentCpuArchitecture());
        info.insert(QStringLiteral("packageFormat"),
                    detectPackageFormat(isFlatpakSandbox(),
                                        qEnvironmentVariable("SNAP"),
                                        qEnvironmentVariable("APPIMAGE"),
                                        QCoreApplication::applicationDirPath()));
        info.insert(QStringLiteral("desktopEnvironment"), detectDesktopEnvironment());
        info.insert(QStringLiteral("displayServer"),
                    formatDisplayServer(qEnvironmentVariable("XDG_SESSION_TYPE"),
                                        qEnvironmentVariable("WAYLAND_DISPLAY"),
                                        qEnvironmentVariable("DISPLAY"),
                                        QGuiApplication::platformName()));
        info.insert(QStringLiteral("qtRuntimeVersion"), QString::fromLatin1(qVersion()));
        info.insert(QStringLiteral("qtBuildVersion"), QStringLiteral(QT_VERSION_STR));

#ifdef Q_OS_WIN
        info.insert(QStringLiteral("audioServer"), QStringLiteral("Windows WASAPI"));
        info.insert(QStringLiteral("pactlStatus"), QStringLiteral("N/A (Windows)"));
#else
        // Probe pactl & audio server
        QString pactlOut;
        bool usedHostSpawn = false;
        if (runDiagnosticCommand(QStringLiteral("pactl"), {QStringLiteral("info")}, &pactlOut, &usedHostSpawn)) {
            const QString srv = parsePactlServerName(pactlOut);
            info.insert(QStringLiteral("audioServer"), srv.isEmpty() ? QStringLiteral("PulseAudio / PipeWire (Active)") : srv);
            info.insert(QStringLiteral("pactlStatus"), usedHostSpawn ? QStringLiteral("Ready (host)") : QStringLiteral("Ready"));
        } else {
            const QString pactlAvail = detectToolAvailability(QStringLiteral("pactl"));
            info.insert(QStringLiteral("audioServer"), QStringLiteral("Unavailable"));
            info.insert(QStringLiteral("pactlStatus"), pactlAvail);
        }
#endif

        info.insert(QStringLiteral("ffmpegStatus"), detectToolAvailability(QStringLiteral("ffmpeg")));

        const VideoDecodeStartupState vdState = VideoDecodeConfig::startupState();
        if (vdState.probe.probed) {
            info.insert(QStringLiteral("videoDecoder"),
                        QStringLiteral("%1 (%2)").arg(vdState.statusLabel, vdState.detailSummary));
        } else {
            const VideoDecodeProbeResult probe = VideoDecodeConfig::probeHostHardwareDecode();
            info.insert(QStringLiteral("videoDecoder"), probe.reason);
        }

        s_cache = info;
        s_cached = true;
    }

    return s_cache;
}
