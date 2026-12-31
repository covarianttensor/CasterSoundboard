#include <QTest>
#include <QSignalSpy>
#include <QJsonObject>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QVector>
#include <QMediaDevices>
#include <memory>
#include <cmath>
#include "SoundTileController.h"

namespace {
int countOpenFileDescriptors()
{
#ifdef Q_OS_LINUX
    return QDir(QStringLiteral("/proc/self/fd")).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).size();
#else
    return 0;
#endif
}
}

class TestSoundTile : public QObject
{
    Q_OBJECT

private slots:
    void testInitialDefaults()
    {
        SoundTileController tile;
        QVERIFY(!tile.id().isEmpty());
        QCOMPARE(tile.filePath(), QString());
        QCOMPARE(tile.displayName(), QString());
        QCOMPARE(tile.hotkey(), QString());
        QCOMPARE(tile.volume(), 1.0);
        QCOMPARE(tile.isLooped(), false);
        QCOMPARE(tile.triggerStyle(), SoundTileController::PlayPause);
        QCOMPARE(tile.hasCueRegion(), false);
        QCOMPARE(tile.cueBeginMs(), 0);
        QCOMPARE(tile.cueEndMs(), 0);
        QCOMPARE(tile.color(), QString("#3A3D40"));
        QCOMPARE(tile.playbackState(), QMediaPlayer::StoppedState);
    }

    void testAutoDisplayName()
    {
        SoundTileController tile;
        tile.setFilePath("/home/user/Music/Applause_Track.mp3");
        QCOMPARE(tile.displayName(), QString("Applause_Track"));

        // Manual rename should not be overwritten
        tile.setDisplayName("Custom Stinger");
        QCOMPARE(tile.displayName(), QString("Custom Stinger"));
    }

    void testHotkeySequences()
    {
        SoundTileController tile;
        tile.setHotkey("Ctrl+Alt+1");
        QCOMPARE(tile.keySequence(), QKeySequence("Ctrl+Alt+1"));
        QCOMPARE(tile.hotkey(), QString("Ctrl+Alt+1"));

        // Single key out of the way (Issue #76)
        tile.setHotkey("P");
        QCOMPARE(tile.hotkey(), QString("P"));

        tile.setHotkey("Shift+F5");
        QCOMPARE(tile.keySequence(), QKeySequence("Shift+F5"));
    }

    void testVolumeAndDucking()
    {
        SoundTileController tile;
        tile.setVolume(0.8);
        QCOMPARE(tile.volume(), 0.8);

        // Clamping
        tile.setVolume(1.5);
        QCOMPARE(tile.volume(), 1.0);
        tile.setVolume(-0.5);
        QCOMPARE(tile.volume(), 0.0);

        // Master gain scales effective volume lazily (before QMediaPlayer creation) and clamps to [0.0, 1.0]
        tile.setVolume(0.8);
        tile.setMasterGain(0.5);
        QVERIFY(tile.audioOutput() == nullptr);
        QVERIFY(qAbs(tile.effectiveVolume() - 0.4) < 0.01);
        tile.setMasterGain(0.0);
        QVERIFY(qAbs(tile.effectiveVolume()) < 0.001);
        tile.setMasterGain(1.5);
        QVERIFY(qAbs(tile.effectiveVolume() - 0.8) < 0.01);

        // Once playback starts, the lazily created QAudioOutput receives the exact effective volume
        const QString chimePath = QFileInfo(QString::fromUtf8(__FILE__)).dir().filePath("../cues/test_loop_chime.wav");
        QVERIFY(QFile::exists(chimePath));
        tile.setFilePath(chimePath);
        tile.setMasterGain(0.5);
        tile.play(false);
        QVERIFY(tile.audioOutput() != nullptr);
        QVERIFY(qAbs(tile.audioOutput()->volume() - 0.4f) < 0.01f);
        tile.setMasterGain(0.0);
        QVERIFY(qAbs(tile.audioOutput()->volume()) < 0.001f);
        tile.setMasterGain(1.5);
        QVERIFY(qAbs(tile.audioOutput()->volume() - 0.8f) < 0.01f);
        tile.releaseResources();
    }

