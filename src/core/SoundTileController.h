#ifndef SOUNDTILECONTROLLER_H
#define SOUNDTILECONTROLLER_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QKeySequence>
#include <QJsonObject>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QAudioDevice>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <functional>
#include <limits>

class SoundTileController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString id READ id CONSTANT)
    Q_PROPERTY(QString filePath READ filePath WRITE setFilePath NOTIFY filePathChanged)
    Q_PROPERTY(bool isFileMissing READ isFileMissing NOTIFY isFileMissingChanged)
    Q_PROPERTY(QString displayName READ displayName WRITE setDisplayName NOTIFY displayNameChanged)
    Q_PROPERTY(QString hotkey READ hotkey WRITE setHotkey NOTIFY hotkeyChanged)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool isLooped READ isLooped WRITE setIsLooped NOTIFY isLoopedChanged)
    Q_PROPERTY(TriggerStyle triggerStyle READ triggerStyle WRITE setTriggerStyle NOTIFY triggerStyleChanged)
    Q_PROPERTY(bool hasCueRegion READ hasCueRegion WRITE setHasCueRegion NOTIFY hasCueRegionChanged)
    Q_PROPERTY(qint64 cueBeginMs READ cueBeginMs WRITE setCueBeginMs NOTIFY cueBeginMsChanged)
    Q_PROPERTY(qint64 cueEndMs READ cueEndMs WRITE setCueEndMs NOTIFY cueEndMsChanged)
    Q_PROPERTY(int fadeInMs READ fadeInMs WRITE setFadeInMs NOTIFY fadeInMsChanged)
    Q_PROPERTY(int fadeOutMs READ fadeOutMs WRITE setFadeOutMs NOTIFY fadeOutMsChanged)
    Q_PROPERTY(QString color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY hasVideoChanged)
    Q_PROPERTY(QMediaPlayer::PlaybackState playbackState READ playbackState NOTIFY playbackStateChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionMsChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationMsChanged)
    Q_PROPERTY(QObject* player READ playerObject NOTIFY playerChanged)
    Q_PROPERTY(QObject* videoOutput READ videoOutput WRITE setVideoOutput NOTIFY videoOutputChanged)
    Q_PROPERTY(QVariantList waveform READ waveform NOTIFY waveformChanged)
    Q_PROPERTY(double measuredLufs READ measuredLufs NOTIFY measuredLufsChanged)
    Q_PROPERTY(bool hasMeasuredLufs READ hasMeasuredLufs NOTIFY measuredLufsChanged)
    Q_PROPERTY(bool isAnalyzingLoudness READ isAnalyzingLoudness NOTIFY isAnalyzingLoudnessChanged)
    Q_PROPERTY(qreal loudnessGain READ loudnessGain NOTIFY loudnessGainChanged)
    Q_PROPERTY(qreal loudnessAdjustmentDb READ loudnessAdjustmentDb NOTIFY loudnessGainChanged)

public:
    enum TriggerStyle {
        PlayPause = 0,
        PlayStop,
        PlayAgain,
        SoundEffect
    };
    Q_ENUM(TriggerStyle)

    explicit SoundTileController(QObject *parent = nullptr);
    explicit SoundTileController(const QString &id, QObject *parent = nullptr);
    ~SoundTileController() override;

    QString id() const { return m_id; }
    QString filePath() const { return m_filePath; }
    void setFilePath(const QString &path);
    bool isFileMissing() const { return m_isFileMissing; }
    Q_INVOKABLE void checkFileExists();

    QString displayName() const { return m_displayName; }
    void setDisplayName(const QString &name);

    QString hotkey() const { return m_hotkey.toString(QKeySequence::NativeText); }
    QKeySequence keySequence() const { return m_hotkey; }
    void setHotkey(const QString &hotkeyString);
    void setKeySequence(const QKeySequence &seq);

    qreal volume() const { return m_volume; }
    void setVolume(qreal vol);

    bool isLooped() const { return m_isLooped; }
    void setIsLooped(bool loop);

    TriggerStyle triggerStyle() const { return m_triggerStyle; }
    void setTriggerStyle(TriggerStyle style);

    bool hasCueRegion() const { return m_hasCueRegion; }
    void setHasCueRegion(bool enabled);

    qint64 cueBeginMs() const { return m_cueBeginMs; }
    void setCueBeginMs(qint64 ms);

    qint64 cueEndMs() const { return m_cueEndMs; }
    void setCueEndMs(qint64 ms);

    int fadeInMs() const { return m_fadeInMs; }
    void setFadeInMs(int ms);

    int fadeOutMs() const { return m_fadeOutMs; }
    void setFadeOutMs(int ms);

    static qreal computeFadeGain(qint64 positionMs, qint64 startMs, qint64 endMs, int fadeInMs, int fadeOutMs);

    QString color() const { return m_color; }
    void setColor(const QString &c);

    bool hasVideo() const { return m_hasVideo; }
    QMediaPlayer::PlaybackState playbackState() const { return m_playbackState; }
    qint64 positionMs() const { return m_positionMs; }
    qint64 durationMs() const { return m_durationMs; }
    QVariantList waveform() const { return m_waveform; }

    QObject* playerObject() const { return m_player; }
    QMediaPlayer* mediaPlayer() const { return m_player; }
    QAudioOutput* audioOutput() const { return m_audioOutput; }

    Q_INVOKABLE void setVideoOutput(QObject *output);
    Q_INVOKABLE QObject* videoOutput() const;

    // Serialization
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject &json);

    void setPlaybackCoordinator(std::function<void(SoundTileController*, std::function<void()>)> coordinator) {
        m_playbackCoordinator = coordinator;
    }
    void setStopCoordinator(std::function<void(SoundTileController*)> coordinator) {
        m_stopCoordinator = coordinator;
    }
    void setOutputDeviceResolver(std::function<QAudioDevice()> resolver) {
        m_outputDeviceResolver = std::move(resolver);
    }
    void setMonitorDeviceResolver(std::function<QAudioDevice()> resolver) {
        m_monitorDeviceResolver = std::move(resolver);
    }
    void setMonitorOutputDevice(const QAudioDevice &device);
    void setRoutingGains(qreal primaryGain, qreal monitorGain);
    qreal primaryRoutingGain() const { return m_primaryOutputGain; }
    qreal monitorRoutingGain() const { return m_monitorOutputGain; }
    bool hasActiveMonitorPlayer() const { return m_monitorPlayer != nullptr; }
    QAudioDevice audioOutputDevice() const;
    qreal effectiveVolume() const;
    qreal currentOutputAmplitude() const;
    void releaseResources();
    void setIdleReleaseTimeoutMsForTesting(int ms);
    static bool isLikelyVideoFile(const QString &path);
    static QKeySequence parseHotkeyString(const QString &hotkeyString);

    // Loudness normalization (LUFS)
    double measuredLufs() const { return m_measuredLufs; }
    bool hasMeasuredLufs() const;
    bool isAnalyzingLoudness() const { return m_isAnalyzingLoudness; }
    qreal loudnessGain() const;
    qreal loudnessAdjustmentDb() const;
    void setMeasuredLufs(double lufs);
    void setNormalizationConfig(bool enabled, double targetLufs);
    Q_INVOKABLE void analyzeLoudness();

    static double parseEbur128IntegratedLufs(const QString &ffmpegStderr);
    static qreal computeLoudnessGain(double measuredLufs, double targetLufs, bool enabled);

