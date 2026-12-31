#include "LogManager.h"
#include "SystemDiagnostics.h"

#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMetaObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>

#include <atomic>
#include <cstdio>

namespace {
std::atomic<LogManager *> g_activeLogManager{nullptr};
thread_local bool t_inMessageHandler = false;

constexpr int kRepeatWindowSeconds = 30;
constexpr qint64 kClipboardMaxBytes = 128 * 1024;
constexpr qint64 kExportMaxBytes = 512 * 1024;

struct ParsedLogFile {
    QString fileName;
    QString absolutePath;
    QDate date;
    int part{0};
};

bool parseLogFileName(const QString &fileName, QDate &outDate, int &outPart)
{
    static const QRegularExpression re(
        QStringLiteral("^caster-(\\d{4}-\\d{2}-\\d{2})(?:\\.(\\d+))?\\.log$"));
    const QRegularExpressionMatch match = re.match(fileName);
    if (!match.hasMatch())
        return false;

    const QDate parsedDate = QDate::fromString(match.captured(1), QStringLiteral("yyyy-MM-dd"));
    if (!parsedDate.isValid())
        return false;

    outDate = parsedDate;
    outPart = match.captured(2).isEmpty() ? 0 : match.captured(2).toInt();
    return true;
}

QString extractCategory(const QMessageLogContext &context, const QString &message)
{
    if (context.category && context.category[0] != '\0') {
        const QString cat = QString::fromUtf8(context.category);
        if (cat != QStringLiteral("default"))
            return cat;
    }

    if (message.startsWith(QLatin1Char('['))) {
        const int closeIdx = message.indexOf(QLatin1Char(']'));
        if (closeIdx > 1 && closeIdx <= 32) {
            return message.mid(1, closeIdx - 1).toLower();
        }
    }

    return QStringLiteral("app");
}
} // namespace

LogManager *LogManager::instance()
{
    static LogManager s_instance;
    return &s_instance;
}

LogManager::LogManager(QObject *parent)
    : QObject(parent)
{
}

LogManager::~LogManager()
{
    shutdown();
}

void LogManager::initialize(const QString &overrideLogDir, bool installQtHandler)
{
    bool dirChanged = false;
    bool currentChanged = false;
    bool verboseChanged = false;
    bool listChanged = false;

    {
        QMutexLocker locker(&m_mutex);

        const QString newLogDir = overrideLogDir.isEmpty()
            ? QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
                  .filePath(QStringLiteral("CasterSoundboard/logs"))
            : QDir::cleanPath(overrideLogDir);

        if (m_logDir != newLogDir) {
            m_logDir = newLogDir;
            dirChanged = true;
        }

        if (!m_persistenceSuspended) {
            QSettings settings(QStringLiteral("CasterSoundboard"), QStringLiteral("CasterSoundboard"));
            const bool savedVerbose = settings.value(QStringLiteral("logging/verbose"), false).toBool();
            if (m_verboseLogging != savedVerbose) {
                m_verboseLogging = savedVerbose;
                verboseChanged = true;
            }
        }

        if (!m_logDir.isEmpty()) {
            QDir().mkpath(m_logDir);
            const QDate today = QDate::currentDate();
            const QString prevPath = m_currentFilePath;
            openFileForDateLocked(today, false);
            pruneOldLogsLocked(today);
            currentChanged = (prevPath != m_currentFilePath);
            listChanged = true;
        }

        m_initialized = true;

        if (installQtHandler && !m_installedHandler) {
            g_activeLogManager.store(this, std::memory_order_release);
            m_previousHandler = qInstallMessageHandler(&LogManager::qtMessageHandler);
            m_installedHandler = true;
        }
    }

    applyFilterRules();

    if (verboseChanged) {
        emit verboseLoggingChanged();
    }
    notifyFileStateChanged(dirChanged, currentChanged, listChanged);
}

void LogManager::shutdown()
{
    QtMessageHandler prevHandler = nullptr;
    bool restoreHandler = false;

    {
        QMutexLocker locker(&m_mutex);
        if (m_file.isOpen()) {
            flushPendingRepeatLocked(QDateTime::currentDateTime());
            m_file.flush();
            m_file.close();
        }
        m_hasLastEntry = false;
        m_repeatCount = 0;

        if (m_installedHandler) {
            restoreHandler = true;
            prevHandler = m_previousHandler;
            m_previousHandler = nullptr;
            m_installedHandler = false;
            LogManager *expected = this;
            g_activeLogManager.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
        }
        m_initialized = false;
    }

    if (restoreHandler) {
        qInstallMessageHandler(prevHandler);
    }
}