    void testCuePoints()
    {
        SoundTileController tile;
        tile.setHasCueRegion(true);
        tile.setCueBeginMs(500);
        tile.setCueEndMs(4500);

        QCOMPARE(tile.hasCueRegion(), true);
        QCOMPARE(tile.cueBeginMs(), 500);
        QCOMPARE(tile.cueEndMs(), 4500);
    }

    void testJsonSerializationRoundtrip()
    {
        SoundTileController tile1("test-tile-id-123");
        tile1.setFilePath("/path/to/horn.wav");
        tile1.setDisplayName("Air Horn");
        tile1.setHotkey("Ctrl+Alt+H");
        tile1.setVolume(0.75);
        tile1.setIsLooped(true);
        tile1.setTriggerStyle(SoundTileController::PlayStop);
        tile1.setColor("#E74C3C");
        tile1.setHasCueRegion(true);
        tile1.setCueBeginMs(250);
        tile1.setCueEndMs(3500);

        QJsonObject json = tile1.toJson();

        SoundTileController tile2;
        QVERIFY(tile2.fromJson(json));

        QCOMPARE(tile2.id(), QString("test-tile-id-123"));
        QCOMPARE(tile2.filePath(), QString("/path/to/horn.wav"));
        QCOMPARE(tile2.displayName(), QString("Air Horn"));
        QCOMPARE(tile2.hotkey(), QString("Ctrl+Alt+H"));
        QCOMPARE(tile2.volume(), 0.75);
        QCOMPARE(tile2.isLooped(), true);
        QCOMPARE(tile2.triggerStyle(), SoundTileController::PlayStop);
        QCOMPARE(tile2.color(), QString("#E74C3C"));
        QCOMPARE(tile2.hasCueRegion(), true);
        QCOMPARE(tile2.cueBeginMs(), 250);
        QCOMPARE(tile2.cueEndMs(), 3500);
    }

    void testVideoSupport()
    {
        SoundTileController tile;
        QCOMPARE(tile.hasVideo(), false);
        QCOMPARE(tile.videoOutput(), nullptr);

        QSignalSpy outputSpy(&tile, &SoundTileController::videoOutputChanged);
        QObject dummyOutput1;
        QObject dummyOutput2;

        // Attach first VideoOutput
        tile.setVideoOutput(&dummyOutput1);
        QCOMPARE(tile.videoOutput(), &dummyOutput1);
        QCOMPARE(outputSpy.count(), 1);

        // Re-attaching the same output must be idempotent
        tile.setVideoOutput(&dummyOutput1);
        QCOMPARE(tile.videoOutput(), &dummyOutput1);
        QCOMPARE(outputSpy.count(), 1);

        // Re-binding to a second VideoOutput updates and emits
        tile.setVideoOutput(&dummyOutput2);
        QCOMPARE(tile.videoOutput(), &dummyOutput2);
        QCOMPARE(outputSpy.count(), 2);

        // Detaching clears videoOutput
        tile.setVideoOutput(nullptr);
        QCOMPARE(tile.videoOutput(), nullptr);
        QCOMPARE(outputSpy.count(), 3);
    }

    void testScrubbingAndSeeking()
    {
        SoundTileController tile;
        tile.onDurationChanged(10000); // 10,000 ms duration
        QCOMPARE(tile.durationMs(), 10000);

        QSignalSpy posSpy(&tile, &SoundTileController::positionMsChanged);

        // Seek to middle
        tile.seek(5000);
        QCOMPARE(tile.positionMs(), 5000);
        QCOMPARE(posSpy.count(), 1);

        // Seek negative clamps to 0
        tile.seek(-500);
        QCOMPARE(tile.positionMs(), 0);
        QCOMPARE(posSpy.count(), 2);

        // Seek beyond duration clamps to duration
        tile.seek(15000);
        QCOMPARE(tile.positionMs(), 10000);
        QCOMPARE(posSpy.count(), 3);
    }

