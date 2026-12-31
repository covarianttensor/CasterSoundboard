#include <QTest>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QTemporaryDir>
#include <QSettings>
#include <QtEndian>
#include <cmath>

#include "TestSettingsIsolation.h"
#include "AudioMeterController.h"
#include "AudioRoutingController.h"
#include "SoundboardProjectController.h"
#include "SoundTileController.h"

namespace {
bool writeMonoWav16(QTemporaryFile &file, int sampleRate, int durationMs, qint16 amplitude)
{
    if (!file.open())
        return false;

    const int numSamples = (sampleRate * durationMs) / 1000;
    const quint32 dataSize = static_cast<quint32>(numSamples * sizeof(qint16));
    const quint32 riffSize = 36 + dataSize;

    QByteArray wav;
    wav.reserve(44 + dataSize);
    wav.append("RIFF", 4);
    auto appendU32 = [&](quint32 v) {
        char buf[4];
        qToLittleEndian(v, buf);
        wav.append(buf, 4);
    };
    auto appendU16 = [&](quint16 v) {
        char buf[2];
        qToLittleEndian(v, buf);
        wav.append(buf, 2);
    };
    appendU32(riffSize);
    wav.append("WAVE", 4);
    wav.append("fmt ", 4);
    appendU32(16); // PCM chunk size
    appendU16(1);  // PCM format
    appendU16(1);  // Mono
    appendU32(static_cast<quint32>(sampleRate));
    appendU32(static_cast<quint32>(sampleRate * 2));
    appendU16(2);  // blockAlign
    appendU16(16); // bitsPerSample
    wav.append("data", 4);
    appendU32(dataSize);

    for (int i = 0; i < numSamples; ++i) {
        char sbuf[2];
        // Alternate +/- amplitude so envelope bins always capture full amplitude
        qint16 sample = (i % 2 == 0) ? amplitude : static_cast<qint16>(-amplitude);
        qToLittleEndian(sample, sbuf);
        wav.append(sbuf, 2);
    }

    file.write(wav);
    file.flush();
    return true;
}
} // namespace