QString LogManager::logDirectory() const
{
    QMutexLocker locker(&m_mutex);
    return m_logDir;
}

QString LogManager::currentLogFilePath() const
{
    QMutexLocker locker(&m_mutex);
    return m_currentFilePath;
}

QStringList LogManager::availableLogFiles() const
{
    QMutexLocker locker(&m_mutex);
    if (m_logDir.isEmpty())
        return QStringList();

    QDir dir(m_logDir);
    const QStringList entries = dir.entryList(QStringList{QStringLiteral("caster-*.log")},
                                              QDir::Files | QDir::Readable);
    QList<ParsedLogFile> parsed;
    for (const QString &name : entries) {
        QDate d;
        int part = 0;
        if (parseLogFileName(name, d, part)) {
            parsed.append({name, dir.absoluteFilePath(name), d, part});
        }
    }

    std::sort(parsed.begin(), parsed.end(), [](const ParsedLogFile &a, const ParsedLogFile &b) {
        if (a.date != b.date) return a.date > b.date;
        if (a.part != b.part) return a.part > b.part;
        return a.fileName > b.fileName;
    });

    QStringList result;
    result.reserve(parsed.size());
    for (const auto &item : parsed) {
        result.append(item.absolutePath);
    }
    return result;
}

bool LogManager::verboseLogging() const
{
    QMutexLocker locker(&m_mutex);
    return m_verboseLogging;
}

void LogManager::setVerboseLogging(bool enabled)
{
    bool changed = false;
    bool persist = false;
    {
        QMutexLocker locker(&m_mutex);
        if (m_verboseLogging != enabled) {
            m_verboseLogging = enabled;
            changed = true;
            persist = !m_persistenceSuspended;
        }
    }

    if (!changed)
        return;

    if (persist) {
        QSettings settings(QStringLiteral("CasterSoundboard"), QStringLiteral("CasterSoundboard"));
        settings.setValue(QStringLiteral("logging/verbose"), enabled);
    }

    applyFilterRules();
    emit verboseLoggingChanged();
    appendEntry(QtInfoMsg,
                QStringLiteral("logging"),
                enabled ? QStringLiteral("Verbose diagnostic logging enabled (restart recommended for full startup graphics trace).")
                        : QStringLiteral("Verbose diagnostic logging disabled."));
}

void LogManager::setCliVerboseOverride(bool enabled)
{
    {
        QMutexLocker locker(&m_mutex);
        m_cliVerboseOverride = enabled;
    }
    applyFilterRules();
}

QString LogManager::verboseFilterRules()
{
    return QStringLiteral(
        "qt.qpa.plugin=true\n"
        "qt.qpa.gl=true\n"
        "qt.qpa.screen=true\n"
        "qt.qpa.wayland=true\n"
        "qt.qpa.wayland.backingstore.debug=false\n"
        "qt.qpa.wayland.input.debug=false\n"
        "qt.qpa.input.*.debug=false\n"
        "qt.rhi.general=true\n"
        "qt.scenegraph.general=true\n"
        "qt.scenegraph.renderloop.debug=false\n"
        "qt.scenegraph.time.*.debug=false\n"
        "qt.scenegraph.text.debug=false\n"
        "qt.multimedia.plugin=true\n"
        "qt.multimedia.ffmpeg.debug=false");
}

void LogManager::applyFilterRules() const
{
    bool enableVerbose = false;
    {
        QMutexLocker locker(&m_mutex);
        enableVerbose = m_verboseLogging || m_cliVerboseOverride;
    }

    if (enableVerbose) {
        QLoggingCategory::setFilterRules(verboseFilterRules());
    } else {
        QLoggingCategory::setFilterRules(QString());
    }
}