    void testWaveformExtraction()
    {
        SoundTileController tile;
        QCOMPARE(tile.waveform().isEmpty(), true);

        QSignalSpy waveSpy(&tile, &SoundTileController::waveformChanged);

        QString chimePath = QFileInfo(QString::fromUtf8(__FILE__)).dir().filePath("../cues/test_loop_chime.wav");
        QVERIFY(QFile::exists(chimePath));

        tile.setFilePath(chimePath);
        QCOMPARE(waveSpy.count(), 1);

        QVariantList wave = tile.waveform();
        QCOMPARE(wave.size(), 64);

        double maxVal = 0.0;
        for (const QVariant &pt : wave) {
            double v = pt.toDouble();
            QVERIFY(v >= 0.08);
            QVERIFY(v <= 1.0);
            if (v > maxVal) maxVal = v;
        }
        QCOMPARE(maxVal, 1.0);

        // Clearing file path should clear waveform
        tile.setFilePath("");
        QCOMPARE(tile.waveform().isEmpty(), true);
    }

    void testLufsParsingAndGainComputation()
    {
        // Realistic ffmpeg ebur128 stderr output
        const QString ffmpegSample = QStringLiteral(
            "[Parsed_ebur128_0 @ 0x55a1] Summary:\n\n"
            "  Integrated loudness:\n"
            "    I:         -11.4 LUFS\n"
            "    Threshold: -21.8 LUFS\n\n"
            "  Loudness range:\n"
            "    LRA:         6.2 LU\n");
        QCOMPARE(SoundTileController::parseEbur128IntegratedLufs(ffmpegSample), -11.4);

        // Digital silence / invalid outputs return NaN
        QVERIFY(!std::isfinite(SoundTileController::parseEbur128IntegratedLufs("Summary:\n  I: -70.0 LUFS\n")));
        QVERIFY(!std::isfinite(SoundTileController::parseEbur128IntegratedLufs("Summary:\n  I: -inf LUFS\n")));
        QVERIFY(!std::isfinite(SoundTileController::parseEbur128IntegratedLufs("")));

        // Gain math: disabled or NaN -> unity (1.0)
        QCOMPARE(SoundTileController::computeLoudnessGain(-8.0, -14.0, false), 1.0);
        QCOMPARE(SoundTileController::computeLoudnessGain(std::numeric_limits<double>::quiet_NaN(), -14.0, true), 1.0);

        // Loud clip (-8 LUFS -> -14 target => -6 dB => ~0.501)
        const qreal quietGain = SoundTileController::computeLoudnessGain(-8.0, -14.0, true);
        QVERIFY(qAbs(quietGain - 0.501187) < 0.002);

        // Quiet clip (-20 LUFS -> -14 target => +6 dB => ~1.995)
        const qreal boostGain = SoundTileController::computeLoudnessGain(-20.0, -14.0, true);
        QVERIFY(qAbs(boostGain - 1.99526) < 0.005);

        // Clamping extremes [-20 dB .. +6 dB] -> [0.1 .. 2.0]
        QCOMPARE(SoundTileController::computeLoudnessGain(0.0, -24.0, true), 0.1);
        QCOMPARE(SoundTileController::computeLoudnessGain(-40.0, -14.0, true), 2.0);
    }

