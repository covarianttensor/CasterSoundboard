#include "AudioMeterController.h"
#include "SoundboardProjectController.h"
#include "SoundboardTabModel.h"
#include "SoundboardGridModel.h"
#include "SoundTileController.h"
#include "AudioRoutingController.h"
#include "VirtualCableDetector.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QSettings>
#include <QRegularExpression>
#include <cmath>
#include <cstring>

namespace {
constexpr qreal kMinDb = -48.0;
constexpr qreal kFloorDb = -60.0;
constexpr int kTickIntervalMs = 33;
constexpr int kPeakHoldTicks = 24;
constexpr qreal kPeakDecayStep = 0.025;
constexpr qreal kVoiceActiveThreshold = 0.16;

bool isOffscreenPlatform()
{
    if (!QCoreApplication::instance())
        return false;
    return QGuiApplication::platformName().compare(QStringLiteral("offscreen"), Qt::CaseInsensitive) == 0;
}

qreal normalizedToDb(qreal norm)
{
    if (norm <= 0.005)
        return kFloorDb;
    return qBound(kMinDb, kMinDb + norm * (-kMinDb), 0.0);
}

void stepMeterChannel(qreal targetNorm, qreal &level, qreal &peak, int &holdTicks, qreal &dbOut)
{
    if (targetNorm > level) {
        level = level + (targetNorm - level) * 0.55;
    } else {
        level = level * 0.84;
        if (level < 0.005) {
            level = 0.0;
        }
    }

    if (level >= peak) {
        peak = level;
        holdTicks = kPeakHoldTicks;
    } else if (holdTicks > 0) {
        --holdTicks;
    } else {
        peak = qMax(level, peak - kPeakDecayStep);
        if (peak < 0.005) {
            peak = 0.0;
        }
    }

    dbOut = normalizedToDb(level);
}
} // namespace

class AudioMeterController::MeterCaptureSink : public QIODevice
{
public:
    MeterCaptureSink(QAudioFormat::SampleFormat format, AudioMeterController *owner)
        : QIODevice(owner)
        , m_format(format)
        , m_owner(owner)
    {
    }

    qint64 readData(char *data, qint64 maxlen) override
    {
        Q_UNUSED(data);
        Q_UNUSED(maxlen);
        return 0;
    }

    qint64 writeData(const char *data, qint64 len) override
    {
        if (!data || len <= 0 || !m_owner)
            return len;

        double rms = 0.0;
        switch (m_format) {
        case QAudioFormat::Int16: {
            const int count = static_cast<int>(len / static_cast<qint64>(sizeof(qint16)));
            if (count > 0) {
                if (reinterpret_cast<quintptr>(data) % alignof(qint16) == 0) {
                    rms = AudioMeterController::computePcm16Rms(reinterpret_cast<const qint16*>(data), count);
                } else {
                    double sumSq = 0.0;
                    for (int i = 0; i < count; ++i) {
                        qint16 s = 0;
                        std::memcpy(&s, data + i * sizeof(qint16), sizeof(qint16));
                        const double v = static_cast<double>(s) / 32768.0;
                        sumSq += v * v;
                    }
                    rms = qBound(0.0, std::sqrt(sumSq / count), 1.0);
                }
            }
            break;
        }
        case QAudioFormat::Float: {
            const int count = static_cast<int>(len / static_cast<qint64>(sizeof(float)));
            if (count > 0) {
                double sumSq = 0.0;
                for (int i = 0; i < count; ++i) {
                    float f = 0.0f;
                    std::memcpy(&f, data + i * sizeof(float), sizeof(float));
                    const double v = static_cast<double>(f);
                    sumSq += v * v;
                }
                rms = qBound(0.0, std::sqrt(sumSq / count), 1.0);
            }
            break;
        }
        case QAudioFormat::UInt8: {
            const int count = static_cast<int>(len);
            if (count > 0) {
                const auto *samples = reinterpret_cast<const quint8*>(data);
                double sumSq = 0.0;
                for (int i = 0; i < count; ++i) {
                    const double v = (static_cast<double>(samples[i]) - 128.0) / 128.0;
                    sumSq += v * v;
                }
                rms = qBound(0.0, std::sqrt(sumSq / count), 1.0);
            }
            break;
        }
        default:
            break;
        }

        if (rms > m_owner->m_pendingMicLinear) {
            m_owner->m_pendingMicLinear = rms;
        }
        return len;
    }

private:
    QAudioFormat::SampleFormat m_format;
    QPointer<AudioMeterController> m_owner;
};