void LogManager::writeSessionHeader(const QString &appVersion,
                                    const QVariantMap &diagnostics,
                                    const QStringList &cliArgs)
{
    const QString home = QDir::homePath();
    QStringList sanitizedArgs;
    sanitizedArgs.reserve(cliArgs.size());
    for (const QString &arg : cliArgs) {
        sanitizedArgs.append(sanitizeMessage(arg, home));
    }

    const bool verboseActive = [this]() {
        QMutexLocker locker(&m_mutex);
        return m_verboseLogging || m_cliVerboseOverride;
    }();

    const QString pkgFmt = diagnostics.value(QStringLiteral("packageFormat"), QStringLiteral("Native")).toString();
    const QString distro = diagnostics.value(QStringLiteral("distro"), QStringLiteral("Linux")).toString();
    const QString kernel = diagnostics.value(QStringLiteral("kernel"), QStringLiteral("Unknown")).toString();
    const QString arch = diagnostics.value(QStringLiteral("arch"), QStringLiteral("Unknown")).toString();
    const QString de = diagnostics.value(QStringLiteral("desktopEnvironment"), QStringLiteral("Unknown")).toString();
    const QString display = diagnostics.value(QStringLiteral("displayServer"), QStringLiteral("Unknown")).toString();
    const QString qtRt = diagnostics.value(QStringLiteral("qtRuntimeVersion"), QStringLiteral("Unknown")).toString();
    const QString qtBuild = diagnostics.value(QStringLiteral("qtBuildVersion"), QStringLiteral("Unknown")).toString();
    const QString audioSrv = diagnostics.value(QStringLiteral("audioServer"), QStringLiteral("Unknown")).toString();
    const QString pactlSt = diagnostics.value(QStringLiteral("pactlStatus"), QStringLiteral("Unknown")).toString();
    const QString ffmpegSt = diagnostics.value(QStringLiteral("ffmpegStatus"), QStringLiteral("Unknown")).toString();

    const QDateTime now = QDateTime::currentDateTime();
    appendEntry(QtInfoMsg, QStringLiteral("session"), QStringLiteral("=== Caster Soundboard session started ==="), now);
    appendEntry(QtInfoMsg, QStringLiteral("session"),
                QStringLiteral("Version: %1 (%2) | Qt: %3 (built with %4)")
                    .arg(appVersion, pkgFmt, qtRt, qtBuild), now);
    appendEntry(QtInfoMsg, QStringLiteral("session"),
                QStringLiteral("OS: %1 | Kernel: %2 (%3) | DE: %4 | Display: %5")
                    .arg(distro, kernel, arch, de, display), now);
    appendEntry(QtInfoMsg, QStringLiteral("session"),
                QStringLiteral("Audio: %1 | pactl: %2 | FFmpeg: %3")
                    .arg(audioSrv, pactlSt, ffmpegSt), now);
    const QString videoDecoder = diagnostics.value(QStringLiteral("videoDecoder")).toString().trimmed();
    if (!videoDecoder.isEmpty()) {
        appendEntry(QtInfoMsg, QStringLiteral("session"),
                    QStringLiteral("Video: %1").arg(videoDecoder), now);
    }
    appendEntry(QtInfoMsg, QStringLiteral("session"),
                QStringLiteral("Logging: verbose=%1 | dir=%2")
                    .arg(verboseActive ? QStringLiteral("on") : QStringLiteral("off"),
                         sanitizedLogDirectory()), now);
    if (!sanitizedArgs.isEmpty()) {
        appendEntry(QtInfoMsg, QStringLiteral("session"),
                    QStringLiteral("Args: %1").arg(sanitizedArgs.join(QLatin1Char(' '))), now);
    }
}

void LogManager::appendEntry(QtMsgType type,
                             const QString &category,
                             const QString &message,
                             const QDateTime &timestamp)
{
    bool currentChanged = false;
    bool listChanged = false;

    const QDateTime ts = timestamp.isValid() ? timestamp : QDateTime::currentDateTime();
    const QString cleanCategory = category.isEmpty() ? QStringLiteral("app") : category;
    const QString cleanMsg = sanitizeMessage(message, QDir::homePath());

    {
        QMutexLocker locker(&m_mutex);
        if (m_logDir.isEmpty())
            return;

        if (!m_file.isOpen() || ts.date() != m_currentDate) {
            const QString prevPath = m_currentFilePath;
            if (m_file.isOpen()) {
                flushPendingRepeatLocked(ts);
                m_file.flush();
                m_file.close();
            }
            m_hasLastEntry = false;
            m_repeatCount = 0;

            openFileForDateLocked(ts.date(), false);
            pruneOldLogsLocked(ts.date());
            currentChanged = (prevPath != m_currentFilePath);
            listChanged = true;
        }

        if (!m_file.isOpen())
            return;

        // Collapse rapid-fire identical non-critical messages inside a 30s window
        const bool collapsible = (type != QtCriticalMsg && type != QtFatalMsg);
        if (collapsible && m_hasLastEntry
            && m_lastType == type
            && m_lastCategory == cleanCategory
            && m_lastMessage == cleanMsg
            && m_lastRepeatFlushTimestamp.isValid()
            && m_lastRepeatFlushTimestamp.secsTo(ts) < kRepeatWindowSeconds) {
            ++m_repeatCount;
            m_lastTimestamp = ts;
            return;
        }

        flushPendingRepeatLocked(ts);

        const QString formatted = formatLine(ts, type, cleanCategory, cleanMsg);
        const qint64 lineBytes = formatted.toUtf8().size() + 1;
        if (m_file.size() > 0 && (m_file.size() + lineBytes > m_maxFileSizeBytes || m_file.size() >= m_maxFileSizeBytes)) {
            const QString prevPath = m_currentFilePath;
            m_file.flush();
            m_file.close();
            openFileForDateLocked(ts.date(), true);
            pruneOldLogsLocked(ts.date());
            currentChanged = currentChanged || (prevPath != m_currentFilePath);
            listChanged = true;
        }

        writeRawLineLocked(formatted);

        m_hasLastEntry = collapsible;
        m_lastType = type;
        m_lastCategory = cleanCategory;
        m_lastMessage = cleanMsg;
        m_lastTimestamp = ts;
        m_lastRepeatFlushTimestamp = ts;
        m_repeatCount = 0;
    }

    if (currentChanged || listChanged) {
        notifyFileStateChanged(false, currentChanged, listChanged);
    }
}