    void testFadeInAndFadeOut()
    {
        // Zero fades always return unity gain
        QCOMPARE(SoundTileController::computeFadeGain(0, 0, 10000, 0, 0), 1.0);
        QCOMPARE(SoundTileController::computeFadeGain(5000, 0, 10000, 0, 0), 1.0);

        // Fade-in: 0..2000ms on a 10000ms track
        QCOMPARE(SoundTileController::computeFadeGain(0, 0, 10000, 2000, 0), 0.0);
        QCOMPARE(SoundTileController::computeFadeGain(1000, 0, 10000, 2000, 0), 0.5);
        QCOMPARE(SoundTileController::computeFadeGain(2000, 0, 10000, 2000, 0), 1.0);
        QCOMPARE(SoundTileController::computeFadeGain(5000, 0, 10000, 2000, 0), 1.0);

        // Fade-out: last 2000ms of a cue region [1000..7000]
        QCOMPARE(SoundTileController::computeFadeGain(4000, 1000, 7000, 0, 2000), 1.0);
        QCOMPARE(SoundTileController::computeFadeGain(6000, 1000, 7000, 0, 2000), 0.5);
        QCOMPARE(SoundTileController::computeFadeGain(7000, 1000, 7000, 0, 2000), 0.0);

        // Overlapping fade-in & fade-out picks min
        QCOMPARE(SoundTileController::computeFadeGain(1500, 1000, 2000, 1000, 1000), 0.5);

        // Clamping + JSON serialization round-trip
        SoundTileController t1("fade-tile-1");
        t1.setFadeInMs(-100);
        QCOMPARE(t1.fadeInMs(), 0);
        t1.setFadeInMs(1500);
        t1.setFadeOutMs(25000);
        QCOMPARE(t1.fadeOutMs(), 10000);
        t1.setFadeOutMs(2400);

        const QJsonObject json = t1.toJson();
        QCOMPARE(json["fadeInMs"].toInt(), 1500);
        QCOMPARE(json["fadeOutMs"].toInt(), 2400);

        SoundTileController t2;
        QVERIFY(t2.fromJson(json));
        QCOMPARE(t2.fadeInMs(), 1500);
        QCOMPARE(t2.fadeOutMs(), 2400);
    }

    void testMissingFileDetection()
    {
        SoundTileController tile;
        QCOMPARE(tile.isFileMissing(), false);

        tile.setFilePath("/nonexistent/folder/missing_sound_12345.wav");
        QCOMPARE(tile.isFileMissing(), true);

        const QString chimePath = QFileInfo(QString::fromUtf8(__FILE__)).dir().filePath("../cues/test_loop_chime.wav");
        QVERIFY(QFile::exists(chimePath));
        tile.setFilePath(chimePath);
        QCOMPARE(tile.isFileMissing(), false);

        // Clearing path resets missing state
        tile.setFilePath("");
        QCOMPARE(tile.isFileMissing(), false);
    }

    void testLufsSerializationAndAnalysis()
    {
        SoundTileController tile("lufs-tile-1");
        QCOMPARE(tile.hasMeasuredLufs(), false);
        QCOMPARE(tile.loudnessGain(), 1.0);

        tile.setMeasuredLufs(-18.5);
        QVERIFY(tile.hasMeasuredLufs());
        QCOMPARE(tile.measuredLufs(), -18.5);

        tile.setNormalizationConfig(true, -14.0);
        QVERIFY(tile.loudnessGain() > 1.5);
        QVERIFY(tile.loudnessAdjustmentDb() > 4.0);

        const QJsonObject json = tile.toJson();
        QVERIFY(json.contains("measuredLufs"));
        QCOMPARE(json["measuredLufs"].toDouble(), -18.5);

        SoundTileController restored;
        QVERIFY(restored.fromJson(json));
        QVERIFY(restored.hasMeasuredLufs());
        QCOMPARE(restored.measuredLufs(), -18.5);

        // Changing file path clears cached measurement
        restored.setFilePath("/some/other/clip.wav");
        QCOMPARE(restored.hasMeasuredLufs(), false);

        // Optional live ffmpeg integration test if ffmpeg binary exists in PATH
        if (!QStandardPaths::findExecutable("ffmpeg").isEmpty()) {
            const QString chimePath = QFileInfo(QString::fromUtf8(__FILE__)).dir().filePath("../cues/test_loop_chime.wav");
            QVERIFY(QFile::exists(chimePath));
            SoundTileController liveTile;
            liveTile.setFilePath(chimePath);
            liveTile.analyzeLoudness();
            QTRY_VERIFY_WITH_TIMEOUT(liveTile.hasMeasuredLufs(), 5000);
            QCOMPARE(liveTile.isAnalyzingLoudness(), false);
            QVERIFY(liveTile.measuredLufs() > -60.0 && liveTile.measuredLufs() < 0.0);
        }
    }