AudioMeterController::AudioMeterController(QObject *parent)
    : QObject(parent)
{
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("AudioMeters"));
    m_micMonitorEnabled = s.value(QStringLiteral("micMonitorEnabled"), false).toBool();
    m_showMeterBar = s.value(QStringLiteral("showMeterBar"), true).toBool();
    m_meterBarStyle = qBound(0, s.value(QStringLiteral("meterBarStyle"), static_cast<int>(CompactMixer)).toInt(), 1);

    m_headless = isOffscreenPlatform();

    m_mediaDevices = new QMediaDevices(this);
    connect(m_mediaDevices, &QMediaDevices::audioInputsChanged, this, &AudioMeterController::updateCaptureState);

    m_tickTimer.setInterval(kTickIntervalMs);
    connect(&m_tickTimer, &QTimer::timeout, this, &AudioMeterController::onTick);
}

AudioMeterController::~AudioMeterController()
{
    m_tickTimer.stop();
    stopCapture();
}

void AudioMeterController::setProjectController(SoundboardProjectController *project)
{
    if (m_project == project)
        return;

    if (m_project) {
        m_project->disconnect(this);
        if (auto *tabs = m_project->tabModel()) {
            tabs->disconnect(this);
        }
    }

    m_project = project;

    if (m_project) {
        if (auto *tabs = m_project->tabModel()) {
            connect(tabs, &QAbstractItemModel::rowsInserted, this, &AudioMeterController::connectProjectGrids);
            connect(tabs, &QAbstractItemModel::rowsRemoved, this, &AudioMeterController::connectProjectGrids);
            connect(tabs, &QAbstractItemModel::modelReset, this, &AudioMeterController::connectProjectGrids);
        }
        connect(m_project, &SoundboardProjectController::projectLoaded, this, &AudioMeterController::connectProjectGrids);
        connect(m_project, &SoundboardProjectController::masterVolumeChanged, this, &AudioMeterController::ensureTickingIfNeeded);
        connect(m_project, &SoundboardProjectController::isSfxMutedChanged, this, &AudioMeterController::ensureTickingIfNeeded);
        connect(m_project, &SoundboardProjectController::isDuckingActiveChanged, this, &AudioMeterController::ensureTickingIfNeeded);
        connect(m_project, &SoundboardProjectController::autoDuckEnabledChanged, this, &AudioMeterController::updateCaptureState);
        connect(m_project, &SoundboardProjectController::effectiveDuckingChanged, this, &AudioMeterController::ensureTickingIfNeeded);
        connectProjectGrids();
    }
}

void AudioMeterController::setAudioRoutingController(AudioRoutingController *routing)
{
    if (m_routing == routing)
        return;

    if (m_routing) {
        m_routing->disconnect(this);
    }

    m_routing = routing;

    if (m_routing) {
        connect(m_routing, &AudioRoutingController::routingChanged, this, &AudioMeterController::updateCaptureState);
        connect(m_routing, &AudioRoutingController::configurationChanged, this, &AudioMeterController::updateCaptureState);
        connect(m_routing, &AudioRoutingController::mixerChanged, this, &AudioMeterController::ensureTickingIfNeeded);
        connect(m_routing, &AudioRoutingController::devicesChanged, this, &AudioMeterController::updateCaptureState);
    }

    updateCaptureState();
}

void AudioMeterController::setHeadless(bool headless)
{
    const bool effective = headless || isOffscreenPlatform();
    if (m_headless == effective)
        return;
    m_headless = effective;
    updateCaptureState();
}

