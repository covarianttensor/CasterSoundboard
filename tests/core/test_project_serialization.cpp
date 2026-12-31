#include <QTest>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QDataStream>
#include <QSettings>
#include "SoundboardProjectController.h"
#include "SystemDiagnostics.h"
#include "VideoDecodeConfig.h"
#include "SoundboardTabModel.h"
#include "SoundboardGridModel.h"
#include "SoundTileController.h"
#include "PttController.h"

class TestProjectSerialization : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_settingsDir;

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

    void testWorkspaceDefaults()
    {
        SoundboardProjectController project;
        QCOMPARE(project.windowWidth(), 1180);
        QCOMPARE(project.windowHeight(), 720);
        QCOMPARE(project.isFullScreen(), false);
        QCOMPARE(project.isMaximized(), false);
        QCOMPARE(project.tileScale(), 1.0);
        QCOMPARE(project.masterVolume(), 1.0);
        QCOMPARE(project.isDuckingActive(), false);
        QCOMPARE(project.duckingVolumeRatio(), 0.25);
        QCOMPARE(project.autoDuckEnabled(), false);
        QCOMPARE(project.autoDuckThresholdDb(), -30.0);
        QCOMPARE(project.autoDuckHoldMs(), 600);
        QCOMPARE(project.isAutoDuckingActive(), false);
        QCOMPARE(project.isEffectiveDuckingActive(), false);
        QCOMPARE(project.effectiveDuckingFactor(), 1.0);
        QCOMPARE(project.hotkeyScope(), static_cast<int>(SoundboardProjectController::TabScoped));
        QCOMPARE(project.stopAllHotkey(), QString("Ctrl+Space"));
        QCOMPARE(project.duckingHotkey(), QString("Ctrl+D"));
        QCOMPARE(project.openProjectHotkey(), QString("Ctrl+O"));
        QCOMPARE(project.saveProjectHotkey(), QString("Ctrl+S"));
        QCOMPARE(project.saveAsProjectHotkey(), QString("Ctrl+Shift+S"));
        QCOMPARE(project.newTabHotkey(), QString("Ctrl+N"));
        QCOMPARE(project.importDirectoryHotkey(), QString("Ctrl+I"));
        QCOMPARE(project.renameTabHotkey(), QString("F2"));
        QCOMPARE(project.pttDialogHotkey(), QString("Ctrl+Shift+P"));
        QCOMPARE(project.muteHotkeysHotkey(), QString("Ctrl+M"));
        QCOMPARE(project.searchHotkey(), QString("Ctrl+F"));
        QCOMPARE(project.tabModel()->count(), 1);
    }

    void testSaveAndLoadJsonProject()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QString projectPath = tempDir.filePath("test_show.caster");

        // Set up original project
        SoundboardProjectController p1;
        p1.setWindowWidth(1920);
        p1.setWindowHeight(1080);
        p1.setIsFullScreen(false);
        p1.setIsMaximized(true);
        p1.setTileScale(1.35);
        p1.setMasterVolume(0.9);
        p1.setDuckingVolumeRatio(0.20);
        p1.setAutoDuckEnabled(true);
        p1.setAutoDuckThresholdDb(-24.0);
        p1.setAutoDuckHoldMs(950);
        p1.setOutputDeviceName("Virtual Sink Output");
        p1.setHotkeyScope(SoundboardProjectController::Global);
        p1.setStopAllHotkey("F12");
        p1.setDuckingHotkey("Ctrl+Alt+D");
        p1.setOpenProjectHotkey("Ctrl+Alt+O");
        p1.setSaveProjectHotkey("Ctrl+Alt+S");
        p1.setSaveAsProjectHotkey("Ctrl+Alt+Shift+S");
        p1.setNewTabHotkey("Ctrl+T");
        p1.setImportDirectoryHotkey("Ctrl+Shift+I");
        p1.setRenameTabHotkey("F6");
        p1.setPttDialogHotkey("F8");
        p1.setMuteHotkeysHotkey("Ctrl+Shift+M");
        p1.setSearchHotkey("Ctrl+Shift+F");

        // Tab 1: Jingles
        p1.tabModel()->renameTab(0, "Jingles");
        p1.tabModel()->setTabHotkey(0, "Alt+J");
        SoundboardGridModel *g1 = p1.tabModel()->gridModelAt(0);
        SoundTileController *t1 = g1->appendTile();
        t1->setFilePath("/sounds/jingle1.mp3");
        t1->setDisplayName("Main Jingle");
        t1->setHotkey("Ctrl+Alt+1");
        t1->setVolume(0.85);
        t1->setIsLooped(false);
        t1->setColor("#2ECC71");
        t1->setHasCueRegion(true);
        t1->setCueBeginMs(500);
        t1->setCueEndMs(8000);
        t1->setFadeInMs(1200);
        t1->setFadeOutMs(2000);

        // Tab 2: SFX
        SoundboardGridModel *g2 = p1.tabModel()->addTab("SFX");
        p1.tabModel()->setTabHotkey(1, "Alt+S");
        SoundTileController *t2 = g2->appendTile();
        t2->setFilePath("/sounds/applause.wav");
        t2->setDisplayName("Crowd Applause");
        t2->setHotkey("F1");
        t2->setVolume(1.0);
        t2->setIsLooped(true);
        t2->setColor("#E67E22");

        p1.tabModel()->setCurrentIndex(1); // active tab is SFX

        // Save project to .caster JSON
        QVERIFY(p1.saveProject(projectPath));
        QVERIFY(QFile::exists(projectPath));

        // Load into brand new controller
        SoundboardProjectController p2;
        QVERIFY(p2.loadProject(projectPath));

        // Verify window settings
        QCOMPARE(p2.windowWidth(), 1920);
        QCOMPARE(p2.windowHeight(), 1080);
        QCOMPARE(p2.isFullScreen(), false);
        QCOMPARE(p2.isMaximized(), true);
        QCOMPARE(p2.tileScale(), 1.35);
        QCOMPARE(p2.masterVolume(), 0.9);
        QCOMPARE(p2.duckingVolumeRatio(), 0.20);
        QCOMPARE(p2.autoDuckEnabled(), true);
        QCOMPARE(p2.autoDuckThresholdDb(), -24.0);
        QCOMPARE(p2.autoDuckHoldMs(), 950);
        QCOMPARE(p2.outputDeviceName(), QString("Virtual Sink Output"));
        QCOMPARE(p2.hotkeyScope(), static_cast<int>(SoundboardProjectController::Global));
        QCOMPARE(p2.stopAllHotkey(), QString("F12"));
        QCOMPARE(p2.duckingHotkey(), QString("Ctrl+Alt+D"));
        QCOMPARE(p2.openProjectHotkey(), QString("Ctrl+Alt+O"));
        QCOMPARE(p2.saveProjectHotkey(), QString("Ctrl+Alt+S"));
        QCOMPARE(p2.saveAsProjectHotkey(), QString("Ctrl+Alt+Shift+S"));
        QCOMPARE(p2.newTabHotkey(), QString("Ctrl+T"));
        QCOMPARE(p2.importDirectoryHotkey(), QString("Ctrl+Shift+I"));
        QCOMPARE(p2.renameTabHotkey(), QString("F6"));
        QCOMPARE(p2.pttDialogHotkey(), QString("F8"));
        QCOMPARE(p2.muteHotkeysHotkey(), QString("Ctrl+Shift+M"));
        QCOMPARE(p2.searchHotkey(), QString("Ctrl+Shift+F"));

        // Verify tabs
        QCOMPARE(p2.tabModel()->count(), 2);
        QCOMPARE(p2.tabModel()->currentIndex(), 1);
        QCOMPARE(p2.tabModel()->tabNameAt(0), QString("Jingles"));
        QCOMPARE(p2.tabModel()->tabHotkeyAt(0), QString("Alt+J"));
        QCOMPARE(p2.tabModel()->tabNameAt(1), QString("SFX"));
        QCOMPARE(p2.tabModel()->tabHotkeyAt(1), QString("Alt+S"));

        // Verify Tab 1 tiles
        SoundboardGridModel *p2_g1 = p2.tabModel()->gridModelAt(0);
        QCOMPARE(p2_g1->count(), 1);
        SoundTileController *p2_t1 = p2_g1->tileAt(0);
        QCOMPARE(p2_t1->filePath(), QString("/sounds/jingle1.mp3"));
        QCOMPARE(p2_t1->displayName(), QString("Main Jingle"));
        QCOMPARE(p2_t1->hotkey(), QString("Ctrl+Alt+1"));
        QCOMPARE(p2_t1->volume(), 0.85);
        QCOMPARE(p2_t1->isLooped(), false);
        QCOMPARE(p2_t1->color(), QString("#2ECC71"));
        QCOMPARE(p2_t1->hasCueRegion(), true);
        QCOMPARE(p2_t1->cueBeginMs(), 500);
        QCOMPARE(p2_t1->cueEndMs(), 8000);
        QCOMPARE(p2_t1->fadeInMs(), 1200);
        QCOMPARE(p2_t1->fadeOutMs(), 2000);

        // Verify Tab 2 tiles
        SoundboardGridModel *p2_g2 = p2.tabModel()->gridModelAt(1);
        QCOMPARE(p2_g2->count(), 1);
        SoundTileController *p2_t2 = p2_g2->tileAt(0);
        QCOMPARE(p2_t2->filePath(), QString("/sounds/applause.wav"));
        QCOMPARE(p2_t2->displayName(), QString("Crowd Applause"));
        QCOMPARE(p2_t2->hotkey(), QString("F1"));
        QCOMPARE(p2_t2->volume(), 1.0);
        QCOMPARE(p2_t2->isLooped(), true);
        QCOMPARE(p2_t2->color(), QString("#E67E22"));
    }

    void testLegacyProjectFallback()
    {
        // JSON without "shortcuts" object should default to Ctrl+Space and Ctrl+D
        QJsonObject root;
        root["formatVersion"] = 2;
        SoundboardProjectController project;
        QVERIFY(project.fromJson(root));
        QCOMPARE(project.stopAllHotkey(), QString("Ctrl+Space"));
        QCOMPARE(project.duckingHotkey(), QString("Ctrl+D"));
    }

    void testBinaryLegacyImport()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("legacy.caster");
        QByteArray data;
        QDataStream out(&data, QIODevice::WriteOnly);
        out.setVersion(QDataStream::Qt_5_0);
        out << QString("Old board");
        // Alphabetical QMap order starts with comma, then 1 through 8.
        for (int i = 0; i < 32; ++i)
            out << QString() << qint32(i == 1 ? 37 : 100)
                << qint32(100) << qint32(850) << true << true
                << qint32(-88) << qint32(0) << qint32(0)
                << QString("rgba(188.733,252,184,255)") << true;
        out << quint32(0x43414354) << quint32(2) << quint32(0) << qint32(-1);
        out << quint32(0x4357535a) << quint32(1) << QSize(1200, 800);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(data), data.size());
        file.close();

        SoundboardProjectController project;
        // Verify initial window size
        QCOMPARE(project.windowWidth(), 1180);
        QCOMPARE(project.windowHeight(), 720);

        QVERIFY(project.loadProject(path));
        QCOMPARE(project.tabModel()->tabNameAt(0), QString("Old board"));
        auto *grid = project.tabModel()->gridModelAt(0);
        QCOMPARE(grid->count(), 32);
        auto *tile = grid->tileAt(0);
        QCOMPARE(tile->hotkey(), QString("1"));
        QCOMPARE(tile->volume(), 0.37);
        QVERIFY(tile->isLooped());
        QVERIFY(tile->hasCueRegion());
        QCOMPARE(tile->cueBeginMs(), 100);
        QCOMPARE(tile->cueEndMs(), 850);
        QCOMPARE(tile->color(), QString("#bdfcb8"));
        QCOMPARE(grid->tileAt(31)->hotkey(), QString(","));

        // Crucial test: Window size from legacy CWSZ MUST NOT be imported or alter window dimensions
        QCOMPARE(project.windowWidth(), 1180);
        QCOMPARE(project.windowHeight(), 720);

        QVERIFY(project.filePath().isEmpty());
        QVERIFY(project.isDirty());
        QVERIFY(!project.save());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), data);
        file.close();
        QVERIFY(project.saveProject(dir.filePath("converted.caster")));
        SoundboardProjectController reloaded;
        QVERIFY(reloaded.loadProject(dir.filePath("converted.caster")));
        QCOMPARE(reloaded.tabModel()->gridModelAt(0)->tileAt(0)->volume(), 0.37);

        // Failed imports must not replace the current board.
        for (const auto &bad : {data.left(100), data.left(data.size() - 1), data + "junk"}) {
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(bad);
            file.close();
            QVERIFY(!project.loadProject(path));
            QCOMPARE(project.tabModel()->tabNameAt(0), QString("Old board"));
        }
        // Original v1 files had no extension blocks.
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(data.left(data.size() - 32));
        file.close();
        QVERIFY(project.loadProject(path));
    }

    void testLegacyImportWithActions()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("legacy_with_actions.caster");
        QByteArray data;
        QDataStream out(&data, QIODevice::WriteOnly);
        out.setVersion(QDataStream::Qt_5_0);
        out << QString("Gaming Board");
        for (int i = 0; i < 32; ++i)
            out << QString("/sound.mp3") << qint32(100)
                << qint32(0) << qint32(0) << false << false
                << qint32(0) << qint32(0) << qint32(0)
                << QString() << false;
        // CACT block version 2 with 1 action
        out << quint32(0x43414354) << quint32(2) << quint32(1) << qint32(0);
        out << QString("Overwatch PTT") << qint32(1) << QString("KEY_V") << qint32(200);
        out << QString("KEY_M") << true; // attached = true
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
        file.close();

        SoundboardProjectController project;
        QVERIFY(project.loadProject(path));
        QCOMPARE(project.tabModel()->tabNameAt(0), QString("Gaming Board"));
        QVERIFY(project.pttController() != nullptr);
        QCOMPARE(project.pttController()->count(), 1);
        QVERIFY(project.pttController()->hasPttForTab("Gaming Board"));
        QCOMPARE(project.pttController()->activeBadgeForTab("Gaming Board"), QString("PTT: V"));
    }

    void testDuckingToggle()
    {
        SoundboardProjectController project;
        QCOMPARE(project.isDuckingActive(), false);

        project.toggleAudioDucking();
        QCOMPARE(project.isDuckingActive(), true);

        project.toggleAudioDucking();
        QCOMPARE(project.isDuckingActive(), false);
    }

    void testVoiceAutoDuckingAndSmoothRamp()
    {
        SoundboardProjectController project;
        project.setDuckingVolumeRatio(0.25);
        project.setAutoDuckThresholdDb(-28.0);
        project.setAutoDuckHoldMs(300);

        // Disabled by default: speaking does not trigger auto-ducking
        project.processVoiceLevelDb(-15.0, 33);
        QVERIFY(!project.isAutoDuckingActive());
        QVERIFY(!project.isEffectiveDuckingActive());

        // Enable auto-ducking and cross threshold
        project.setAutoDuckEnabled(true);
        project.processVoiceLevelDb(-20.0, 33);
        QVERIFY(project.isAutoDuckingActive());
        QVERIFY(project.isEffectiveDuckingActive());

        // Dropping below threshold keeps auto-duck active during hold window
        project.processVoiceLevelDb(-45.0, 150);
        QVERIFY(project.isAutoDuckingActive());

        // Hold expires after >= 300ms below threshold
        project.processVoiceLevelDb(-45.0, 200);
        QVERIFY(!project.isAutoDuckingActive());
        QVERIFY(!project.isEffectiveDuckingActive());

        // Disabling while actively auto-ducking releases immediately
        project.processVoiceLevelDb(-18.0, 33);
        QVERIFY(project.isAutoDuckingActive());
        project.setAutoDuckEnabled(false);
        QVERIFY(!project.isAutoDuckingActive());
        QVERIFY(!project.isEffectiveDuckingActive());

        // Pure ramp math: attack is faster than release and clamps cleanly to target
        const qreal afterAttack = SoundboardProjectController::stepDuckingGain(1.0, 0.25, 30);
        QVERIFY(afterAttack < 1.0 && afterAttack >= 0.25);
        const qreal finishedAttack = SoundboardProjectController::stepDuckingGain(afterAttack, 0.25, 200);
        QCOMPARE(finishedAttack, 0.25);

        const qreal afterRelease = SoundboardProjectController::stepDuckingGain(0.25, 1.0, 30);
        QVERIFY(afterRelease > 0.25 && afterRelease <= 1.0);
        QVERIFY((1.0 - afterAttack) > (afterRelease - 0.25)); // attack faster than release
        const qreal finishedRelease = SoundboardProjectController::stepDuckingGain(afterRelease, 1.0, 400);
        QCOMPARE(finishedRelease, 1.0);
    }

    void testDirtyStateTracking()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QString projectPath = tempDir.filePath("dirty_test.caster");

        SoundboardProjectController project;
        // Starts clean on new project
        QCOMPARE(project.isDirty(), false);
        QCOMPARE(project.filePath(), QString());

        // Adding a tile marks dirty
        auto *tile = project.tabModel()->gridModelAt(0)->appendTile();
        QCOMPARE(project.isDirty(), true);

        // Saving marks clean
        QVERIFY(project.saveProject(projectPath));
        QCOMPARE(project.isDirty(), false);
        QCOMPARE(project.filePath(), projectPath);

        // Modifying tile volume marks dirty
        tile->setVolume(0.5);
        QCOMPARE(project.isDirty(), true);

        // Saving again marks clean
        QVERIFY(project.saveProject(projectPath));
        QCOMPARE(project.isDirty(), false);

        // Removing tile marks dirty
        project.tabModel()->gridModelAt(0)->removeTile(0);
        QCOMPARE(project.isDirty(), true);

        // Saving marks clean
        QVERIFY(project.saveProject(projectPath));
        QCOMPARE(project.isDirty(), false);

        // Cloning tab marks dirty
        int clonedIdx = project.tabModel()->cloneTab(0);
        QCOMPARE(clonedIdx, 1);
        QCOMPARE(project.isDirty(), true);
        QCOMPARE(project.tabModel()->count(), 2);

        // SharedHotkeyMode round-trip persistence
        QCOMPARE(project.sharedHotkeyMode(), static_cast<int>(SoundboardProjectController::FirstMatch));
        project.setSharedHotkeyMode(SoundboardProjectController::CycleNext);
        QCOMPARE(project.isDirty(), true);
        QVERIFY(project.saveProject(projectPath));
        SoundboardProjectController reloadedShared;
        QVERIFY(reloadedShared.loadProject(projectPath));
        QCOMPARE(reloadedShared.sharedHotkeyMode(), static_cast<int>(SoundboardProjectController::CycleNext));

        // LUFS auto-normalization settings persistence
        QCOMPARE(project.autoNormalizeEnabled(), false);
        QCOMPARE(project.targetLufs(), -14.0);
        project.setAutoNormalizeEnabled(true);
        project.setTargetLufs(-16.5);
        QVERIFY(project.saveProject(projectPath));
        SoundboardProjectController reloadedNorm;
        QVERIFY(reloadedNorm.loadProject(projectPath));
        QCOMPARE(reloadedNorm.autoNormalizeEnabled(), true);
        QCOMPARE(reloadedNorm.targetLufs(), -16.5);
    }

    void testSystemDiagnosticsParsingAndSanitization()
    {
        // 1. /etc/os-release parsing
        const QString cachyOs = "NAME=\"CachyOS Linux\"\nPRETTY_NAME=\"CachyOS\"\nID=cachyos\n";
        QCOMPARE(SystemDiagnostics::parseOsReleasePrettyName(cachyOs), QString("CachyOS"));

        const QString fallbackOs = "NAME=\"Void Linux\"\nVERSION=\"rolling\"\n";
        QCOMPARE(SystemDiagnostics::parseOsReleasePrettyName(fallbackOs), QString("Void Linux rolling"));

        // 2. Package format detection
        QCOMPARE(SystemDiagnostics::detectPackageFormat(true, "", "", "/app/bin"), QString("Flatpak"));
        QCOMPARE(SystemDiagnostics::detectPackageFormat(false, "/snap/castersoundboard/1", "", "/snap/castersoundboard/1/usr/bin"), QString("Snap"));
        QCOMPARE(SystemDiagnostics::detectPackageFormat(false, "", "/tmp/Caster.AppImage", "/tmp/.mount_xyz/usr/bin"), QString("AppImage"));
        QCOMPARE(SystemDiagnostics::detectPackageFormat(false, "", "", "/nix/store/abc-castersoundboard/bin"), QString("Nix"));
#ifdef Q_OS_WIN
        QCOMPARE(SystemDiagnostics::detectPackageFormat(false, "", "", "/usr/bin"), QString("Windows"));
#else
        QCOMPARE(SystemDiagnostics::detectPackageFormat(false, "", "", "/usr/bin"), QString("Native"));
#endif

        // 3. Display server formatting
        QCOMPARE(SystemDiagnostics::formatDisplayServer("wayland", "wayland-0", ":0", "wayland"), QString("Wayland (Qt QPA: wayland)"));
        QCOMPARE(SystemDiagnostics::formatDisplayServer("wayland", "wayland-0", ":0", "xcb"), QString("XWayland (Qt QPA: xcb)"));
        QCOMPARE(SystemDiagnostics::formatDisplayServer("x11", "", ":0", "xcb"), QString("X11 (Qt QPA: xcb)"));
        QCOMPARE(SystemDiagnostics::formatDisplayServer("wayland", "wayland-0", ":0", "offscreen"), QString("Offscreen / Headless (Qt QPA: offscreen)"));
        QCOMPARE(SystemDiagnostics::formatDisplayServer("", "", "", "windows"), QString("Windows (Qt QPA: windows)"));

        // 4. pactl info parsing
        const QString pipewireInfo = "Server String: /run/user/1000/pulse/native\nServer Name: PulseAudio (on PipeWire 1.4.2)\nServer Version: 15.0.0\n";
        QCOMPARE(SystemDiagnostics::parsePactlServerName(pipewireInfo), QString("PulseAudio (on PipeWire 1.4.2)"));

        const QString pulseInfo = "Server Name: pulseaudio\nServer Version: 17.0\n";
        QCOMPARE(SystemDiagnostics::parsePactlServerName(pulseInfo), QString("pulseaudio 17.0"));

        // 5. Desktop environment version extraction
        QCOMPARE(SystemDiagnostics::parseDesktopVersion("KDE Plasma", "plasmashell 6.3.4"), QString("KDE Plasma 6.3.4"));
        QCOMPARE(SystemDiagnostics::parseDesktopVersion("GNOME", "GNOME Shell 48.1"), QString("GNOME 48.1"));
        QCOMPARE(SystemDiagnostics::parseDesktopVersion("Hyprland", "Hyprland 0.49.0 built from branch main"), QString("Hyprland 0.49.0"));

        // 6. Privacy path sanitization
        QCOMPARE(SystemDiagnostics::sanitizePathForDiagnostics("/home/alice/Shows/podcast.caster", "/home/alice"),
                 QString("~/Shows/podcast.caster"));
        QCOMPARE(SystemDiagnostics::sanitizePathForDiagnostics("/home/alice", "/home/alice"),
                 QString("~"));
        QCOMPARE(SystemDiagnostics::sanitizePathForDiagnostics("/opt/shows/live.caster", "/home/alice"),
                 QString("/opt/shows/live.caster"));

        // 7. Live collection via SoundboardProjectController returns expected keys
        SoundboardProjectController project;
        const QVariantMap diag = project.systemDiagnostics(true);
        QVERIFY(!diag.value("distro").toString().isEmpty());
        QVERIFY(!diag.value("kernel").toString().isEmpty());
        QVERIFY(!diag.value("arch").toString().isEmpty());
        QVERIFY(!diag.value("packageFormat").toString().isEmpty());
        QVERIFY(!diag.value("desktopEnvironment").toString().isEmpty());
        QVERIFY(!diag.value("displayServer").toString().isEmpty());
        QVERIFY(!diag.value("qtRuntimeVersion").toString().isEmpty());
        QVERIFY(!diag.value("qtBuildVersion").toString().isEmpty());
    }

    void testMissingFileRecoveryAndCompactListView()
    {
        QStandardPaths::setTestModeEnabled(true);

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QDir dir(tempDir.path());
        QVERIFY(dir.mkpath("moved_sub"));

        const QString newClipPath = dir.filePath("moved_sub/recovered_clip.wav");
        QFile f(newClipPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("RIFF0000WAVE");
        f.close();

        SoundboardProjectController project;
        QCOMPARE(project.missingFilesCount(), 0);

        auto *grid = project.tabModel()->gridModelAt(0);
        QVERIFY(grid != nullptr);
        auto *tile = grid->appendTile();
        tile->setFilePath("/old/moved/path/recovered_clip.wav");
        project.refreshMissingFiles();
        QCOMPARE(project.missingFilesCount(), 1);
        QVERIFY(tile->isFileMissing());

        const int fixed = project.relocateMissingFilesInFolder(tempDir.path());
        QCOMPARE(fixed, 1);
        QCOMPARE(project.missingFilesCount(), 0);
        QVERIFY(!tile->isFileMissing());
        QCOMPARE(tile->filePath(), newClipPath);

        // Compact list view setting toggles and persists
        const bool origCompact = project.compactListView();
        project.setCompactListView(!origCompact);
        QCOMPARE(project.compactListView(), !origCompact);
        project.setCompactListView(origCompact);
    }

    void testFilePathNormalizationAndFlatpakSavePath()
    {
        // URL-encoded spaces in file:// URLs decode cleanly
        QCOMPARE(SoundboardProjectController::normalizeLocalFilePath("file:///tmp/My%20Show%20Folder/show%201.caster"),
                 QString("/tmp/My Show Folder/show 1.caster"));
        QCOMPARE(SoundboardProjectController::normalizeLocalFilePath("  /tmp/plain path/board.caster  "),
                 QString("/tmp/plain path/board.caster"));

        // Normal save paths append .caster when missing
        QCOMPARE(SoundboardProjectController::resolveSaveProjectPath("file:///tmp/My%20Boards/live"),
                 QString("/tmp/My Boards/live.caster"));
        QCOMPARE(SoundboardProjectController::resolveSaveProjectPath("/tmp/My Boards/live.caster"),
                 QString("/tmp/My Boards/live.caster"));

        // Flatpak xdg-document-portal paths must NOT be mutated by appending .caster
        const QString portalPath = QStringLiteral("/run/user/1000/doc/a1b2c3d4/myboard");
        QCOMPARE(SoundboardProjectController::resolveSaveProjectPath(QStringLiteral("file://") + portalPath),
                 portalPath);
        QCOMPARE(SoundboardProjectController::resolveSaveProjectPath(portalPath),
                 portalPath);

        // Real save/load roundtrip with a file:// URL containing URL-encoded spaces
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QDir dir(tempDir.path());
        QVERIFY(dir.mkpath("My Boards"));
        const QString expectedFile = dir.filePath("My Boards/Space Show.caster");
        const QString spacedUrl = QUrl::fromLocalFile(expectedFile).toString();

        SoundboardProjectController saver;
        saver.tabModel()->renameTab(0, "Spaced Tab");
        QVERIFY(saver.saveProject(spacedUrl));
        QCOMPARE(saver.filePath(), expectedFile);
        QVERIFY(QFile::exists(expectedFile));

        SoundboardProjectController loader;
        QVERIFY(loader.loadProject(spacedUrl));
        QCOMPARE(loader.tabModel()->tabNameAt(0), QString("Spaced Tab"));
        QCOMPARE(loader.filePath(), expectedFile);
    }

    void testReopenLastProjectPersistence()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString projectPath = tempDir.filePath("last_session.caster");

        SoundboardProjectController initial;
        QCOMPARE(initial.reopenLastProject(), true);
        QCOMPARE(initial.lastProjectPath(), QString());

        initial.tabModel()->renameTab(0, "Restored Bank");
        QVERIFY(initial.saveProject(projectPath));
        QCOMPARE(initial.lastProjectPath(), projectPath);

        // Fresh controller reopens the recorded last project automatically
        SoundboardProjectController restarted;
        QCOMPARE(restarted.reopenLastProject(), true);
        QCOMPARE(restarted.lastProjectPath(), projectPath);
        QVERIFY(restarted.loadLastProjectIfEnabled());
        QCOMPARE(restarted.filePath(), projectPath);
        QCOMPARE(restarted.tabModel()->tabNameAt(0), QString("Restored Bank"));

        // Disabling reopenLastProject skips auto-reloading
        restarted.setReopenLastProject(false);
        SoundboardProjectController disabledRestart;
        QCOMPARE(disabledRestart.reopenLastProject(), false);
        QVERIFY(!disabledRestart.loadLastProjectIfEnabled());
        QCOMPARE(disabledRestart.filePath(), QString());

        // Re-enabling works again, and deleting the file fails gracefully
        disabledRestart.setReopenLastProject(true);
        QVERIFY(QFile::remove(projectPath));
        SoundboardProjectController missingRestart;
        QVERIFY(!missingRestart.loadLastProjectIfEnabled());
        QCOMPARE(missingRestart.filePath(), QString());

        // Clear removes lastProjectPath from controller and QSettings
        missingRestart.clearLastProjectPath();
        QCOMPARE(missingRestart.lastProjectPath(), QString());
        SoundboardProjectController afterClear;
        QCOMPARE(afterClear.lastProjectPath(), QString());
    }

    void testAppLevelDefaultsPersistenceToggle()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString projectPath = tempDir.filePath("custom_show.caster");

        SoundboardProjectController app;
        QCOMPARE(app.persistAppDefaults(), true);

        // Modify app-level workspace/audio/shortcut settings while persistAppDefaults is ON
        app.setWindowWidth(1440);
        app.setWindowHeight(900);
        app.setIsMaximized(true);
        app.setTileScale(1.25);
        app.setMasterVolume(0.75);
        app.setDuckingVolumeRatio(0.4);
        app.setAutoDuckEnabled(true);
        app.setAutoDuckThresholdDb(-22.0);
        app.setAutoDuckHoldMs(850);
        app.setAutoNormalizeEnabled(true);
        app.setTargetLufs(-16.0);
        app.setHotkeyScope(SoundboardProjectController::Global);
        app.setSharedHotkeyMode(SoundboardProjectController::CycleNext);
        app.setStopAllHotkey("Ctrl+Alt+S");
        app.setSearchHotkey("Ctrl+Shift+F");

        // Fresh controller / newProject inherits persisted defaults
        SoundboardProjectController nextSession;
        QCOMPARE(nextSession.windowWidth(), 1440);
        QCOMPARE(nextSession.windowHeight(), 900);
        QCOMPARE(nextSession.isMaximized(), true);
        QCOMPARE(nextSession.tileScale(), 1.25);
        QCOMPARE(nextSession.masterVolume(), 0.75);
        QCOMPARE(nextSession.duckingVolumeRatio(), 0.4);
        QCOMPARE(nextSession.autoDuckEnabled(), true);
        QCOMPARE(nextSession.autoDuckThresholdDb(), -22.0);
        QCOMPARE(nextSession.autoDuckHoldMs(), 850);
        QCOMPARE(nextSession.autoNormalizeEnabled(), true);
        QCOMPARE(nextSession.targetLufs(), -16.0);
        QCOMPARE(nextSession.hotkeyScope(), static_cast<int>(SoundboardProjectController::Global));
        QCOMPARE(nextSession.sharedHotkeyMode(), static_cast<int>(SoundboardProjectController::CycleNext));
        QCOMPARE(nextSession.stopAllHotkey(), QString("Ctrl+Alt+S"));
        QCOMPARE(nextSession.searchHotkey(), QString("Ctrl+Shift+F"));

        // Loading a .caster file applies project settings WITHOUT overwriting QSettings defaults
        {
            SoundboardProjectController other;
            other.setPersistenceSuspended(true);
            other.setWindowWidth(1024);
            other.setDuckingVolumeRatio(0.15);
            other.setStopAllHotkey("F9");
            QVERIFY(other.saveProject(projectPath));
        }
        QVERIFY(nextSession.loadProject(projectPath));
        QCOMPARE(nextSession.windowWidth(), 1024);
        QCOMPARE(nextSession.duckingVolumeRatio(), 0.15);
        QCOMPARE(nextSession.stopAllHotkey(), QString("F9"));

        QVERIFY(nextSession.newProject());
        QCOMPARE(nextSession.windowWidth(), 1440);
        QCOMPARE(nextSession.duckingVolumeRatio(), 0.4);
        QCOMPARE(nextSession.stopAllHotkey(), QString("Ctrl+Alt+S"));

        // Project-file-only mode: disabling persistAppDefaults stops saving/loading app defaults
        nextSession.setPersistAppDefaults(false);
        nextSession.setWindowWidth(1600);
        nextSession.setStopAllHotkey("Ctrl+Alt+X");
        QVERIFY(nextSession.saveProject(projectPath));

        SoundboardProjectController projectOnlyRestart;
        QCOMPARE(projectOnlyRestart.persistAppDefaults(), false);
        QCOMPARE(projectOnlyRestart.windowWidth(), 1180);
        QCOMPARE(projectOnlyRestart.stopAllHotkey(), QString("Ctrl+Space"));

        // Explicitly loading the .caster project restores its project-file values
        QVERIFY(projectOnlyRestart.loadProject(projectPath));
        QCOMPARE(projectOnlyRestart.windowWidth(), 1600);
        QCOMPARE(projectOnlyRestart.stopAllHotkey(), QString("Ctrl+Alt+X"));

        // Explicit snapshot & reset actions work as expected
        projectOnlyRestart.saveCurrentSettingsAsDefaults();
        projectOnlyRestart.setPersistAppDefaults(true);
        QVERIFY(projectOnlyRestart.newProject());
        QCOMPARE(projectOnlyRestart.windowWidth(), 1600);
        QCOMPARE(projectOnlyRestart.stopAllHotkey(), QString("Ctrl+Alt+X"));

        projectOnlyRestart.resetSavedDefaults();
        QVERIFY(projectOnlyRestart.newProject());
        QCOMPARE(projectOnlyRestart.windowWidth(), 1180);
        QCOMPARE(projectOnlyRestart.stopAllHotkey(), QString("Ctrl+Space"));
    }

    void testVideoDecodeConfigAndPreference()
    {
        VideoDecodeProbeResult hwProbe;
        hwProbe.probed = true;
        hwProbe.hardwareSupported = true;
        hwProbe.isSoftwareAdapter = false;
        hwProbe.adapterName = QStringLiteral("NVIDIA GeForce RTX 4070");
        hwProbe.supportedCodecs = {QStringLiteral("H.264"), QStringLiteral("AV1")};
        hwProbe.reason = QStringLiteral("D3D11 hardware video decoding available (H.264, AV1)");

        const VideoDecodeStartupState hwActive = VideoDecodeConfig::resolveStartupState(true, hwProbe, false, QString());
        QCOMPARE(hwActive.activeModeTag, QStringLiteral("hardware"));
        QCOMPARE(hwActive.statusLabel, QStringLiteral("Hardware Active"));
        QCOMPARE(hwActive.activeUsingHardware, true);
        QVERIFY(hwActive.detailSummary.contains(QStringLiteral("NVIDIA GeForce RTX 4070")));

        VideoDecodeProbeResult swProbe;
        swProbe.probed = true;
        swProbe.hardwareSupported = false;
        swProbe.isSoftwareAdapter = true;
        swProbe.adapterName = QStringLiteral("Microsoft Basic Render Driver");
        swProbe.reason = QStringLiteral("Software/VM display adapter detected — using CPU decoding");

        const VideoDecodeStartupState swFallback = VideoDecodeConfig::resolveStartupState(true, swProbe, false, QString());
        QCOMPARE(swFallback.activeModeTag, QStringLiteral("software_fallback"));
        QCOMPARE(swFallback.statusLabel, QStringLiteral("Software Fallback"));
        QCOMPARE(swFallback.activeUsingHardware, false);
        QVERIFY(swFallback.detailSummary.contains(QStringLiteral("Microsoft Basic Render Driver")));

        const VideoDecodeStartupState swForced = VideoDecodeConfig::resolveStartupState(false, hwProbe, false, QString());
        QCOMPARE(swForced.activeModeTag, QStringLiteral("software_forced"));
        QCOMPARE(swForced.statusLabel, QStringLiteral("Software (Forced)"));
        QCOMPARE(swForced.activeUsingHardware, false);

        const VideoDecodeStartupState envHw = VideoDecodeConfig::resolveStartupState(false, swProbe, true, QStringLiteral("d3d11va"));
        QCOMPARE(envHw.activeModeTag, QStringLiteral("env_override"));
        QCOMPARE(envHw.statusLabel, QStringLiteral("Env Override"));
        QCOMPARE(envHw.activeUsingHardware, true);
        QVERIFY(envHw.detailSummary.contains(QStringLiteral("d3d11va")));

        const VideoDecodeStartupState envNone = VideoDecodeConfig::resolveStartupState(true, hwProbe, true, QStringLiteral("none"));
        QCOMPARE(envNone.activeModeTag, QStringLiteral("env_override"));
        QCOMPARE(envNone.statusLabel, QStringLiteral("Env Override"));
        QCOMPARE(envNone.activeUsingHardware, false);
        QVERIFY(envNone.detailSummary.contains(QStringLiteral("none")));

        // Preference defaults to true, persists false to QSettings, and reloads in a fresh controller
        {
            SoundboardProjectController p1;
            QCOMPARE(p1.hardwareVideoDecodingEnabled(), true);
            p1.setHardwareVideoDecodingEnabled(false);
            QCOMPARE(p1.hardwareVideoDecodingEnabled(), false);
        }
        {
            SoundboardProjectController p2;
            QCOMPARE(p2.hardwareVideoDecodingEnabled(), false);
            p2.setHardwareVideoDecodingEnabled(true);
            QCOMPARE(p2.hardwareVideoDecodingEnabled(), true);
        }
    }
};

QTEST_MAIN(TestProjectSerialization)
#include "test_project_serialization.moc"