    void testLazyPlayerLifecycleAndResourceRelease()
    {
        QVERIFY(SoundTileController::isLikelyVideoFile(QStringLiteral("/tmp/clip.mp4")));
        QVERIFY(SoundTileController::isLikelyVideoFile(QStringLiteral("file:///tmp/clip.MKV")));
        QVERIFY(SoundTileController::isLikelyVideoFile(QStringLiteral("/tmp/clip.webm")));
        QVERIFY(!SoundTileController::isLikelyVideoFile(QStringLiteral("/tmp/sound.mp3")));
        QVERIFY(!SoundTileController::isLikelyVideoFile(QStringLiteral("/tmp/sound.wav")));
        QVERIFY(!SoundTileController::isLikelyVideoFile(QStringLiteral("/tmp/sound.ogg")));

        const QString chimePath = QFileInfo(QString::fromUtf8(__FILE__)).dir().filePath("../cues/test_loop_chime.wav");
        QVERIFY(QFile::exists(chimePath));

        const int fdBefore = countOpenFileDescriptors();
        {
            std::vector<std::unique_ptr<SoundTileController>> tiles;
            tiles.reserve(120);
            for (int i = 0; i < 120; ++i) {
                auto t = std::make_unique<SoundTileController>();
                t->setFilePath(chimePath);
                QVERIFY(t->mediaPlayer() == nullptr);
                QVERIFY(t->audioOutput() == nullptr);
                QVERIFY(t->durationMs() > 0);
                QCOMPARE(t->waveform().size(), 64);
                tiles.push_back(std::move(t));
            }
            const int fdAfter = countOpenFileDescriptors();
            QVERIFY2(fdAfter - fdBefore < 16,
                     qPrintable(QStringLiteral("FD count grew too much for 120 lazy tiles: %1 -> %2").arg(fdBefore).arg(fdAfter)));
        }

        // Verify explicit releaseResources() tears down an active player synchronously
        SoundTileController tile;
        tile.setFilePath(chimePath);
        QVERIFY(tile.mediaPlayer() == nullptr);
        tile.play(false);
        QVERIFY(tile.mediaPlayer() != nullptr);
        QVERIFY(tile.audioOutput() != nullptr);
        tile.releaseResources();
        QVERIFY(tile.mediaPlayer() == nullptr);
        QVERIFY(tile.audioOutput() == nullptr);
        QCOMPARE(tile.playbackState(), QMediaPlayer::StoppedState);

        // Verify automatic idle release after stop()
        tile.setIdleReleaseTimeoutMsForTesting(50);
        tile.play(false);
        QVERIFY(tile.mediaPlayer() != nullptr);
        tile.stop();
        QTRY_VERIFY_WITH_TIMEOUT(tile.mediaPlayer() == nullptr, 2000);
        QVERIFY(tile.audioOutput() == nullptr);
    }