void AudioMeterController::setSimulatedLevelsForTesting(qreal micNorm, qreal micPeakNorm, qreal sfxNorm, qreal sfxPeakNorm)
{
    m_simulatedMode = true;
    m_tickTimer.stop();
    stopCapture();

    m_micLevel = qBound(0.0, micNorm, 1.0);
    m_micPeak = qBound(m_micLevel, micPeakNorm, 1.0);
    m_micDb = normalizedToDb(m_micLevel);
    m_voiceActive = (m_micLevel > kVoiceActiveThreshold);

    m_sfxLevel = qBound(0.0, sfxNorm, 1.0);
    m_sfxPeak = qBound(m_sfxLevel, sfxPeakNorm, 1.0);
    m_sfxDb = normalizedToDb(m_sfxLevel);
    m_sfxActive = (m_sfxLevel > 0.02);

    m_monLevel = qBound(0.0, m_sfxLevel * 0.78, 1.0);
    m_monPeak = qBound(m_monLevel, m_sfxPeak * 0.78, 1.0);
    m_monDb = normalizedToDb(m_monLevel);
    m_monitorActive = (m_monLevel > 0.02);

    if (!m_micMonitorActive || m_micStatusText != tr("Active")) {
        m_micMonitorActive = true;
        m_micStatusText = tr("Active");
        emit micMonitorActiveChanged();
    }
    if (m_project && m_project->autoDuckEnabled()) {
        m_project->processVoiceLevelDb(m_micDb, 33);
    }
    emit levelsChanged();
}

void AudioMeterController::setMicMonitorEnabled(bool enabled)
{
    if (m_micMonitorEnabled == enabled)
        return;
    m_micMonitorEnabled = enabled;
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("AudioMeters"));
    s.setValue(QStringLiteral("micMonitorEnabled"), m_micMonitorEnabled);
    emit micMonitorEnabledChanged();
    updateCaptureState();
}

void AudioMeterController::setShowMeterBar(bool show)
{
    if (m_showMeterBar == show)
        return;
    m_showMeterBar = show;
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("AudioMeters"));
    s.setValue(QStringLiteral("showMeterBar"), m_showMeterBar);
    emit showMeterBarChanged();
}

void AudioMeterController::setMeterBarStyle(int style)
{
    style = qBound(0, style, 1);
    if (m_meterBarStyle == style)
        return;
    m_meterBarStyle = style;
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("AudioMeters"));
    s.setValue(QStringLiteral("meterBarStyle"), m_meterBarStyle);
    emit meterBarStyleChanged();
}

void AudioMeterController::setMeterBarStyleForTesting(int style)
{
    style = qBound(0, style, 1);
    if (m_meterBarStyle == style)
        return;
    m_meterBarStyle = style;
    emit meterBarStyleChanged();
}

void AudioMeterController::toggleMicMonitor()
{
    setMicMonitorEnabled(!m_micMonitorEnabled);
}

double AudioMeterController::linearToDb(double linear)
{
    if (linear <= 1e-4)
        return kFloorDb;
    return qBound(static_cast<double>(kFloorDb), 20.0 * std::log10(linear), 0.0);
}

qreal AudioMeterController::linearToNormalizedDb(double linear)
{
    const double db = linearToDb(linear);
    if (db <= kMinDb)
        return 0.0;
    return qBound(0.0, (db - kMinDb) / (-kMinDb), 1.0);
}

double AudioMeterController::computePcm16Rms(const qint16 *samples, int count)
{
    if (!samples || count <= 0)
        return 0.0;
    double sumSq = 0.0;
    for (int i = 0; i < count; ++i) {
        const double s = static_cast<double>(samples[i]) / 32768.0;
        sumSq += s * s;
    }
    return qBound(0.0, std::sqrt(sumSq / static_cast<double>(count)), 1.0);
}

void AudioMeterController::connectProjectGrids()
{
    if (!m_project || !m_project->tabModel())
        return;

    SoundboardTabModel *tabs = m_project->tabModel();
    for (int t = 0; t < tabs->count(); ++t) {
        SoundboardGridModel *grid = tabs->gridModelAt(t);
        if (!grid)
            continue;
        QObject::disconnect(grid, nullptr, this, nullptr);
        connect(grid, &QAbstractItemModel::dataChanged, this,
                [this](const QModelIndex &, const QModelIndex &, const QList<int> &roles) {
                    if (roles.isEmpty() ||
                        roles.contains(SoundboardGridModel::PlaybackStateRole) ||
                        roles.contains(SoundboardGridModel::PositionMsRole) ||
                        roles.contains(SoundboardGridModel::VolumeRole)) {
                        ensureTickingIfNeeded();
                    }
                });
        connect(grid, &QAbstractItemModel::rowsInserted, this, &AudioMeterController::ensureTickingIfNeeded);
        connect(grid, &QAbstractItemModel::rowsRemoved, this, &AudioMeterController::ensureTickingIfNeeded);
    }
    ensureTickingIfNeeded();
}

