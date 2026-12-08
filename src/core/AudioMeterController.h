#ifndef AUDIOMETERCONTROLLER_H
#define AUDIOMETERCONTROLLER_H

#include <QObject>
#include <QString>
#include <QTimer>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QMediaDevices>
#include <QIODevice>
#include <QPointer>

class SoundboardProjectController;
class SoundboardGridModel;
class AudioRoutingController;

class AudioMeterController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(qreal micLevel READ micLevel NOTIFY levelsChanged)
    Q_PROPERTY(qreal micPeak READ micPeak NOTIFY levelsChanged)
    Q_PROPERTY(qreal micDb READ micDb NOTIFY levelsChanged)
    Q_PROPERTY(bool voiceActive READ voiceActive NOTIFY levelsChanged)

    Q_PROPERTY(qreal sfxLevel READ sfxLevel NOTIFY levelsChanged)
    Q_PROPERTY(qreal sfxPeak READ sfxPeak NOTIFY levelsChanged)
    Q_PROPERTY(qreal sfxDb READ sfxDb NOTIFY levelsChanged)
    Q_PROPERTY(bool sfxActive READ sfxActive NOTIFY levelsChanged)

    Q_PROPERTY(bool micMonitorEnabled READ micMonitorEnabled WRITE setMicMonitorEnabled NOTIFY micMonitorEnabledChanged)
    Q_PROPERTY(bool micMonitorActive READ micMonitorActive NOTIFY micMonitorActiveChanged)
    Q_PROPERTY(QString micStatusText READ micStatusText NOTIFY micMonitorActiveChanged)
    Q_PROPERTY(bool showMeterBar READ showMeterBar WRITE setShowMeterBar NOTIFY showMeterBarChanged)

public:
    explicit AudioMeterController(QObject *parent = nullptr);
    ~AudioMeterController() override;

    void setProjectController(SoundboardProjectController *project);
    void setAudioRoutingController(AudioRoutingController *routing);
    void setHeadless(bool headless);
    void setSimulatedLevelsForTesting(qreal micNorm, qreal micPeakNorm, qreal sfxNorm, qreal sfxPeakNorm);

    qreal micLevel() const { return m_micLevel; }
    qreal micPeak() const { return m_micPeak; }
    qreal micDb() const { return m_micDb; }
    bool voiceActive() const { return m_voiceActive; }

    qreal sfxLevel() const { return m_sfxLevel; }
    qreal sfxPeak() const { return m_sfxPeak; }
    qreal sfxDb() const { return m_sfxDb; }
    bool sfxActive() const { return m_sfxActive; }

    bool micMonitorEnabled() const { return m_micMonitorEnabled; }
    void setMicMonitorEnabled(bool enabled);

    bool micMonitorActive() const { return m_micMonitorActive; }
    QString micStatusText() const { return m_micStatusText; }

    bool showMeterBar() const { return m_showMeterBar; }
    void setShowMeterBar(bool show);

    Q_INVOKABLE void toggleMicMonitor();

    // Pure DSP helpers (exposed for unit tests)
    static double linearToDb(double linear);
    static qreal linearToNormalizedDb(double linear);
    static double computePcm16Rms(const qint16 *samples, int count);

signals:
    void levelsChanged();
    void micMonitorEnabledChanged();
    void micMonitorActiveChanged();
    void showMeterBarChanged();

private slots:
    void onTick();
    void updateCaptureState();
    void connectProjectGrids();

private:
    class MeterCaptureSink;

    void startCapture(const QAudioDevice &device);
    void stopCapture();
    QAudioDevice resolveCaptureDevice() const;
    static bool isVirtualCasterDevice(const QAudioDevice &device);
    double computeSfxLinear(bool *anyPlaying = nullptr) const;
    void ensureTickingIfNeeded();

    QPointer<SoundboardProjectController> m_project;
    QPointer<AudioRoutingController> m_routing;
    QMediaDevices *m_mediaDevices{nullptr};

    QAudioSource *m_audioSource{nullptr};
    MeterCaptureSink *m_captureSink{nullptr};
    QByteArray m_activeDeviceId;
    double m_pendingMicLinear{0.0};

    QTimer m_tickTimer;

    qreal m_micLevel{0.0};
    qreal m_micPeak{0.0};
    qreal m_micDb{-60.0};
    int m_micHoldTicks{0};
    bool m_voiceActive{false};

    qreal m_sfxLevel{0.0};
    qreal m_sfxPeak{0.0};
    qreal m_sfxDb{-60.0};
    int m_sfxHoldTicks{0};
    bool m_sfxActive{false};

    bool m_micMonitorEnabled{false};
    bool m_micMonitorActive{false};
    QString m_micStatusText{QStringLiteral("Paused")};
    bool m_showMeterBar{true};

    bool m_headless{false};
    bool m_simulatedMode{false};
};

#endif // AUDIOMETERCONTROLLER_H