public slots:
    void trigger();
    void play();
    Q_INVOKABLE void play(bool withPtt);
    void playDirect();
    void pause();
    void stop();
    void seek(qint64 ms);
    void setAudioOutputDevice(const QAudioDevice &device);
    void setDuckingAttenuation(qreal factor);
    void setMasterGain(qreal factor);
    void onPositionChanged(qint64 pos);
    void onDurationChanged(qint64 dur);

signals:
    void filePathChanged();
    void isFileMissingChanged();
    void displayNameChanged();
    void hotkeyChanged();
    void volumeChanged();
    void isLoopedChanged();
    void triggerStyleChanged();
    void hasCueRegionChanged();
    void cueBeginMsChanged();
    void cueEndMsChanged();
    void fadeInMsChanged();
    void fadeOutMsChanged();
    void colorChanged();
    void hasVideoChanged();
    void playbackStateChanged();
    void positionMsChanged();
    void durationMsChanged();
    void videoOutputChanged();
    void playerChanged();
    void waveformChanged();
    void playbackFinished();
    void measuredLufsChanged();
    void isAnalyzingLoudnessChanged();
    void loudnessGainChanged();

private slots:
    void onPlaybackStateChanged(QMediaPlayer::PlaybackState state);
    void onMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void onTracksChanged();

private:
    void ensurePlayerInitialized();
    void ensureMonitorPlayerInitialized();
    void releaseMonitorPlayer();
    void releasePlayer();
    void updateEffectiveVolume();
    void updateFadeFactor();
    void autoDetectDisplayName(const QString &path);
    void updateWaveform();

    QString m_id;
    QString m_filePath;
    bool m_isFileMissing{false};
    QString m_displayName;
    QKeySequence m_hotkey;
    qreal m_volume{1.0};
    qreal m_duckingFactor{1.0};
    bool m_isLooped{false};
    TriggerStyle m_triggerStyle{PlayPause};
    bool m_hasCueRegion{false};
    qint64 m_cueBeginMs{0};
    qint64 m_cueEndMs{0};
    int m_fadeInMs{0};
    int m_fadeOutMs{0};
    qreal m_fadeFactor{1.0};
    QTimer m_fadeTimer;
    QString m_color{"#3A3D40"};
    bool m_hasVideo{false};
    QMediaPlayer::PlaybackState m_playbackState{QMediaPlayer::StoppedState};
    qint64 m_positionMs{0};
    qint64 m_durationMs{0};
    QVariantList m_waveform;
    QVector<float> m_envelopeLevels;

    QMediaPlayer *m_player{nullptr};
    QAudioOutput *m_audioOutput{nullptr};
    QAudioDevice m_audioDevice;
    bool m_hasExplicitAudioDevice{false};
    QMediaPlayer *m_monitorPlayer{nullptr};
    QAudioOutput *m_monitorAudioOutput{nullptr};
    QAudioDevice m_monitorAudioDevice;
    bool m_hasMonitorOutputDevice{false};
    qreal m_primaryOutputGain{1.0};
    qreal m_monitorOutputGain{1.0};
    QPointer<QObject> m_videoOutput;
    qint64 m_pendingSeekMs{-1};
    QTimer m_idleReleaseTimer;
    qreal m_masterFactor{1.0};
    QProcess *m_lufsProcess{nullptr};
    double m_measuredLufs{std::numeric_limits<double>::quiet_NaN()};
    bool m_isAnalyzingLoudness{false};
    bool m_normEnabled{false};
    double m_normTargetLufs{-14.0};
    std::function<void(SoundTileController*, std::function<void()>)> m_playbackCoordinator;
    std::function<void(SoundTileController*)> m_stopCoordinator;
    std::function<QAudioDevice()> m_outputDeviceResolver;
    std::function<QAudioDevice()> m_monitorDeviceResolver;
};

#endif // SOUNDTILECONTROLLER_H