void AudioMeterController::ensureTickingIfNeeded()
{
    if (m_simulatedMode)
        return;

    bool anyPlaying = false;
    computeSfxLinear(&anyPlaying);

    const bool hasDecayRemaining = (m_micLevel > 0.0 || m_micPeak > 0.0 ||
                                    m_sfxLevel > 0.0 || m_sfxPeak > 0.0 ||
                                    m_monLevel > 0.0 || m_monPeak > 0.0);
    if (m_micMonitorActive || anyPlaying || hasDecayRemaining) {
        if (!m_tickTimer.isActive()) {
            m_tickTimer.start();
        }
    }
}

void AudioMeterController::updateCaptureState()
{
    if (m_simulatedMode)
        return;

    const bool routingActive = m_routing && m_routing->isRouting();
    const bool wantsMicCapture = !m_headless && (m_micMonitorEnabled || routingActive || (m_project && m_project->autoDuckEnabled()));

    if (!wantsMicCapture) {
        stopCapture();
        if (m_micMonitorActive || m_micStatusText != tr("Paused")) {
            m_micMonitorActive = false;
            m_micStatusText = tr("Paused");
            emit micMonitorActiveChanged();
        }
        ensureTickingIfNeeded();
        return;
    }

    const QAudioDevice dev = resolveCaptureDevice();
    if (dev.isNull()) {
        stopCapture();
        if (m_micMonitorActive || m_micStatusText != tr("No Mic")) {
            m_micMonitorActive = false;
            m_micStatusText = tr("No Mic");
            emit micMonitorActiveChanged();
        }
        ensureTickingIfNeeded();
        return;
    }

    if (m_audioSource && m_activeDeviceId == dev.id() &&
        (m_audioSource->state() == QAudio::ActiveState || m_audioSource->state() == QAudio::IdleState)) {
        if (!m_micMonitorActive || m_micStatusText != tr("Active")) {
            m_micMonitorActive = true;
            m_micStatusText = tr("Active");
            emit micMonitorActiveChanged();
        }
        ensureTickingIfNeeded();
        return;
    }

    startCapture(dev);
}

void AudioMeterController::startCapture(const QAudioDevice &device)
{
    stopCapture();

    QAudioFormat format;
    format.setSampleRate(16000);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);

    if (!device.isFormatSupported(format)) {
        format = device.preferredFormat();
        if (format.channelCount() <= 0) format.setChannelCount(1);
        if (format.sampleRate() <= 0) format.setSampleRate(16000);
        if (format.sampleFormat() == QAudioFormat::Unknown) format.setSampleFormat(QAudioFormat::Int16);
    }

    m_captureSink = new MeterCaptureSink(format.sampleFormat(), this);
    if (!m_captureSink->open(QIODevice::WriteOnly)) {
        delete m_captureSink;
        m_captureSink = nullptr;
        m_micMonitorActive = false;
        m_micStatusText = tr("Unavailable");
        emit micMonitorActiveChanged();
        return;
    }

    m_audioSource = new QAudioSource(device, format, this);
    m_audioSource->setBufferSize(4096);
    m_activeDeviceId = device.id();

    connect(m_audioSource, &QAudioSource::stateChanged, this, [this](QAudio::State state) {
        if (state == QAudio::StoppedState && m_audioSource && m_audioSource->error() != QAudio::NoError) {
            stopCapture();
            m_micMonitorActive = false;
            m_micStatusText = tr("No Mic");
            emit micMonitorActiveChanged();
        }
    });

    m_audioSource->start(m_captureSink);

    const bool started = (m_audioSource->error() == QAudio::NoError &&
                          (m_audioSource->state() == QAudio::ActiveState || m_audioSource->state() == QAudio::IdleState));
    if (!started) {
        stopCapture();
        m_micMonitorActive = false;
        m_micStatusText = tr("No Mic");
        emit micMonitorActiveChanged();
        return;
    }

    m_micMonitorActive = true;
    m_micStatusText = tr("Active");
    emit micMonitorActiveChanged();
    ensureTickingIfNeeded();
}

