#include <QTest>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include "LogManager.h"

class TestLogManager : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_settingsDir;

    static QString readAllText(const QString &path)
    {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return QString();
        return QString::fromUtf8(f.readAll());
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(m_settingsDir.isValid());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_settingsDir.path());
    }

    void init()
    {
        QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("CasterSoundboard"));
        s.clear();
        s.sync();
    }

    void testDailyFileCreationAndSanitization()
    {
        QTemporaryDir logDir;
        QVERIFY(logDir.isValid());

        LogManager mgr;
        mgr.initialize(logDir.path(), false);

        const QString expectedName = QStringLiteral("caster-%1.log")
                                         .arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
        QCOMPARE(QFileInfo(mgr.currentLogFilePath()).fileName(), expectedName);

        QVariantMap diag;
        diag[QStringLiteral("packageFormat")] = QStringLiteral("Flatpak");
        diag[QStringLiteral("distro")] = QStringLiteral("CachyOS");
        diag[QStringLiteral("kernel")] = QStringLiteral("6.12");
        diag[QStringLiteral("arch")] = QStringLiteral("x86_64");
        diag[QStringLiteral("desktopEnvironment")] = QStringLiteral("KDE Plasma");
        diag[QStringLiteral("displayServer")] = QStringLiteral("Wayland");
        diag[QStringLiteral("qtRuntimeVersion")] = QStringLiteral("6.11.0");
        diag[QStringLiteral("qtBuildVersion")] = QStringLiteral("6.11.0");
        diag[QStringLiteral("audioServer")] = QStringLiteral("PipeWire");
        diag[QStringLiteral("pactlStatus")] = QStringLiteral("Available");
        diag[QStringLiteral("ffmpegStatus")] = QStringLiteral("Available");
        mgr.writeSessionHeader(QStringLiteral("2.3.1"), diag, QStringList{QStringLiteral("CasterSoundboard")});

        const QString home = QDir::homePath();
        mgr.appendEntryForTesting(QtWarningMsg,
                                  QStringLiteral("project"),
                                  QStringLiteral("Failed to write %1/Music/show.caster").arg(home),
                                  QDateTime::currentDateTime());
        mgr.flush();

        const QString content = readAllText(mgr.currentLogFilePath());
        QVERIFY(content.contains(QStringLiteral("=== Caster Soundboard session started ===")));
        QVERIFY(content.contains(QStringLiteral("Version: 2.3.1 (Flatpak)")));
        QVERIFY(content.contains(QStringLiteral("[WARN] [project] Failed to write ~/Music/show.caster")));
        if (!home.isEmpty() && home != QStringLiteral("/")) {
            QVERIFY(!content.contains(home));
        }

        QCOMPARE(LogManager::sanitizeMessageForTesting(QStringLiteral("open /home/alice/Sounds/a.wav\r\nline2"),
                                                       QStringLiteral("/home/alice")),
                 QStringLiteral("open ~/Sounds/a.wav\nline2"));
    }

    void testDailyRotationRollover()
    {
        QTemporaryDir logDir;
        QVERIFY(logDir.isValid());

        LogManager mgr;
        mgr.initialize(logDir.path(), false);

        const QDateTime day1(QDate(2026, 12, 18), QTime(23, 59, 55));
        const QDateTime day2(QDate(2026, 12, 19), QTime(0, 0, 2));

        mgr.appendEntryForTesting(QtInfoMsg, QStringLiteral("test"), QStringLiteral("day one event"), day1);
        QCOMPARE(QFileInfo(mgr.currentLogFilePath()).fileName(), QStringLiteral("caster-2026-12-18.log"));

        mgr.appendEntryForTesting(QtInfoMsg, QStringLiteral("test"), QStringLiteral("day two event"), day2);
        QCOMPARE(QFileInfo(mgr.currentLogFilePath()).fileName(), QStringLiteral("caster-2026-12-19.log"));
        mgr.flush();

        const QString day1Text = readAllText(QDir(logDir.path()).filePath(QStringLiteral("caster-2026-12-18.log")));
        const QString day2Text = readAllText(QDir(logDir.path()).filePath(QStringLiteral("caster-2026-12-19.log")));
        QVERIFY(day1Text.contains(QStringLiteral("day one event")));
        QVERIFY(!day1Text.contains(QStringLiteral("day two event")));
        QVERIFY(day2Text.contains(QStringLiteral("day two event")));
    }

    void testSizeLimitRollover()
    {
        QTemporaryDir logDir;
        QVERIFY(logDir.isValid());

        LogManager mgr;
        mgr.setMaxFileSizeBytesForTesting(512);
        mgr.initialize(logDir.path(), false);

        const QDateTime base(QDate(2026, 12, 20), QTime(12, 0, 0));
        for (int i = 0; i < 25; ++i) {
            mgr.appendEntryForTesting(QtInfoMsg,
                                      QStringLiteral("stress"),
                                      QStringLiteral("Entry %1: %2").arg(i).arg(QString(60, QLatin1Char('x'))),
                                      base.addSecs(i));
        }
        mgr.flush();

        const QDir dir(logDir.path());
        QVERIFY(QFile::exists(dir.filePath(QStringLiteral("caster-2026-12-20.log"))));
        QVERIFY(QFile::exists(dir.filePath(QStringLiteral("caster-2026-12-20.1.log"))));
        QVERIFY(QFile::exists(dir.filePath(QStringLiteral("caster-2026-12-20.2.log"))));
    }

    void testDuplicateMessageCollapsing()
    {
        QTemporaryDir logDir;
        QVERIFY(logDir.isValid());

        LogManager mgr;
        mgr.initialize(logDir.path(), false);

        const QDateTime t0(QDate(2026, 12, 20), QTime(10, 0, 0));
        mgr.appendEntryForTesting(QtWarningMsg, QStringLiteral("qt.qpa.wayland"), QStringLiteral("focus spam"), t0);
        mgr.appendEntryForTesting(QtWarningMsg, QStringLiteral("qt.qpa.wayland"), QStringLiteral("focus spam"), t0.addSecs(1));
        mgr.appendEntryForTesting(QtWarningMsg, QStringLiteral("qt.qpa.wayland"), QStringLiteral("focus spam"), t0.addSecs(2));
        mgr.appendEntryForTesting(QtWarningMsg, QStringLiteral("qt.qpa.wayland"), QStringLiteral("focus spam"), t0.addSecs(3));
        mgr.appendEntryForTesting(QtCriticalMsg, QStringLiteral("gfx"), QStringLiteral("critical error"), t0.addSecs(4));
        mgr.appendEntryForTesting(QtCriticalMsg, QStringLiteral("gfx"), QStringLiteral("critical error"), t0.addSecs(5));
        mgr.flush();

        const QString text = readAllText(mgr.currentLogFilePath());
        QCOMPARE(text.count(QStringLiteral("focus spam")), 1);
        QVERIFY(text.contains(QStringLiteral("(previous message repeated 3 times)")));
        // Critical messages must never be suppressed
        QCOMPARE(text.count(QStringLiteral("critical error")), 2);
    }

    void testRetentionPruning()
    {
        QTemporaryDir logDir;
        QVERIFY(logDir.isValid());
        const QDir dir(logDir.path());
        const QDate today = QDate::currentDate();

        auto logNameForOffset = [&](int daysAgo) {
            return QStringLiteral("caster-%1.log").arg(today.addDays(-daysAgo).toString(QStringLiteral("yyyy-MM-dd")));
        };
        auto touchLog = [&](const QString &name) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            f.write("old log line\n");
            f.close();
        };

        // Older than 14 days relative to today
        touchLog(logNameForOffset(20));
        // Within 14 days, test max file count cap = 3
        touchLog(logNameForOffset(10));
        touchLog(logNameForOffset(9));
        touchLog(logNameForOffset(8));
        touchLog(logNameForOffset(7));

        LogManager mgr;
        mgr.setMaxRetentionDaysForTesting(14);
        mgr.setMaxLogFilesForTesting(3);
        mgr.initialize(logDir.path(), false);

        mgr.appendEntryForTesting(QtInfoMsg,
                                  QStringLiteral("prune"),
                                  QStringLiteral("active entry"),
                                  QDateTime(today, QTime(8, 0, 0)));
        mgr.flush();

        // Expired log must be deleted
        QVERIFY(!QFile::exists(dir.filePath(logNameForOffset(20))));
        // Oldest logs beyond maxLogFiles=3 must be deleted, keeping newest 3 (including active)
        QVERIFY(!QFile::exists(dir.filePath(logNameForOffset(10))));
        QVERIFY(!QFile::exists(dir.filePath(logNameForOffset(9))));
        QVERIFY(QFile::exists(dir.filePath(logNameForOffset(8))));
        QVERIFY(QFile::exists(dir.filePath(logNameForOffset(7))));
        QVERIFY(QFile::exists(dir.filePath(logNameForOffset(0))));
    }

    void testVerbosePersistenceAndExport()
    {
        QTemporaryDir logDir;
        QTemporaryDir exportDir;
        QVERIFY(logDir.isValid());
        QVERIFY(exportDir.isValid());

        {
            LogManager mgr;
            mgr.initialize(logDir.path(), false);
            QCOMPARE(mgr.verboseLogging(), false);
            mgr.setVerboseLogging(true);
            QCOMPARE(mgr.verboseLogging(), true);

            const QDateTime t0(QDate(2026, 12, 20), QTime(9, 0, 0));
            for (int i = 0; i < 10; ++i) {
                mgr.appendEntryForTesting(QtInfoMsg,
                                          QStringLiteral("tail"),
                                          QStringLiteral("line-%1").arg(i),
                                          t0.addSecs(i));
            }

            const QString tail3 = mgr.readRecentLog(3);
            QCOMPARE(tail3.split(QLatin1Char('\n')).size(), 3);
            QVERIFY(!tail3.contains(QStringLiteral("line-6")));
            QVERIFY(tail3.contains(QStringLiteral("line-7")));
            QVERIFY(tail3.contains(QStringLiteral("line-9")));

            // Export path resolution: decode %20 spaces, append .log, preserve Flatpak portal paths
            QCOMPARE(mgr.resolveExportLogPath(QStringLiteral("file:///tmp/My%20Logs/report")),
                     QStringLiteral("/tmp/My Logs/report.log"));
            QCOMPARE(mgr.resolveExportLogPath(QStringLiteral("/tmp/report.txt")),
                     QStringLiteral("/tmp/report.txt"));
            const QString portalPath = QStringLiteral("/run/user/1000/doc/abc123/debug_out");
            QCOMPARE(mgr.resolveExportLogPath(QStringLiteral("file://") + portalPath),
                     portalPath);

            // Real export with spaced file:// URL
            QDir exp(exportDir.path());
            QVERIFY(exp.mkpath(QStringLiteral("Bug Reports")));
            const QString targetNoExt = exp.filePath(QStringLiteral("Bug Reports/diag out"));
            const QString targetUrl = QUrl::fromLocalFile(targetNoExt).toString();
            QVERIFY(mgr.exportDiagnosticLog(targetUrl, QStringLiteral("### Header\n- Version: 2.3.1")));

            const QString exportedFile = targetNoExt + QStringLiteral(".log");
            QVERIFY(QFile::exists(exportedFile));
            const QString exportedText = readAllText(exportedFile);
            QVERIFY(exportedText.contains(QStringLiteral("### Header")));
            QVERIFY(exportedText.contains(QStringLiteral("### Recent Application Log")));
            QVERIFY(exportedText.contains(QStringLiteral("line-9")));
        }

        // Fresh instance restores verboseLogging from QSettings
        LogManager reloaded;
        reloaded.initialize(logDir.path(), false);
        QCOMPARE(reloaded.verboseLogging(), true);
    }

    void testVerboseFilterRulesExcludeFrameSpam()
    {
        const QString rules = LogManager::verboseFilterRules();
        QVERIFY(rules.contains(QStringLiteral("qt.rhi.general=true")));
        QVERIFY(rules.contains(QStringLiteral("qt.qpa.wayland=true")));
        QVERIFY(rules.contains(QStringLiteral("qt.scenegraph.general=true")));
        QVERIFY(rules.contains(QStringLiteral("qt.multimedia.plugin=true")));
        QVERIFY(rules.contains(QStringLiteral("qt.scenegraph.renderloop.debug=false")));
        QVERIFY(rules.contains(QStringLiteral("qt.scenegraph.time.*.debug=false")));
        QVERIFY(rules.contains(QStringLiteral("qt.qpa.wayland.backingstore.debug=false")));
    }
};

QTEST_MAIN(TestLogManager)
#include "test_log_manager.moc"