void LogManager::appendEntryForTesting(QtMsgType type,
                                       const QString &category,
                                       const QString &message,
                                       const QDateTime &timestamp)
{
    appendEntry(type, category, message, timestamp);
}

QString LogManager::readRecentLog(int maxLines)
{
    return readRecentLogInternal(maxLines, kClipboardMaxBytes);
}

QString LogManager::readRecentLogInternal(int maxLines, qint64 maxBytes)
{
    QString path;
    {
        QMutexLocker locker(&m_mutex);
        if (m_file.isOpen()) {
            flushPendingRepeatLocked(QDateTime::currentDateTime());
            m_file.flush();
        }
        path = m_currentFilePath;
    }

    if (path.isEmpty())
        return QString();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();

    QByteArray content;
    if (file.size() > maxBytes * 2) {
        file.seek(file.size() - maxBytes * 2);
        content = file.readAll();
        const int firstNewline = content.indexOf('\n');
        if (firstNewline >= 0) {
            content = content.mid(firstNewline + 1);
        }
    } else {
        content = file.readAll();
    }
    file.close();

    QString text = QString::fromUtf8(content);
    while (text.endsWith(QLatin1Char('\n'))) {
        text.chop(1);
    }
    if (text.isEmpty())
        return QString();

    QStringList lines = text.split(QLatin1Char('\n'));
    if (maxLines > 0 && lines.size() > maxLines) {
        lines = lines.mid(lines.size() - maxLines);
    }

    QString result = lines.join(QLatin1Char('\n'));
    while (result.toUtf8().size() > maxBytes && lines.size() > 1) {
        lines.removeFirst();
        result = lines.join(QLatin1Char('\n'));
    }
    return result;
}

QString LogManager::resolveExportLogPath(const QString &pathOrUrl) const
{
    QString path = normalizeLocalFilePath(pathOrUrl);
    if (path.isEmpty())
        return QString();

    const bool isPortalPath = (path.startsWith(QStringLiteral("/run/user/")) && path.contains(QStringLiteral("/doc/")))
        || (QFileInfo::exists(QStringLiteral("/.flatpak-info")) && path.contains(QStringLiteral("/doc/")));
    if (!isPortalPath
        && !path.endsWith(QStringLiteral(".log"), Qt::CaseInsensitive)
        && !path.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".log");
    }
    return path;
}

bool LogManager::exportDiagnosticLog(const QString &filePath, const QString &diagnosticHeader)
{
    const QString targetPath = resolveExportLogPath(filePath);
    if (targetPath.isEmpty())
        return false;

    const QString recentLog = readRecentLogInternal(1000, kExportMaxBytes);

    QFile out(targetPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        appendEntry(QtWarningMsg,
                    QStringLiteral("logging"),
                    QStringLiteral("Failed to export diagnostic log (%1): %2")
                        .arg(SystemDiagnostics::sanitizePathForDiagnostics(targetPath, QDir::homePath()),
                             out.errorString()));
        return false;
    }

    QByteArray payload;
    if (!diagnosticHeader.trimmed().isEmpty()) {
        payload.append(diagnosticHeader.trimmed().toUtf8());
        payload.append("\n\n");
    }
    payload.append("### Recent Application Log\n");
    payload.append(recentLog.toUtf8());
    payload.append('\n');

    const qint64 written = out.write(payload);
    out.flush();
    out.close();

    if (written != payload.size()) {
        appendEntry(QtWarningMsg,
                    QStringLiteral("logging"),
                    QStringLiteral("Incomplete write exporting diagnostic log (%1)")
                        .arg(SystemDiagnostics::sanitizePathForDiagnostics(targetPath, QDir::homePath())));
        return false;
    }

    appendEntry(QtInfoMsg,
                QStringLiteral("logging"),
                QStringLiteral("Exported diagnostic log to %1")
                    .arg(SystemDiagnostics::sanitizePathForDiagnostics(targetPath, QDir::homePath())));
    return true;
}