void AudioMeterController::stopCapture()
{
    if (m_audioSource) {
        m_audioSource->disconnect(this);
        m_audioSource->stop();
        delete m_audioSource;
        m_audioSource = nullptr;
    }
    if (m_captureSink) {
        m_captureSink->close();
        delete m_captureSink;
        m_captureSink = nullptr;
    }
    m_activeDeviceId.clear();
    m_pendingMicLinear = 0.0;
}

bool AudioMeterController::isVirtualCasterDevice(const QAudioDevice &device)
{
    const QString desc = device.description();
    const QString id = QString::fromUtf8(device.id());
    return desc.contains(QStringLiteral("Virtual Microphone"), Qt::CaseInsensitive) ||
           desc.contains(QStringLiteral("Caster Soundboard"), Qt::CaseInsensitive) ||
           desc.contains(QStringLiteral("Caster_Soundboard"), Qt::CaseInsensitive) ||
           desc.contains(QStringLiteral("Caster Virtual Mic"), Qt::CaseInsensitive) ||
           id.startsWith(QStringLiteral("VirtualMic"), Qt::CaseInsensitive) ||
           id.startsWith(QStringLiteral("SoundboardSink"), Qt::CaseInsensitive) ||
           id.endsWith(QStringLiteral(".monitor"), Qt::CaseInsensitive) ||
           Audio::VirtualCableDetector::isVirtualCableInputLabel(desc);
}

QAudioDevice AudioMeterController::resolveCaptureDevice() const
{
    const auto inputs = QMediaDevices::audioInputs();
    if (inputs.isEmpty())
        return QAudioDevice();

    if (m_routing) {
        const QString selected = m_routing->selectedMicrophone().trimmed();
        if (!selected.isEmpty() &&
            selected != tr("None / Disconnected") &&
            selected != QStringLiteral("None / Disconnected")) {
            // Exact match first
            for (const auto &dev : inputs) {
                if (isVirtualCasterDevice(dev)) continue;
                if (dev.description() == selected || QString::fromUtf8(dev.id()) == selected) {
                    return dev;
                }
            }
            // Fuzzy token match (PipeWire card — port labels vs Qt descriptions)
            const QString selectedLower = selected.toLower();
            const QStringList words = selectedLower.split(QRegularExpression("[^a-z0-9]+"), Qt::SkipEmptyParts);
            for (const auto &dev : inputs) {
                if (isVirtualCasterDevice(dev)) continue;
                const QString descLower = dev.description().toLower();
                if (descLower.contains(selectedLower) || selectedLower.contains(descLower)) {
                    return dev;
                }
                for (const QString &w : words) {
                    if (w.length() >= 4 && w != QStringLiteral("microphone") && w != QStringLiteral("analog") &&
                        descLower.contains(w)) {
                        return dev;
                    }
                }
            }
        }
    }

    const QAudioDevice def = QMediaDevices::defaultAudioInput();
    if (!def.isNull() && !isVirtualCasterDevice(def)) {
        return def;
    }

    for (const auto &dev : inputs) {
        if (!isVirtualCasterDevice(dev)) {
            return dev;
        }
    }

    return QAudioDevice();
}

double AudioMeterController::computeSfxLinear(bool *anyPlaying, bool applyMaster) const
{
    if (anyPlaying) {
        *anyPlaying = false;
    }
    if (!m_project || !m_project->tabModel())
        return 0.0;

    double sumSq = 0.0;
    bool playing = false;
    SoundboardTabModel *tabs = m_project->tabModel();
    for (int t = 0; t < tabs->count(); ++t) {
        SoundboardGridModel *grid = tabs->gridModelAt(t);
        if (!grid) continue;
        for (SoundTileController *tile : grid->tiles()) {
            if (!tile || tile->playbackState() != QMediaPlayer::PlayingState)
                continue;
            playing = true;
            const double amp = tile->currentOutputAmplitude();
            sumSq += amp * amp;
        }
    }

    if (anyPlaying) {
        *anyPlaying = playing;
    }
    if (!applyMaster) {
        return qMin(1.0, std::sqrt(sumSq));
    }
    const qreal master = m_project->isSfxMuted() ? 0.0 : m_project->masterVolume();
    return qMin(1.0, std::sqrt(sumSq) * master);
}

