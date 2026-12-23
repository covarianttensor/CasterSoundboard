#ifndef LOGMANAGER_H
#define LOGMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QMutex>

class LogManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString logDirectory READ logDirectory NOTIFY logDirectoryChanged)
    Q_PROPERTY(QString currentLogFilePath READ currentLogFilePath NOTIFY currentLogFilePathChanged)
    Q_PROPERTY(bool verboseLogging READ verboseLogging WRITE setVerboseLogging NOTIFY verboseLoggingChanged)
    Q_PROPERTY(QStringList availableLogFiles READ availableLogFiles NOTIFY logFilesChanged)

public:
    static constexpr qint64 kDefaultMaxFileSizeBytes = 5 * 1024 * 1024;
    static constexpr int kDefaultMaxRetentionDays = 14;
    static constexpr int kDefaultMaxLogFiles = 20;

    static LogManager *instance();

    explicit LogManager(QObject *parent = nullptr);
    ~LogManager() override;

    void initialize(const QString &overrideLogDir = QString(), bool installQtHandler = true);
    void shutdown();

    QString logDirectory() const;
    QString currentLogFilePath() const;
    QStringList availableLogFiles() const;

    bool verboseLogging() const;
    void setVerboseLogging(bool enabled);
    void setCliVerboseOverride(bool enabled);

    void writeSessionHeader(const QString &appVersion,
                            const QVariantMap &diagnostics,
                            const QStringList &cliArgs = QStringList());

    void appendEntry(QtMsgType type,
                     const QString &category,
                     const QString &message,
                     const QDateTime &timestamp = QDateTime::currentDateTime());

    Q_INVOKABLE QString readRecentLog(int maxLines = 400);
    Q_INVOKABLE QString resolveExportLogPath(const QString &pathOrUrl) const;
    Q_INVOKABLE bool exportDiagnosticLog(const QString &filePath, const QString &diagnosticHeader);
    Q_INVOKABLE QString sanitizedLogDirectory() const;
    Q_INVOKABLE QString sanitizedCurrentLogFilePath() const;
    Q_INVOKABLE QString logDirectoryUrl() const;
    Q_INVOKABLE void flush();

    // Testing hooks
    void setMaxFileSizeBytesForTesting(qint64 bytes);
    void setMaxRetentionDaysForTesting(int days);
    void setMaxLogFilesForTesting(int maxFiles);
    void setPersistenceSuspended(bool suspended);
    void appendEntryForTesting(QtMsgType type,
                               const QString &category,
                               const QString &message,
                               const QDateTime &timestamp);
    static QString sanitizeMessageForTesting(const QString &message, const QString &homePath);
    static QString verboseFilterRules();

signals:
    void logDirectoryChanged();
    void currentLogFilePathChanged();
    void verboseLoggingChanged();
    void logFilesChanged();

private:
    static void qtMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg);
    static QString levelTag(QtMsgType type);
    static QString sanitizeMessage(const QString &message, const QString &homePath);
    static QString formatLine(const QDateTime &timestamp,
                              QtMsgType type,
                              const QString &category,
                              const QString &message);
    static QString logFileNameFor(const QDate &date, int part);
    static QString normalizeLocalFilePath(const QString &pathOrUrl);

    void applyFilterRules() const;
    void openFileForDateLocked(const QDate &date, bool startNextPart);
    void flushPendingRepeatLocked(const QDateTime &timestamp);
    void writeRawLineLocked(const QString &line);
    void pruneOldLogsLocked(const QDate &referenceDate);
    QString readRecentLogInternal(int maxLines, qint64 maxBytes);
    void notifyFileStateChanged(bool dirChanged, bool currentChanged, bool listChanged);

    mutable QMutex m_mutex;
    QString m_logDir;
    QString m_currentFilePath;
    QDate m_currentDate;
    int m_currentPart{0};
    QFile m_file;

    qint64 m_maxFileSizeBytes{kDefaultMaxFileSizeBytes};
    int m_maxRetentionDays{kDefaultMaxRetentionDays};
    int m_maxLogFiles{kDefaultMaxLogFiles};

    bool m_verboseLogging{false};
    bool m_cliVerboseOverride{false};
    bool m_persistenceSuspended{false};
    bool m_initialized{false};
    bool m_installedHandler{false};
    QtMessageHandler m_previousHandler{nullptr};

    // Duplicate message suppression state
    bool m_hasLastEntry{false};
    QtMsgType m_lastType{QtInfoMsg};
    QString m_lastCategory;
    QString m_lastMessage;
    QDateTime m_lastTimestamp;
    QDateTime m_lastRepeatFlushTimestamp;
    int m_repeatCount{0};
};

#endif // LOGMANAGER_H
