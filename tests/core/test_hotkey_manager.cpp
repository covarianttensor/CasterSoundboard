#include <QTest>
#include <QSignalSpy>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "TestSettingsIsolation.h"
#include "HotkeyManager.h"
#include "WaylandGlobalShortcuts.h"
#include "Win32GlobalHotkeys.h"
#include "SoundTileController.h"
#include "SoundboardProjectController.h"
#include "SoundboardGridModel.h"
#include "PttController.h"

class TestHotkeyManager : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_settingsDir;

private slots:
    void initTestCase()
    {
        QVERIFY(m_settingsDir.isValid());
        isolateTestSettings(m_settingsDir.path());
    }

    void init()
    {
        QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("CasterSoundboard"));
        s.clear();
        s.sync();
    }

    void testHotkeyDispatch()
    {
        HotkeyManager manager;
        SoundTileController tile;
        tile.setFilePath("/dummy/sound.wav");
        tile.setHotkey("Ctrl+Alt+1");

        manager.registerTile(&tile);

        QSignalSpy triggerSpy(&manager, &HotkeyManager::hotkeyTriggered);

        // Simulate Ctrl+Alt+1 press
        QKeyEvent matchEvent(QEvent::KeyPress, Qt::Key_1, Qt::ControlModifier | Qt::AltModifier);
        QVERIFY(manager.handleKeyEvent(&matchEvent));
        QCOMPARE(triggerSpy.count(), 1);

        // Simulate unrelated key press
        QKeyEvent unmatchEvent(QEvent::KeyPress, Qt::Key_2, Qt::ControlModifier | Qt::AltModifier);
        QVERIFY(!manager.handleKeyEvent(&unmatchEvent));
        QCOMPARE(triggerSpy.count(), 1);
    }

    void testMuteMode_Issue76()
    {
        HotkeyManager manager;
        SoundTileController tile;
        tile.setFilePath("/dummy/sound.wav");
        tile.setHotkey("P"); // single key

        manager.registerTile(&tile);

        QSignalSpy triggerSpy(&manager, &HotkeyManager::hotkeyTriggered);

        // Before mute: P triggers sound
        QKeyEvent keyP(QEvent::KeyPress, Qt::Key_P, Qt::NoModifier);
        QVERIFY(manager.handleKeyEvent(&keyP));
        QCOMPARE(triggerSpy.count(), 1);

        // Enable mute (typing mode)
        manager.setIsMuted(true);
        QCOMPARE(manager.isMuted(), true);

        // While muted: P must NOT trigger sound!
        QVERIFY(!manager.handleKeyEvent(&keyP));
        QCOMPARE(triggerSpy.count(), 1); // count unchanged!

        // Unmute: P triggers again
        manager.setIsMuted(false);
        QVERIFY(manager.handleKeyEvent(&keyP));
        QCOMPARE(triggerSpy.count(), 2);
    }

    void testMonitorProject()
    {
        SoundboardProjectController project;
        project.newProject();
        SoundboardGridModel *grid = project.tabModel()->currentGridModel();
        QVERIFY(grid != nullptr);

        SoundTileController *tile = grid->appendTile();
        tile->setHotkey("Ctrl+Alt+S");

        HotkeyManager manager;
        manager.monitorProject(&project);

        QSignalSpy triggerSpy(&manager, &HotkeyManager::hotkeyTriggered);

        QKeyEvent event(QEvent::KeyPress, Qt::Key_S, Qt::ControlModifier | Qt::AltModifier);
        QVERIFY(manager.handleKeyEvent(&event));
        QCOMPARE(triggerSpy.count(), 1);
    }

    void testKeySequenceFormatting()
    {
        HotkeyManager manager;
        QCOMPARE(manager.keySequenceToString(Qt::Key_P, Qt::NoModifier), QString("P"));
        QCOMPARE(manager.keySequenceToString(Qt::Key_1, Qt::ControlModifier | Qt::AltModifier), QString("Ctrl+Alt+1"));
        QCOMPARE(manager.keySequenceToString(Qt::Key_Space, Qt::NoModifier), QString("Space"));
        QCOMPARE(manager.keySequenceToString(Qt::Key_F5, Qt::NoModifier), QString("F5"));
        QCOMPARE(manager.keySequenceToString(Qt::Key_Control, Qt::ControlModifier), QString()); // modifier alone returns empty
        QCOMPARE(manager.modifiersToString(Qt::ControlModifier | Qt::AltModifier), QString("Ctrl+Alt+..."));
    }

    void testTabHotkeySwitching()
    {
        SoundboardProjectController project;
        project.newProject();
        project.tabModel()->renameTab(0, "Main");
        project.tabModel()->addTab("SFX");
        project.tabModel()->setTabHotkey(1, "F2");

        HotkeyManager manager;
        manager.monitorProject(&project);

        QSignalSpy tabSpy(&manager, &HotkeyManager::tabHotkeyTriggered);
        QCOMPARE(project.tabModel()->currentIndex(), 0);

        // Switch to Tab 1 via custom F2 hotkey
        QKeyEvent eventF2(QEvent::KeyPress, Qt::Key_F2, Qt::NoModifier);
        QVERIFY(manager.handleKeyEvent(&eventF2));
        QCOMPARE(project.tabModel()->currentIndex(), 1);
        QCOMPARE(tabSpy.count(), 1);

        // Switch back to Tab 0 via default Alt+1 hotkey
        QKeyEvent eventAlt1(QEvent::KeyPress, Qt::Key_1, Qt::AltModifier);
        QVERIFY(manager.handleKeyEvent(&eventAlt1));
        QCOMPARE(project.tabModel()->currentIndex(), 0);
        QCOMPARE(tabSpy.count(), 2);
    }

    void testBankModeTabScopedVsGlobal()
    {
        SoundboardProjectController project;
        project.newProject();
        project.tabModel()->renameTab(0, "Bank 1");
        SoundboardGridModel *g1 = project.tabModel()->gridModelAt(0);
        SoundTileController *t1 = g1->appendTile();
        t1->setHotkey("P");

        SoundboardGridModel *g2 = project.tabModel()->addTab("Bank 2");
        SoundTileController *t2 = g2->appendTile();
        t2->setHotkey("Q");

        HotkeyManager manager;
        manager.monitorProject(&project);

        QSignalSpy tileSpy(&manager, &HotkeyManager::hotkeyTriggered);

        // --- Mode B: TabScoped (Default) ---
        QCOMPARE(project.hotkeyScope(), static_cast<int>(SoundboardProjectController::TabScoped));
        project.tabModel()->setCurrentIndex(0); // Bank 1 active

        // Key P should fire t1 (on active Tab 0)
        QKeyEvent keyP(QEvent::KeyPress, Qt::Key_P, Qt::NoModifier);
        QVERIFY(manager.handleKeyEvent(&keyP));
        QCOMPARE(tileSpy.count(), 1);

        // Key Q should NOT fire t2 because t2 is on inactive Tab 1
        QKeyEvent keyQ(QEvent::KeyPress, Qt::Key_Q, Qt::NoModifier);
        QVERIFY(!manager.handleKeyEvent(&keyQ));
        QCOMPARE(tileSpy.count(), 1);

        // Switch to Bank 2 (Tab 1 active)
        project.tabModel()->setCurrentIndex(1);

        // Now Key P should NOT fire
        QVERIFY(!manager.handleKeyEvent(&keyP));
        QCOMPARE(tileSpy.count(), 1);

        // But Key Q SHOULD fire
        QVERIFY(manager.handleKeyEvent(&keyQ));
        QCOMPARE(tileSpy.count(), 2);

        // --- Mode A: Global Mode ---
        project.setHotkeyScope(SoundboardProjectController::Global);
        QCOMPARE(project.hotkeyScope(), static_cast<int>(SoundboardProjectController::Global));

        // In global mode, while Tab 1 is active, BOTH P (Tab 0) and Q (Tab 1) fire!
        QVERIFY(manager.handleKeyEvent(&keyP));
        QCOMPARE(tileSpy.count(), 3);

        QVERIFY(manager.handleKeyEvent(&keyQ));
        QCOMPARE(tileSpy.count(), 4);
    }

    void testGlobalActionShortcuts()
    {
        SoundboardProjectController project;
        project.newProject();

        HotkeyManager manager;
        manager.monitorProject(&project);

        QSignalSpy stopAllSpy(&manager, &HotkeyManager::stopAllTriggered);
        QSignalSpy duckingSpy(&manager, &HotkeyManager::duckingTriggered);

        // 1. Defaults: Ctrl+Space = Stop All, Ctrl+D = Toggle Ducking
        QCOMPARE(project.stopAllHotkey(), QString("Ctrl+Space"));
        QCOMPARE(project.duckingHotkey(), QString("Ctrl+D"));

        QCOMPARE(project.isDuckingActive(), false);

        // Bare Space should NOT trigger Stop All by default (safe while typing)
        QKeyEvent bareSpaceKey(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
        QVERIFY(!manager.handleKeyEvent(&bareSpaceKey));
        QCOMPARE(stopAllSpy.count(), 0);

        // Press Ctrl+Space -> triggers stop all
        QKeyEvent spaceKey(QEvent::KeyPress, Qt::Key_Space, Qt::ControlModifier);
        QVERIFY(manager.handleKeyEvent(&spaceKey));
        QCOMPARE(stopAllSpy.count(), 1);

        // Press Ctrl+D -> triggers ducking toggle
        QKeyEvent duckKey(QEvent::KeyPress, Qt::Key_D, Qt::ControlModifier);
        QVERIFY(manager.handleKeyEvent(&duckKey));
        QCOMPARE(duckingSpy.count(), 1);
        QCOMPARE(project.isDuckingActive(), true);

        // Press Ctrl+D again -> un-ducks
        QVERIFY(manager.handleKeyEvent(&duckKey));
        QCOMPARE(duckingSpy.count(), 2);
        QCOMPARE(project.isDuckingActive(), false);

        // 2. Custom hotkeys: Stop All = F12, Ducking = Ctrl+Alt+K
        project.setStopAllHotkey("F12");
        project.setDuckingHotkey("Ctrl+Alt+K");

        // Old keys should not trigger anymore
        QVERIFY(!manager.handleKeyEvent(&spaceKey));
        QCOMPARE(stopAllSpy.count(), 1);
        QVERIFY(!manager.handleKeyEvent(&duckKey));
        QCOMPARE(duckingSpy.count(), 2);

        // New keys should trigger
        QKeyEvent f12Key(QEvent::KeyPress, Qt::Key_F12, Qt::NoModifier);
        QVERIFY(manager.handleKeyEvent(&f12Key));
        QCOMPARE(stopAllSpy.count(), 2);

        QKeyEvent customDuckKey(QEvent::KeyPress, Qt::Key_K, Qt::ControlModifier | Qt::AltModifier);
        QVERIFY(manager.handleKeyEvent(&customDuckKey));
        QCOMPARE(duckingSpy.count(), 3);
        QCOMPARE(project.isDuckingActive(), true);

        // 3. Muted mode (Issue #76) should mute global action shortcuts too
        manager.setIsMuted(true);
        QVERIFY(!manager.handleKeyEvent(&f12Key));
        QCOMPARE(stopAllSpy.count(), 2);
        QVERIFY(!manager.handleKeyEvent(&customDuckKey));
        QCOMPARE(duckingSpy.count(), 3);

        manager.setIsMuted(false);
        QVERIFY(manager.handleKeyEvent(&f12Key));
        QCOMPARE(stopAllSpy.count(), 3);

        // 4. Cleared hotkeys should not trigger
        project.setStopAllHotkey("");
        QVERIFY(!manager.handleKeyEvent(&f12Key));
        QCOMPARE(stopAllSpy.count(), 3);
    }

    void testSelfTransmittingKeySuppression()
    {
        SoundboardProjectController project;
        HotkeyManager manager;
        manager.monitorProject(&project);

        SoundTileController tile;
        tile.setFilePath("/dummy/sound.wav");
        tile.setHotkey("V");

        manager.registerTile(&tile);

        QSignalSpy triggerSpy(&manager, &HotkeyManager::hotkeyTriggered);

        // Physical V press triggers tile
        QKeyEvent keyV(QEvent::KeyPress, Qt::Key_V, Qt::NoModifier);
        QVERIFY(manager.handleKeyEvent(&keyV));
        QCOMPARE(triggerSpy.count(), 1);

        // Active transmission suppresses hotkey re-trigger
        PttController *ptt = project.pttController();
        QVERIFY(ptt != nullptr);
        ptt->testTriggerKey("KEY_V", 1000);
        QVERIFY(ptt->isTransmittingKey("KEY_V"));

        QVERIFY(!manager.handleKeyEvent(&keyV));
        QCOMPARE(triggerSpy.count(), 1);

        ptt->stopAll();
        QVERIFY(!ptt->isTransmitting());

        QVERIFY(manager.handleKeyEvent(&keyV));
        QCOMPARE(triggerSpy.count(), 2);
    }

    void testKeyCapturePriorityOverHotkeys_Issue28()
    {
        SoundboardProjectController project;
        HotkeyManager manager;
        manager.monitorProject(&project);

        SoundTileController tile;
        tile.setFilePath("/dummy/sound.wav");
        tile.setHotkey("M");
        manager.registerTile(&tile);

        QSignalSpy tileSpy(&manager, &HotkeyManager::hotkeyTriggered);
        QSignalSpy stopAllSpy(&manager, &HotkeyManager::stopAllTriggered);

        QKeyEvent keyM(QEvent::KeyPress, Qt::Key_M, Qt::NoModifier);
        QKeyEvent keySpace(QEvent::KeyPress, Qt::Key_Space, Qt::ControlModifier);

        // 1. Normal state: M triggers tile, Ctrl+Space triggers Stop All
        QVERIFY(!manager.isMuted());
        QVERIFY(!manager.isCapturingKey());

        QVERIFY(manager.handleKeyEvent(&keyM));
        QCOMPARE(tileSpy.count(), 1);

        QVERIFY(manager.handleKeyEvent(&keySpace));
        QCOMPARE(stopAllSpy.count(), 1);

        // 2. Active key capture: Must NOT consume M or Space, leaving them for the capture control
        manager.setIsCapturingKey(true);
        QVERIFY(manager.isCapturingKey());

        QVERIFY(!manager.handleKeyEvent(&keyM));
        QCOMPARE(tileSpy.count(), 1); // Not consumed or triggered

        QVERIFY(!manager.handleKeyEvent(&keySpace));
        QCOMPARE(stopAllSpy.count(), 1); // Not consumed or triggered

        // 3. Capture ended: Hotkeys resume normal operation, prior mute state preserved
        manager.setIsCapturingKey(false);
        QVERIFY(!manager.isCapturingKey());
        QVERIFY(!manager.isMuted());

        QVERIFY(manager.handleKeyEvent(&keyM));
        QCOMPARE(tileSpy.count(), 2);

        QVERIFY(manager.handleKeyEvent(&keySpace));
        QCOMPARE(stopAllSpy.count(), 2);

        // 4. Test coordination via project PTT controller
        PttController *ptt = project.pttController();
        QVERIFY(ptt != nullptr);
        ptt->setIsCapturingKey(true);
        QVERIFY(manager.isCapturingKey());

        QVERIFY(!manager.handleKeyEvent(&keyM));
        QCOMPARE(tileSpy.count(), 2);

        ptt->setIsCapturingKey(false);
        QVERIFY(!manager.isCapturingKey());
        QVERIFY(manager.handleKeyEvent(&keyM));
        QCOMPARE(tileSpy.count(), 3);
    }

    void testXdgTriggerTranslation()
    {
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("Ctrl+Shift+A"), QString("CTRL+SHIFT+a"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("Ctrl+Alt+1"), QString("CTRL+ALT+1"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("Meta+P"), QString("LOGO+p"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("Ctrl+Space"), QString("CTRL+space"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("Space"), QString("space"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("F13"), QString("F13"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("F24"), QString("F24"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("Ctrl+D"), QString("CTRL+d"));
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger(""), QString());
        QCOMPARE(WaylandGlobalShortcuts::keyStringToXdgTrigger("   "), QString());
    }

    void testBuildWaylandShortcutSpecs()
    {
        SoundboardProjectController project;
        project.newProject();
        project.tabModel()->renameTab(0, "SFX");
        SoundboardGridModel *g1 = project.tabModel()->gridModelAt(0);
        SoundTileController *t1 = g1->appendTile();
        t1->setDisplayName("Airhorn");
        t1->setFilePath("/dummy/airhorn.wav");
        t1->setHotkey("F13");

        SoundTileController *t2 = g1->appendTile();
        t2->setDisplayName("Rimshot");
        t2->setFilePath("/dummy/rimshot.wav");
        // No in-app hotkey — should still be exported so user can bind in KDE Shortcuts

        // Blank tile with no media and no hotkey should be skipped
        g1->appendTile();

        SoundboardGridModel *g2 = project.tabModel()->addTab("Music");
        project.tabModel()->setTabHotkey(1, "F2");

        // Second tile on Tab 2 reusing F13 (valid in Bank Mode): should still be exported,
        // but its preferredTrigger should be left empty so KDE doesn't flag a default conflict.
        SoundTileController *t3 = g2->appendTile();
        t3->setDisplayName("Boss Theme");
        t3->setFilePath("/dummy/boss.wav");
        t3->setHotkey("F13");

        // Without Bank Slots
        const auto specs = WaylandGlobalShortcuts::buildShortcutSpecs(&project, false);
        QStringList ids;
        QMap<QString, QString> triggers;
        for (const auto &s : specs) {
            ids << s.id;
            triggers.insert(s.id, s.preferredTrigger);
        }

        QVERIFY(ids.contains("stop_all"));
        QCOMPARE(triggers.value("stop_all"), QString("CTRL+space"));
        QVERIFY(ids.contains("toggle_ducking"));
        QCOMPARE(triggers.value("toggle_ducking"), QString("CTRL+d"));
        QVERIFY(ids.contains("toggle_mute_hotkeys"));
        QVERIFY(ids.contains("switch_tab_2"));
        QCOMPARE(triggers.value("switch_tab_2"), QString("F2"));
        QVERIFY(ids.contains(WaylandGlobalShortcuts::tileShortcutId(t1->id())));
        QCOMPARE(triggers.value(WaylandGlobalShortcuts::tileShortcutId(t1->id())), QString("F13"));
        QVERIFY(ids.contains(WaylandGlobalShortcuts::tileShortcutId(t2->id())));
        QVERIFY(ids.contains(WaylandGlobalShortcuts::tileShortcutId(t3->id())));
        QCOMPARE(triggers.value(WaylandGlobalShortcuts::tileShortcutId(t3->id())), QString());
        QVERIFY(!ids.contains("bank_slot_1"));

        // With Bank Slots enabled
        const auto bankSpecs = WaylandGlobalShortcuts::buildShortcutSpecs(&project, true);
        QStringList bankIds;
        for (const auto &s : bankSpecs) {
            bankIds << s.id;
        }
        QVERIFY(bankIds.contains("bank_slot_1"));
        QVERIFY(bankIds.contains("bank_slot_12"));
    }

    void testPortalShortcutDispatch()
    {
        SoundboardProjectController project;
        project.newProject();
        project.tabModel()->renameTab(0, "Bank 1");
        SoundboardGridModel *g1 = project.tabModel()->gridModelAt(0);
        SoundTileController *t1 = g1->appendTile();
        t1->setFilePath("/dummy/one.wav");
        t1->setHotkey("F13");

        SoundboardGridModel *g2 = project.tabModel()->addTab("Bank 2");
        SoundTileController *t2 = g2->appendTile();
        t2->setFilePath("/dummy/two.wav");
        t2->setHotkey("F14");

        HotkeyManager manager;
        manager.monitorProject(&project);

        QSignalSpy tileSpy(&manager, &HotkeyManager::hotkeyTriggered);
        QSignalSpy tabSpy(&manager, &HotkeyManager::tabHotkeyTriggered);
        QSignalSpy stopAllSpy(&manager, &HotkeyManager::stopAllTriggered);
        QSignalSpy duckingSpy(&manager, &HotkeyManager::duckingTriggered);

        // 1. Trigger core actions via portal
        QVERIFY(manager.handlePortalShortcut("stop_all"));
        QCOMPARE(stopAllSpy.count(), 1);

        QVERIFY(manager.handlePortalShortcut("toggle_ducking"));
        QCOMPARE(duckingSpy.count(), 1);
        QCOMPARE(project.isDuckingActive(), true);

        // 2. Trigger tile by UUID even on an inactive tab
        project.tabModel()->setCurrentIndex(0);
        QVERIFY(manager.handlePortalShortcut(WaylandGlobalShortcuts::tileShortcutId(t2->id())));
        QCOMPARE(tileSpy.count(), 1);
        QCOMPARE(tileSpy.takeFirst().at(0).value<SoundTileController*>(), t2);

        // 3. Bank slot triggers tile 0 of currently active tab
        QVERIFY(manager.handlePortalShortcut("bank_slot_1"));
        QCOMPARE(tileSpy.count(), 1);
        QCOMPARE(tileSpy.takeFirst().at(0).value<SoundTileController*>(), t1);

        // 4. Duplicate local KeyPress right after portal trigger for the same tile is suppressed
        QKeyEvent dupF13(QEvent::KeyPress, Qt::Key_F13, Qt::NoModifier);
        QVERIFY(manager.handleKeyEvent(&dupF13));
        QCOMPARE(tileSpy.count(), 0); // Consumed without double-firing!

        // 5. Tab switch via portal, then bank_slot_1 triggers Bank 2's tile
        QVERIFY(manager.handlePortalShortcut("switch_tab_2"));
        QCOMPARE(project.tabModel()->currentIndex(), 1);
        QCOMPARE(tabSpy.count(), 1);

        QVERIFY(manager.handlePortalShortcut("bank_slot_1"));
        QCOMPARE(tileSpy.count(), 1);
        QCOMPARE(tileSpy.takeFirst().at(0).value<SoundTileController*>(), t2);

        // 6. Mute suppresses portal tiles/actions, but toggle_mute_hotkeys still unmutes globally
        QVERIFY(manager.handlePortalShortcut("toggle_mute_hotkeys"));
        QVERIFY(manager.isMuted());
        QVERIFY(!manager.handlePortalShortcut("stop_all"));
        QCOMPARE(stopAllSpy.count(), 1);
        QVERIFY(!manager.handlePortalShortcut(WaylandGlobalShortcuts::tileShortcutId(t1->id())));
        QCOMPARE(tileSpy.count(), 0);

        QVERIFY(manager.handlePortalShortcut("toggle_mute_hotkeys"));
        QVERIFY(!manager.isMuted());
        QVERIFY(manager.handlePortalShortcut("stop_all"));
        QCOMPARE(stopAllSpy.count(), 2);

        // 7. Key capture blocks portal shortcuts
        manager.setIsCapturingKey(true);
        QVERIFY(!manager.handlePortalShortcut("stop_all"));
        QCOMPARE(stopAllSpy.count(), 2);
        manager.setIsCapturingKey(false);
    }

    void testWaylandPttConflictAndSelfTriggerSuppression()
    {
        // 1. Trigger-to-uinput strict matching
        QVERIFY(WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("V", "KEY_V"));
        QVERIFY(WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("Space", "KEY_SPACE"));
        QVERIFY(WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("F13", "KEY_F13"));
        QVERIFY(WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("Ctrl+V, V", "KEY_V"));
        QVERIFY(!WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("Ctrl+V", "KEY_V"));
        QVERIFY(!WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("Alt+Space", "KEY_SPACE"));
        QVERIFY(!WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("F14", "KEY_F13"));
        QVERIFY(!WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey("MediaPlay", "KEY_V")); // Must NOT fall back to KEY_V!

        // 2. Conflict detection against active PTT profiles
        SoundboardProjectController project;
        project.newProject();
        PttController *ptt = project.pttController();
        QVERIFY(ptt != nullptr);

        int idx = ptt->addProfile("Discord PTT"); // defaults to ModePushToTalk + KEY_V
        QVERIFY(idx >= 0);

        QVariantList bound;
        bound.append(QVariantMap{{"id", "tile_1"}, {"description", "Play: Airhorn"}, {"trigger", "V"}});
        bound.append(QVariantMap{{"id", "toggle_mute_hotkeys"}, {"description", "Mute / Unmute Hotkeys"}, {"trigger", "Ctrl+M"}});
        bound.append(QVariantMap{{"id", "stop_all"}, {"description", "Stop All Sounds (Panic)"}, {"trigger", "F13"}});

        const QStringList conflicts = WaylandGlobalShortcuts::detectPttConflicts(&project, bound);
        QCOMPARE(conflicts.size(), 1);
        QVERIFY(conflicts.first().contains("Discord PTT"));
        QVERIFY(conflicts.first().contains("Play: Airhorn"));

        // ModeNone profile produces zero conflicts
        QVariantMap disabledProf = ptt->getProfile(idx);
        disabledProf["mode"] = 0; // Ptt::ModeNone
        ptt->setProfile(idx, disabledProf);
        QVERIFY(WaylandGlobalShortcuts::detectPttConflicts(&project, bound).isEmpty());

        // 3. Runtime self-trigger loop suppression during active /dev/uinput transmission
        HotkeyManager manager;
        manager.monitorProject(&project);
        SoundTileController *tile = project.tabModel()->currentGridModel()->appendTile();
        tile->setFilePath("/dummy/airhorn.wav");

        QSignalSpy tileSpy(&manager, &HotkeyManager::hotkeyTriggered);
        QSignalSpy stopAllSpy(&manager, &HotkeyManager::stopAllTriggered);

        ptt->testTriggerKey("KEY_V", 1000);
        QVERIFY(ptt->isTransmittingKey("KEY_V"));

        // Portal shortcut whose trigger is "V" is suppressed while KEY_V is transmitting
        QVERIFY(!manager.handlePortalShortcut(WaylandGlobalShortcuts::tileShortcutId(tile->id()), "V"));
        QCOMPARE(tileSpy.count(), 0);

        // Unrelated portal shortcut ("F13") still works while KEY_V is transmitting
        QVERIFY(manager.handlePortalShortcut("stop_all", "F13"));
        QCOMPARE(stopAllSpy.count(), 1); // note: stopAll also stops PTT transmission

        QVERIFY(!ptt->isTransmitting());

        // Once transmission ends, "V" triggers normally again
        QVERIFY(manager.handlePortalShortcut(WaylandGlobalShortcuts::tileShortcutId(tile->id()), "V"));
        QCOMPARE(tileSpy.count(), 1);
    }

    void testSharedHotkeyModes()
    {
        SoundboardProjectController project;
        project.newProject();
        SoundboardGridModel *grid = project.tabModel()->gridModelAt(0);
        QVERIFY(grid != nullptr);

        SoundTileController *t1 = grid->appendTile();
        SoundTileController *t2 = grid->appendTile();
        SoundTileController *t3 = grid->appendTile();
        t1->setDisplayName("One");
        t2->setDisplayName("Two");
        t3->setDisplayName("Three");
        t1->setHotkey("K");
        t2->setHotkey("K");
        t3->setHotkey("K");

        HotkeyManager manager;
        manager.monitorProject(&project);
        QSignalSpy tileSpy(&manager, &HotkeyManager::hotkeyTriggered);
        QKeyEvent keyK(QEvent::KeyPress, Qt::Key_K, Qt::NoModifier);

        // 1. FirstMatch (Default)
        QCOMPARE(project.sharedHotkeyMode(), static_cast<int>(SoundboardProjectController::FirstMatch));
        QVERIFY(manager.handleKeyEvent(&keyK));
        QVERIFY(manager.handleKeyEvent(&keyK));
        QCOMPARE(tileSpy.count(), 2);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(0).at(0)), t1);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(1).at(0)), t1);
        tileSpy.clear();

        // 2. CycleNext (Round-Robin: t1 -> t2 -> t3 -> t1)
        project.setSharedHotkeyMode(SoundboardProjectController::CycleNext);
        QVERIFY(manager.handleKeyEvent(&keyK));
        QVERIFY(manager.handleKeyEvent(&keyK));
        QVERIFY(manager.handleKeyEvent(&keyK));
        QVERIFY(manager.handleKeyEvent(&keyK));
        QCOMPARE(tileSpy.count(), 4);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(0).at(0)), t1);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(1).at(0)), t2);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(2).at(0)), t3);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(3).at(0)), t1);
        tileSpy.clear();

        // 3. PlayRandom (valid candidate on every trigger, never repeats immediately with >1 tile)
        project.setSharedHotkeyMode(SoundboardProjectController::PlayRandom);
        SoundTileController *prevTile = nullptr;
        QSet<SoundTileController*> seen;
        for (int i = 0; i < 12; ++i) {
            QVERIFY(manager.handleKeyEvent(&keyK));
            SoundTileController *cur = qvariant_cast<SoundTileController*>(tileSpy.last().at(0));
            QVERIFY(cur == t1 || cur == t2 || cur == t3);
            QVERIFY(cur != prevTile);
            prevTile = cur;
            seen.insert(cur);
        }
        QCOMPARE(tileSpy.count(), 12);
        QVERIFY(seen.size() >= 2);
        tileSpy.clear();

        // 4. PlayAll (triggers all 3 matching tiles simultaneously)
        project.setSharedHotkeyMode(SoundboardProjectController::PlayAll);
        QVERIFY(manager.handleKeyEvent(&keyK));
        QCOMPARE(tileSpy.count(), 3);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(0).at(0)), t1);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(1).at(0)), t2);
        QCOMPARE(qvariant_cast<SoundTileController*>(tileSpy.at(2).at(0)), t3);
    }

    void testHyprlandAutoSyncDefaultsAndPersistence()
    {
        QCOMPARE(WaylandGlobalShortcuts::shouldAutoSyncForEnvironment(QStringLiteral("Hyprland"), QString()), true);
        QCOMPARE(WaylandGlobalShortcuts::shouldAutoSyncForEnvironment(QStringLiteral("wlroots"), QStringLiteral("sig123")), true);
        QCOMPARE(WaylandGlobalShortcuts::shouldAutoSyncForEnvironment(QStringLiteral("KDE"), QString()), false);
        QCOMPARE(WaylandGlobalShortcuts::shouldAutoSyncForEnvironment(QStringLiteral("GNOME"), QString()), false);

        {
            WaylandGlobalShortcuts wl;
            wl.setAutoSyncOnLoad(true);
            QCOMPARE(wl.autoSyncOnLoad(), true);
        }
        {
            WaylandGlobalShortcuts reloaded;
            QCOMPARE(reloaded.autoSyncOnLoad(), true);
            reloaded.setAutoSyncOnLoad(false);
            QCOMPARE(reloaded.autoSyncOnLoad(), false);
        }
        {
            WaylandGlobalShortcuts reloadedOff;
            QCOMPARE(reloadedOff.autoSyncOnLoad(), false);
        }
    }

    void testBuildWaylandShortcutSpecsPreservesAllHotkeyedTiles()
    {
        SoundboardProjectController project;
        project.newProject();
        SoundboardGridModel *grid = project.tabModel()->gridModelAt(0);
        QVERIFY(grid != nullptr);

        QStringList expectedHotkeyedIds;
        for (int i = 0; i < 70; ++i) {
            SoundTileController *t = grid->appendTile();
            t->setDisplayName(QStringLiteral("KeyTile %1").arg(i));
            t->setFilePath(QStringLiteral("/dummy/key_%1.wav").arg(i));
            const QString hk = (i < 35)
                ? QStringLiteral("F%1").arg(i + 1)
                : QStringLiteral("Ctrl+F%1").arg(i - 34);
            t->setHotkey(hk);
            expectedHotkeyedIds.append(WaylandGlobalShortcuts::tileShortcutId(t->id()));
        }

        QStringList unhotkeyedIds;
        for (int i = 0; i < 10; ++i) {
            SoundTileController *t = grid->appendTile();
            t->setDisplayName(QStringLiteral("PlainTile %1").arg(i));
            t->setFilePath(QStringLiteral("/dummy/plain_%1.wav").arg(i));
            unhotkeyedIds.append(WaylandGlobalShortcuts::tileShortcutId(t->id()));
        }

        const auto specs = WaylandGlobalShortcuts::buildShortcutSpecs(&project, false);
        QSet<QString> specIds;
        for (const auto &s : specs) {
            specIds.insert(s.id);
        }

        for (const QString &id : expectedHotkeyedIds) {
            QVERIFY2(specIds.contains(id), qPrintable(QStringLiteral("Missing hotkeyed tile shortcut: ") + id));
        }
        for (const QString &id : unhotkeyedIds) {
            QVERIFY2(!specIds.contains(id), qPrintable(QStringLiteral("Unexpected un-hotkeyed tile beyond cap: ") + id));
        }
    }

    void testWin32GlobalHotkeysConversionsAndDispatch()
    {
        // VK <-> Qt key round-trips
        QCOMPARE(Win32GlobalHotkeys::vkToQtKey('A'), static_cast<int>(Qt::Key_A));
        QCOMPARE(Win32GlobalHotkeys::qtKeyToVk(Qt::Key_A), static_cast<quint32>('A'));
        QCOMPARE(Win32GlobalHotkeys::vkToQtKey(0x70), static_cast<int>(Qt::Key_F1));
        QCOMPARE(Win32GlobalHotkeys::qtKeyToVk(Qt::Key_F1), 0x70u);
        QCOMPARE(Win32GlobalHotkeys::vkToQtKey(0x7C), static_cast<int>(Qt::Key_F13));
        QCOMPARE(Win32GlobalHotkeys::qtKeyToVk(Qt::Key_F13), 0x7Cu);
        QCOMPARE(Win32GlobalHotkeys::vkToQtKey(0x20), static_cast<int>(Qt::Key_Space));
        QCOMPARE(Win32GlobalHotkeys::qtKeyToVk(Qt::Key_Space), 0x20u);

        // QKeySequence <-> packed combo round-trip
        const QKeySequence ctrlShiftF13(QStringLiteral("Ctrl+Shift+F13"));
        const quint64 packed = Win32GlobalHotkeys::keySequenceToWin32Combo(ctrlShiftF13);
        QVERIFY(packed != 0);
        QCOMPARE(packed, Win32GlobalHotkeys::packCombo(0x7Cu, Win32GlobalHotkeys::kModCtrl | Win32GlobalHotkeys::kModShift));
        QCOMPARE(Win32GlobalHotkeys::win32ComboToKeySequence(0x7Cu, Win32GlobalHotkeys::kModCtrl | Win32GlobalHotkeys::kModShift), ctrlShiftF13);
        QCOMPARE(Win32GlobalHotkeys::keySequenceToWin32Combo(QKeySequence()), quint64(0));

        // HotkeyManager::handleGlobalKeySequence dispatches tile & unmutes via muteHotkeysHotkey
        SoundboardProjectController project;
        SoundboardGridModel *grid = project.tabModel()->gridModelAt(0);
        SoundTileController *tile = grid->appendTile();
        tile->setFilePath(QStringLiteral("/dummy/win_global.wav"));
        tile->setHotkey(QStringLiteral("F13"));
        project.setMuteHotkeysHotkey(QStringLiteral("Ctrl+M"));

        HotkeyManager manager;
        manager.monitorProject(&project);
        QVERIFY(manager.activeGlobalKeySequences().contains(QKeySequence(QStringLiteral("F13"))));
        QVERIFY(manager.activeGlobalKeySequences().contains(QKeySequence(QStringLiteral("Ctrl+M"))));

        QSignalSpy tileSpy(&manager, &HotkeyManager::hotkeyTriggered);
        QVERIFY(manager.handleGlobalKeySequence(QKeySequence(QStringLiteral("F13"))));
        QCOMPARE(tileSpy.count(), 1);

        // Mute via global hotkey blocks tiles, but pressing mute hotkey again unmutes
        QVERIFY(manager.handleGlobalKeySequence(QKeySequence(QStringLiteral("Ctrl+M"))));
        QCOMPARE(manager.isMuted(), true);
        QVERIFY(!manager.handleGlobalKeySequence(QKeySequence(QStringLiteral("F13"))));
        QCOMPARE(tileSpy.count(), 1);
        QVERIFY(manager.handleGlobalKeySequence(QKeySequence(QStringLiteral("Ctrl+M"))));
        QCOMPARE(manager.isMuted(), false);
        QVERIFY(manager.handleGlobalKeySequence(QKeySequence(QStringLiteral("F13"))));
        QCOMPARE(tileSpy.count(), 2);

        // Win32GlobalHotkeys tracks watched combos from HotkeyManager
        Win32GlobalHotkeys hook;
        hook.setHotkeyManager(&manager);
        QVERIFY(hook.registeredCount() >= 2);
    }
};

QTEST_MAIN(TestHotkeyManager)
#include "test_hotkey_manager.moc"