    void testPortableAndLocalizedHotkeyParsing()
    {
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral("Ctrl+Shift+A")),
                 QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_A));
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral("Ctrl+Space")),
                 QKeySequence(Qt::ControlModifier | Qt::Key_Space));
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral("F13")),
                 QKeySequence(Qt::Key_F13));
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral(",")),
                 QKeySequence(Qt::Key_Comma));
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral("   ")),
                 QKeySequence());

        // French / localized NativeText fallback strings
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral("Ctrl+Maj+A")),
                 QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_A));
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral("Ctrl+Espace")),
                 QKeySequence(Qt::ControlModifier | Qt::Key_Space));
        QCOMPARE(SoundTileController::parseHotkeyString(QStringLiteral("Suppr")),
                 QKeySequence(Qt::Key_Delete));

        // JSON serialization always emits PortableText while fromJson accepts localized legacy values
        SoundTileController t1("hotkey-portable-1");
        t1.setHotkey(QStringLiteral("Ctrl+Maj+A"));
        const QJsonObject json = t1.toJson();
        QCOMPARE(json["hotkey"].toString(), QStringLiteral("Ctrl+Shift+A"));

        SoundTileController t2;
        QVERIFY(t2.fromJson(json));
        QCOMPARE(t2.keySequence(), QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_A));

        QJsonObject legacyFrJson = json;
        legacyFrJson["hotkey"] = QStringLiteral("Ctrl+Espace");
        SoundTileController t3;
        QVERIFY(t3.fromJson(legacyFrJson));
        QCOMPARE(t3.keySequence(), QKeySequence(Qt::ControlModifier | Qt::Key_Space));
    }

    void testReplayAfterEndOfMediaAndIdleRelease()
    {
        const QString chimePath = QFileInfo(QString::fromUtf8(__FILE__)).dir().filePath("../cues/test_loop_chime.wav");
        QVERIFY(QFile::exists(chimePath));

        SoundTileController tile;
        tile.setFilePath(chimePath);
        tile.setVolume(0.0);
        QCOMPARE(tile.triggerStyle(), SoundTileController::PlayPause);
        QVERIFY(tile.durationMs() > 0);

        QSignalSpy finishedSpy(&tile, &SoundTileController::playbackFinished);

        // 1. First play runs to natural completion and resets position to 0
        tile.trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        QCOMPARE(tile.playbackState(), QMediaPlayer::StoppedState);
        QCOMPARE(tile.positionMs(), qint64(0));

        // 2. Immediate replay (before idle release) without manual scrub
        tile.trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 2, 5000);
        QCOMPARE(tile.positionMs(), qint64(0));

        // 3. Replay after idle player release without manual scrub
        tile.setIdleReleaseTimeoutMsForTesting(50);
        QTRY_VERIFY_WITH_TIMEOUT(tile.mediaPlayer() == nullptr, 2000);
        tile.trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 3, 5000);
        QCOMPARE(tile.positionMs(), qint64(0));

        // 4. Replay after manually scrubbing to EOF rewinds and plays again
        tile.seek(tile.durationMs());
        QCOMPARE(tile.positionMs(), tile.durationMs());
        tile.trigger();
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 4, 5000);
        QCOMPARE(tile.positionMs(), qint64(0));

        tile.releaseResources();
    }

    void testDualOutputMonitorAndRoutingGains()
    {
        SoundTileController tile;
        QCOMPARE(tile.primaryRoutingGain(), 1.0);
        QCOMPARE(tile.monitorRoutingGain(), 1.0);
        QVERIFY(!tile.hasActiveMonitorPlayer());

        // Clamping bounds (0.0 .. 1.5)
        tile.setRoutingGains(-0.5, 2.2);
        QCOMPARE(tile.primaryRoutingGain(), 0.0);
        QCOMPARE(tile.monitorRoutingGain(), 1.5);

        tile.setRoutingGains(0.6, 0.8);
        QCOMPARE(tile.primaryRoutingGain(), 0.6);
        QCOMPARE(tile.monitorRoutingGain(), 0.8);

        // Null monitor device never allocates a monitor player
        tile.setMonitorOutputDevice(QAudioDevice());
        QVERIFY(!tile.hasActiveMonitorPlayer());

        // Matching primary and monitor devices never allocates a duplicate monitor player
        const QAudioDevice defOut = QMediaDevices::defaultAudioOutput();
        if (!defOut.isNull()) {
            tile.setAudioOutputDevice(defOut);
            tile.setMonitorOutputDevice(defOut);
            QVERIFY(!tile.hasActiveMonitorPlayer());
        }
    }
};

QTEST_MAIN(TestSoundTile)
#include "test_sound_tile.moc"