QString LogManager::sanitizedLogDirectory() const
{
    QMutexLocker locker(&m_mutex);
    return SystemDiagnostics::sanitizePathForDiagnostics(m_logDir, QDir::homePath());
}

QString LogManager::sanitizedCurrentLogFilePath() const
{
    QMutexLocker locker(&m_mutex);
    return SystemDiagnostics::sanitizePathForDiagnostics(m_currentFilePath, QDir::homePath());
}

QString LogManager::logDirectoryUrl() const
{
    QMutexLocker locker(&m_mutex);
    if (m_logDir.isEmpty())
        return QString();
    return QUrl::fromLocalFile(m_logDir).toString();
}

void LogManager::flush()
{
    QMutexLocker locker(&m_mutex);
    if (m_file.isOpen()) {
        flushPendingRepeatLocked(QDateTime::currentDateTime());
        m_file.flush();
    }
}

void LogManager::setMaxFileSizeBytesForTesting(qint64 bytes)
{
    QMutexLocker locker(&m_mutex);
    m_maxFileSizeBytes = qMax<qint64>(128, bytes);
}

void LogManager::setMaxRetentionDaysForTesting(int days)
{
    QMutexLocker locker(&m_mutex);
    m_maxRetentionDays = qMax(0, days);
}

void LogManager::setMaxLogFilesForTesting(int maxFiles)
{
    QMutexLocker locker(&m_mutex);
    m_maxLogFiles = qMax(1, maxFiles);
}

void LogManager::setPersistenceSuspended(bool suspended)
{
    QMutexLocker locker(&m_mutex);
    m_persistenceSuspended = suspended;
}

QString LogManager::sanitizeMessageForTesting(const QString &message, const QString &homePath)
{
    return sanitizeMessage(message, homePath);
}

void LogManager::qtMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    if (t_inMessageHandler) {
        const QByteArray raw = msg.toLocal8Bit();
        std::fprintf(stderr, "%s\n", raw.constData());
        std::fflush(stderr);
        return;
    }

    t_inMessageHandler = true;

    LogManager *mgr = g_activeLogManager.load(std::memory_order_acquire);
    if (mgr) {
        const QString category = extractCategory(context, msg);
        mgr->appendEntry(type, category, msg, QDateTime::currentDateTime());
    }

    const QByteArray localMsg = qFormatLogMessage(type, context, msg).toLocal8Bit();
    std::fprintf(stderr, "%s\n", localMsg.constData());
    std::fflush(stderr);

    t_inMessageHandler = false;
}

QString LogManager::levelTag(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:    return QStringLiteral("DEBUG");
    case QtInfoMsg:     return QStringLiteral("INFO");
    case QtWarningMsg:  return QStringLiteral("WARN");
    case QtCriticalMsg: return QStringLiteral("CRIT");
    case QtFatalMsg:    return QStringLiteral("FATAL");
    }
    return QStringLiteral("INFO");
}

QString LogManager::sanitizeMessage(const QString &message, const QString &homePath)
{
    QString out = message;
    out.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    out.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    QString cleanHome = QDir::cleanPath(homePath);
    if (cleanHome.endsWith(QLatin1Char('/')) && cleanHome.size() > 1) {
        cleanHome.chop(1);
    }
    if (!cleanHome.isEmpty() && cleanHome != QStringLiteral("/")) {
        out.replace(cleanHome, QStringLiteral("~"));
    }
    return out;
}

QString LogManager::formatLine(const QDateTime &timestamp,
                               QtMsgType type,
                               const QString &category,
                               const QString &message)
{
    return QStringLiteral("[%1] [%2] [%3] %4")
        .arg(timestamp.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
             levelTag(type),
             category,
             message);
}