void AudioMeterController::onTick()
{
    if (m_simulatedMode)
        return;

    const bool routingActive = m_routing && m_routing->isRouting();
    const double rawMicLinear = m_micMonitorActive ? m_pendingMicLinear : 0.0;
    m_pendingMicLinear = 0.0;

    bool anyPlaying = false;
    double sfxLinear = 0.0;
    double monLinear = 0.0;
    double micLinear = rawMicLinear;

    if (routingActive) {
        const double rawSfx = computeSfxLinear(&anyPlaying, false);
        sfxLinear = m_routing->sfxToMicMuted() ? 0.0 : qMin(1.0, rawSfx * m_routing->sfxToMicVolume());
        monLinear = (!m_routing->monitorSoundboard() || m_routing->monitorMuted())
            ? 0.0
            : qMin(1.0, rawSfx * m_routing->monitorVolume());
        micLinear = m_routing->micPassthroughMuted() ? 0.0 : qMin(1.0, rawMicLinear * m_routing->micMixVolume());
    } else {
        sfxLinear = computeSfxLinear(&anyPlaying, true);
        monLinear = 0.0;
    }

    const qreal targetMic = m_micMonitorActive ? linearToNormalizedDb(micLinear) : 0.0;
    const qreal targetSfx = linearToNormalizedDb(sfxLinear);
    const qreal targetMon = linearToNormalizedDb(monLinear);

    const qreal prevMicLevel = m_micLevel;
    const qreal prevMicPeak = m_micPeak;
    const bool prevVoice = m_voiceActive;
    const qreal prevSfxLevel = m_sfxLevel;
    const qreal prevSfxPeak = m_sfxPeak;
    const bool prevSfxActive = m_sfxActive;
    const qreal prevMonLevel = m_monLevel;
    const qreal prevMonPeak = m_monPeak;
    const bool prevMonActive = m_monitorActive;

    stepMeterChannel(targetMic, m_micLevel, m_micPeak, m_micHoldTicks, m_micDb);
    m_voiceActive = m_micMonitorActive && (m_micLevel > kVoiceActiveThreshold);

    stepMeterChannel(targetSfx, m_sfxLevel, m_sfxPeak, m_sfxHoldTicks, m_sfxDb);
    m_sfxActive = (m_sfxLevel > 0.02);

    stepMeterChannel(targetMon, m_monLevel, m_monPeak, m_monHoldTicks, m_monDb);
    m_monitorActive = (m_monLevel > 0.02);

    if (m_project && m_project->autoDuckEnabled()) {
        const bool micMuted = routingActive && m_routing && m_routing->micPassthroughMuted();
        m_project->processVoiceLevelDb((m_micMonitorActive && !micMuted) ? m_micDb : -60.0, m_tickTimer.interval());
    }

    if (!qFuzzyCompare(prevMicLevel + 1.0, m_micLevel + 1.0) ||
        !qFuzzyCompare(prevMicPeak + 1.0, m_micPeak + 1.0) ||
        prevVoice != m_voiceActive ||
        !qFuzzyCompare(prevSfxLevel + 1.0, m_sfxLevel + 1.0) ||
        !qFuzzyCompare(prevSfxPeak + 1.0, m_sfxPeak + 1.0) ||
        prevSfxActive != m_sfxActive ||
        !qFuzzyCompare(prevMonLevel + 1.0, m_monLevel + 1.0) ||
        !qFuzzyCompare(prevMonPeak + 1.0, m_monPeak + 1.0) ||
        prevMonActive != m_monitorActive) {
        emit levelsChanged();
    }

    if (!m_micMonitorActive && !anyPlaying &&
        m_micLevel <= 0.0 && m_micPeak <= 0.0 &&
        m_sfxLevel <= 0.0 && m_sfxPeak <= 0.0 &&
        m_monLevel <= 0.0 && m_monPeak <= 0.0) {
        m_tickTimer.stop();
    }
}