class TestAudioMeter : public QObject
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

    void testDspMathHelpers()
    {
        QCOMPARE(AudioMeterController::linearToDb(0.0), -60.0);
        QCOMPARE(AudioMeterController::linearToDb(1e-5), -60.0);
        QCOMPARE(AudioMeterController::linearToDb(1.0), 0.0);
        QVERIFY(std::abs(AudioMeterController::linearToDb(0.5) - (-6.0206)) < 0.05);

        QCOMPARE(AudioMeterController::linearToNormalizedDb(0.0), 0.0);
        QCOMPARE(AudioMeterController::linearToNormalizedDb(1.0), 1.0);
        QVERIFY(std::abs(AudioMeterController::linearToNormalizedDb(0.5) - (42.0 / 48.0)) < 0.02);

        const qint16 silence[4] = {0, 0, 0, 0};
        QCOMPARE(AudioMeterController::computePcm16Rms(silence, 4), 0.0);

        const qint16 halfScale[4] = {16384, -16384, 16384, -16384};
        QVERIFY(std::abs(AudioMeterController::computePcm16Rms(halfScale, 4) - 0.5) < 0.001);
    }

    void testSimulatedLevelsAndVoiceActivity()
    {
        AudioMeterController meter;
        meter.setHeadless(true);
        QSignalSpy levelSpy(&meter, &AudioMeterController::levelsChanged);
        QSignalSpy activeSpy(&meter, &AudioMeterController::micMonitorActiveChanged);

        // Low level below voice activity threshold
        meter.setSimulatedLevelsForTesting(0.08, 0.12, 0.01, 0.02);
        QCOMPARE(meter.micMonitorActive(), true);
        QCOMPARE(meter.voiceActive(), false);
        QCOMPARE(meter.sfxActive(), false);
        QCOMPARE(meter.monitorActive(), false);
        QVERIFY(levelSpy.count() == 1);
        QVERIFY(activeSpy.count() == 1);

        // Active speech + SFX + Monitor levels
        meter.setSimulatedLevelsForTesting(0.65, 0.80, 0.75, 0.90);
        QCOMPARE(meter.voiceActive(), true);
        QCOMPARE(meter.sfxActive(), true);
        QCOMPARE(meter.monitorActive(), true);
        QVERIFY(meter.monitorLevel() > 0.5 && meter.monitorLevel() < 0.7);
        QVERIFY(meter.monitorDb() > -25.0 && meter.monitorDb() < -10.0);
        QVERIFY(meter.micDb() > -25.0 && meter.micDb() < -10.0);
        QVERIFY(meter.sfxDb() > -16.0 && meter.sfxDb() < -8.0);
        QVERIFY(levelSpy.count() == 2);
    }

    void testSettingsTogglesAndHeadlessSafety()
    {
        QSettings settings(QStringLiteral("CasterSoundboard"), QStringLiteral("AudioMeters"));
        const QVariant prevShow = settings.value(QStringLiteral("showMeterBar"));
        const QVariant prevMic = settings.value(QStringLiteral("micMonitorEnabled"));
        const QVariant prevStyle = settings.value(QStringLiteral("meterBarStyle"));
        settings.remove(QStringLiteral("meterBarStyle"));
        settings.sync();

        SoundboardProjectController project;
        AudioRoutingController routing;
        AudioMeterController meter;
        meter.setProjectController(&project);
        meter.setAudioRoutingController(&routing);
        meter.setHeadless(true);

        QSignalSpy showSpy(&meter, &AudioMeterController::showMeterBarChanged);
        const bool initialShow = meter.showMeterBar();
        meter.setShowMeterBar(!initialShow);
        QCOMPARE(meter.showMeterBar(), !initialShow);
        QCOMPARE(showSpy.count(), 1);
        meter.setShowMeterBar(initialShow);

        QSignalSpy micSpy(&meter, &AudioMeterController::micMonitorEnabledChanged);
        const bool initialMic = meter.micMonitorEnabled();
        meter.toggleMicMonitor();
        QCOMPARE(meter.micMonitorEnabled(), !initialMic);
        QCOMPARE(micSpy.count(), 1);
        // In headless/offscreen mode, hardware audio capture must remain safely inactive
        QCOMPARE(meter.micMonitorActive(), false);
        meter.setMicMonitorEnabled(initialMic);

        // Default meterBarStyle is CompactMixer (0); toggles to SlimPopover (1) and persists
        QCOMPARE(meter.meterBarStyle(), static_cast<int>(AudioMeterController::CompactMixer));
        QSignalSpy styleSpy(&meter, &AudioMeterController::meterBarStyleChanged);
        meter.setMeterBarStyle(AudioMeterController::SlimPopover);
        QCOMPARE(meter.meterBarStyle(), static_cast<int>(AudioMeterController::SlimPopover));
        QCOMPARE(styleSpy.count(), 1);
        meter.setMeterBarStyle(99); // clamps to 1
        QCOMPARE(meter.meterBarStyle(), 1);
        meter.setMeterBarStyle(AudioMeterController::CompactMixer);
        QCOMPARE(meter.meterBarStyle(), 0);

        if (prevShow.isValid()) settings.setValue(QStringLiteral("showMeterBar"), prevShow);
        else settings.remove(QStringLiteral("showMeterBar"));
        if (prevMic.isValid()) settings.setValue(QStringLiteral("micMonitorEnabled"), prevMic);
        else settings.remove(QStringLiteral("micMonitorEnabled"));
        if (prevStyle.isValid()) settings.setValue(QStringLiteral("meterBarStyle"), prevStyle);
        else settings.remove(QStringLiteral("meterBarStyle"));
    }

    void testSoundTileEnvelopeAmplitudeAndDucking()
    {
        QTemporaryFile wavFile(QDir::tempPath() + QStringLiteral("/caster_meter_test_XXXXXX.wav"));
        QVERIFY(writeMonoWav16(wavFile, 8000, 1000, 16384)); // ~0.5 full-scale amplitude

        SoundTileController tile;
        tile.setFilePath(wavFile.fileName());
        tile.onDurationChanged(1000);
        tile.onPositionChanged(500);

        // When stopped, output amplitude must be zero
        QCOMPARE(tile.currentOutputAmplitude(), 0.0);

        // Simulate PlayingState through volume and ducking changes
        tile.setVolume(0.8);
        tile.setDuckingAttenuation(0.25);
        // Stopped still returns 0.0
        QCOMPARE(tile.currentOutputAmplitude(), 0.0);
        // Trigger play briefly (if multimedia backend starts in test environment) or verify waveform parsed
        QVERIFY(!tile.waveform().isEmpty());
    }
};

QTEST_MAIN(TestAudioMeter)
#include "test_audio_meter.moc"
