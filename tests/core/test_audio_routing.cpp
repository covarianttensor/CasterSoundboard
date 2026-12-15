#include <QTest>
#include <QSignalSpy>
#include <QCoreApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "AudioRoutingController.h"
#include "SoundboardProjectController.h"

class TestAudioRouting : public QObject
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

    void testInitialState()
    {
        AudioRoutingController audio;
        QCOMPARE(audio.isRouting(), false);
        QVERIFY(!audio.statusMessage().isEmpty());
        QVERIFY(!audio.diagnosticsLog().isEmpty());

        QStringList inputs = audio.inputDevices();
        QVERIFY(!inputs.isEmpty());
        QVERIFY(inputs.contains(tr("None / Disconnected")));

        QStringList outputs = audio.outputDevices();
        QVERIFY(!outputs.isEmpty());
        QVERIFY(outputs.contains(tr("Default System Output")));

        QStringList recoveries = audio.recoveryDevices();
        QVERIFY(!recoveries.isEmpty());
        QVERIFY(recoveries.contains(tr("Choose a device to enable or reset...")));

        QVERIFY(!audio.virtualMicName().isEmpty());
    }

    void testConfigurationSetters()
    {
        AudioRoutingController audio;
        QSignalSpy configSpy(&audio, &AudioRoutingController::configurationChanged);

        bool initialMix = audio.mixMicrophone();
        audio.setMixMicrophone(!initialMix);
        QCOMPARE(audio.mixMicrophone(), !initialMix);
        QCOMPARE(configSpy.count(), 1);

        bool initialMon = audio.monitorSoundboard();
        audio.setMonitorSoundboard(!initialMon);
        QCOMPARE(audio.monitorSoundboard(), !initialMon);
        QCOMPARE(configSpy.count(), 2);

        bool initialDef = audio.useAsDefaultInput();
        audio.setUseAsDefaultInput(!initialDef);
        QCOMPARE(audio.useAsDefaultInput(), !initialDef);
        QCOMPARE(configSpy.count(), 3);

        audio.setVirtualMicName("Custom_Podcaster_Mic");
        QCOMPARE(audio.virtualMicName(), QString("Custom_Podcaster_Mic"));
        QCOMPARE(configSpy.count(), 4);

        audio.setSelectedMicrophone("CustomMicLabel");
        QCOMPARE(audio.selectedMicrophone(), QString("CustomMicLabel"));
        QCOMPARE(configSpy.count(), 5);

        audio.setSelectedSystemOutput("CustomSysOut");
        QCOMPARE(audio.selectedSystemOutput(), QString("CustomSysOut"));
        QCOMPARE(configSpy.count(), 6);

        audio.setSelectedMonitorOutput("CustomMonOut");
        QCOMPARE(audio.selectedMonitorOutput(), QString("CustomMonOut"));
        QCOMPARE(configSpy.count(), 7);
    }

    void testRecoveryDeviceSelection()
    {
        AudioRoutingController audio;
        QVERIFY(!audio.recoveryDevices().isEmpty());
        QString initial = audio.selectedRecoveryDevice();
        QCOMPARE(initial, tr("Choose a device to enable or reset..."));

        QSignalSpy recSpy(&audio, &AudioRoutingController::selectedRecoveryDeviceChanged);
        audio.setSelectedRecoveryDevice("Virtual Recovery Device");
        QCOMPARE(audio.selectedRecoveryDevice(), QString("Virtual Recovery Device"));
        QVERIFY(recSpy.count() >= 1);
    }

    void testApplyAndStopSharingSafe()
    {
        SoundboardProjectController project;
        AudioRoutingController audio;
        audio.setProjectController(&project);

        audio.setSelectedSystemOutput(tr("Default System Output"));
        audio.apply();
        QVERIFY(!audio.statusMessage().isEmpty());
        audio.stopSharing();
        QVERIFY(!audio.statusMessage().isEmpty());
    }

    void testDirectPlaybackPreservedAcrossManagedRouting()
    {
        SoundboardProjectController project;
        project.setOutputDeviceName(QStringLiteral("Custom USB Headphones"));
        QCOMPARE(project.outputDeviceName(), QStringLiteral("Custom USB Headphones"));
        QCOMPARE(project.toJson()["audio"].toObject()["outputDevice"].toString(),
                 QStringLiteral("Custom USB Headphones"));

        // Enabling managed virtual routing must not overwrite the configured Direct Playback Output
        // or serialize the temporary managed sink into the project JSON.
        project.setManagedRoutingSinkName(QStringLiteral("SoundboardSink"));
        QCOMPARE(project.managedRoutingSinkName(), QStringLiteral("SoundboardSink"));
        QCOMPARE(project.outputDeviceName(), QStringLiteral("Custom USB Headphones"));
        QCOMPARE(project.toJson()["audio"].toObject()["outputDevice"].toString(),
                 QStringLiteral("Custom USB Headphones"));

        // Disabling managed virtual routing clears the override while preserving the user's choice.
        project.setManagedRoutingSinkName(QString());
        QVERIFY(project.managedRoutingSinkName().isEmpty());
        QCOMPARE(project.outputDeviceName(), QStringLiteral("Custom USB Headphones"));
    }

    void testMonitorMixerAndQuickMutes()
    {
        AudioRoutingController audio;
        audio.setMonitorVolume(1.0);
        audio.setMicMixVolume(1.0);
        audio.setSfxToMicVolume(1.0);
        QSignalSpy mixerSpy(&audio, &AudioRoutingController::mixerChanged);

        // Monitor volume clamps smoothly to [0.0, 1.5]
        audio.setMonitorVolume(0.75);
        QCOMPARE(audio.monitorVolume(), 0.75);
        audio.setMonitorVolume(2.4);
        QCOMPARE(audio.monitorVolume(), 1.5);
        audio.setMonitorVolume(-0.3);
        QCOMPARE(audio.monitorVolume(), 0.0);

        const bool initMonMute = audio.monitorMuted();
        audio.toggleMonitorMuted();
        QCOMPARE(audio.monitorMuted(), !initMonMute);
        audio.toggleMonitorMuted();
        QCOMPARE(audio.monitorMuted(), initMonMute);

        const bool initMicMute = audio.micPassthroughMuted();
        audio.toggleMicPassthroughMuted();
        QCOMPARE(audio.micPassthroughMuted(), !initMicMute);
        audio.toggleMicPassthroughMuted();
        QCOMPARE(audio.micPassthroughMuted(), initMicMute);

        // Mic mix & SFX-to-mic independent volumes & mutes
        audio.setMicMixVolume(1.3);
        QCOMPARE(audio.micMixVolume(), 1.3);
        audio.setMicMixVolume(2.0);
        QCOMPARE(audio.micMixVolume(), 1.5);
        audio.setMicMixVolume(-0.2);
        QCOMPARE(audio.micMixVolume(), 0.0);

        audio.setSfxToMicVolume(0.6);
        QCOMPARE(audio.sfxToMicVolume(), 0.6);
        audio.setSfxToMicVolume(3.0);
        QCOMPARE(audio.sfxToMicVolume(), 1.5);
        audio.setSfxToMicVolume(-1.0);
        QCOMPARE(audio.sfxToMicVolume(), 0.0);

        const bool initSfxMute = audio.sfxToMicMuted();
        audio.toggleSfxToMicMuted();
        QCOMPARE(audio.sfxToMicMuted(), !initSfxMute);
        audio.toggleSfxToMicMuted();
        QCOMPARE(audio.sfxToMicMuted(), initSfxMute);

        QVERIFY(mixerSpy.count() >= 15);
    }
};

QTEST_MAIN(TestAudioRouting)
#include "test_audio_routing.moc"