QString LogManager::logFileNameFor(const QDate &date, int part)
{
    const QString dateStr = date.toString(QStringLiteral("yyyy-MM-dd"));
    if (part <= 0) {
        return QStringLiteral("caster-%1.log").arg(dateStr);
    }
    return QStringLiteral("caster-%1.%2.log").arg(dateStr).arg(part);
}

QString LogManager::normalizeLocalFilePath(const QString &pathOrUrl)
{
    const QString trimmed = pathOrUrl.trimmed();
    if (trimmed.isEmpty())
        return QString();

    if (trimmed.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QUrl url(trimmed);
        const QString local = url.toLocalFile();
        if (!local.isEmpty()) {
            return local;
        }
    }
    return trimmed;
}

void LogManager::openFileForDateLocked(const QDate &date, bool startNextPart)
{
    if (m_logDir.isEmpty())
        return;

    QDir dir(m_logDir);
    dir.mkpath(QStringLiteral("."));

    int part = startNextPart ? (m_currentPart + 1) : 0;
    QString candidatePath;
    while (true) {
        candidatePath = dir.absoluteFilePath(logFileNameFor(date, part));
        const QFileInfo fi(candidatePath);
        if (!fi.exists()) {
            break;
        }
        if (!startNextPart && fi.size() < m_maxFileSizeBytes) {
            break;
        }
        ++part;
    }

    m_file.setFileName(candidatePath);
    if (m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        m_currentDate = date;
        m_currentPart = part;
        m_currentFilePath = candidatePath;
    }
}

void LogManager::flushPendingRepeatLocked(const QDateTime &timestamp)
{
    if (m_repeatCount <= 0 || !m_file.isOpen())
        return;

    const QDateTime ts = timestamp.isValid() ? timestamp : m_lastTimestamp;
    const QString repeatMsg = QStringLiteral("(previous message repeated %1 %2)")
                                  .arg(m_repeatCount)
                                  .arg(m_repeatCount == 1 ? QStringLiteral("time") : QStringLiteral("times"));
    writeRawLineLocked(formatLine(ts, m_lastType, m_lastCategory, repeatMsg));
    m_repeatCount = 0;
}

void LogManager::writeRawLineLocked(const QString &line)
{
    if (!m_file.isOpen())
        return;

    const QByteArray utf8 = line.toUtf8() + '\n';
    m_file.write(utf8);
    m_file.flush();
}

void LogManager::pruneOldLogsLocked(const QDate &referenceDate)
{
    if (m_logDir.isEmpty())
        return;

    QDir dir(m_logDir);
    const QStringList entries = dir.entryList(QStringList{QStringLiteral("caster-*.log")},
                                              QDir::Files);
    const QDate cutoff = referenceDate.addDays(-m_maxRetentionDays);
    const QString activeAbs = QFileInfo(m_currentFilePath).absoluteFilePath();

    QList<ParsedLogFile> remaining;
    for (const QString &name : entries) {
        QDate fileDate;
        int part = 0;
        if (!parseLogFileName(name, fileDate, part))
            continue;

        const QString absPath = dir.absoluteFilePath(name);
        const bool isActive = (!activeAbs.isEmpty() && QFileInfo(absPath).absoluteFilePath() == activeAbs);

        if (!isActive && fileDate < cutoff) {
            QFile::remove(absPath);
            continue;
        }
        remaining.append({name, absPath, fileDate, part});
    }

    // Oldest first so we can remove from the front until within m_maxLogFiles
    std::sort(remaining.begin(), remaining.end(), [](const ParsedLogFile &a, const ParsedLogFile &b) {
        if (a.date != b.date) return a.date < b.date;
        if (a.part != b.part) return a.part < b.part;
        return a.fileName < b.fileName;
    });

    int count = remaining.size();
    for (const auto &item : remaining) {
        if (count <= m_maxLogFiles)
            break;
        if (!activeAbs.isEmpty() && QFileInfo(item.absolutePath).absoluteFilePath() == activeAbs)
            continue;
        if (QFile::remove(item.absolutePath)) {
            --count;
        }
    }
}

void LogManager::notifyFileStateChanged(bool dirChanged, bool currentChanged, bool listChanged)
{
    auto emitAll = [this, dirChanged, currentChanged, listChanged]() {
        if (dirChanged) emit logDirectoryChanged();
        if (currentChanged) emit currentLogFilePathChanged();
        if (listChanged) emit logFilesChanged();
    };

    if (QThread::currentThread() == thread()) {
        emitAll();
    } else {
        QMetaObject::invokeMethod(this, emitAll, Qt::QueuedConnection);
    }
}
