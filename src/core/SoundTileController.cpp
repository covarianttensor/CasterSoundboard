#include "SoundTileController.h"
#include <QFileInfo>
#include <QCoreApplication>
#include <QUuid>
#include <QMediaMetaData>
#include <QFile>
#include <QStandardPaths>
#include <QProcess>
#include <QRegularExpression>
#include <QVector>
#include <QtMath>
#include <QDebug>
#include <cmath>
#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
QString findFfmpegExecutable()
{
    if (QCoreApplication::instance()) {
#ifdef Q_OS_WIN
        const QString bundled = QCoreApplication::applicationDirPath() + QStringLiteral("/ffmpeg.exe");
#else
        const QString bundled = QCoreApplication::applicationDirPath() + QStringLiteral("/ffmpeg");
#endif
        const QFileInfo fi(bundled);
        if (fi.exists() && fi.isExecutable()) {
            return bundled;
        }
    }
    return QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
}

QVector<float> computeTrueAmplitudeEnvelope(const qint16 *samples, int totalSamples, int channelStride)
{
    QVector<float> env;
    if (!samples || totalSamples <= 0 || channelStride <= 0)
        return env;

    const int envBins = qBound(120, totalSamples / 100, 600);
    env.resize(envBins);
    for (int b = 0; b < envBins; ++b) {
        int startSample = static_cast<int>((static_cast<qint64>(b) * totalSamples) / envBins);
        int endSample = static_cast<int>((static_cast<qint64>(b + 1) * totalSamples) / envBins);
        if (endSample <= startSample) endSample = startSample + 1;
        if (endSample > totalSamples) endSample = totalSamples;

        double peak = 0.0;
        const int step = qMax(1, (endSample - startSample) / 128);
        for (int s = startSample; s < endSample; s += step) {
            const double absVal = qAbs(static_cast<double>(samples[s * channelStride]));
            if (absVal > peak) peak = absVal;
        }
        env[b] = static_cast<float>(qBound(0.0, peak / 32768.0, 1.0));
    }
    return env;
}
} // namespace

SoundTileController::SoundTileController(QObject *parent)
    : SoundTileController(QUuid::createUuid().toString(QUuid::WithoutBraces), parent)
{
}

SoundTileController::SoundTileController(const QString &id, QObject *parent)
    : QObject(parent)
    , m_id(id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : id)
{
    m_fadeTimer.setInterval(25);
    connect(&m_fadeTimer, &QTimer::timeout, this, &SoundTileController::updateFadeFactor);

    m_idleReleaseTimer.setSingleShot(true);
    m_idleReleaseTimer.setInterval(15000);
    connect(&m_idleReleaseTimer, &QTimer::timeout, this, [this]() {
        if (m_playbackState == QMediaPlayer::StoppedState && !(m_hasVideo && !m_videoOutput.isNull())) {
            releasePlayer();
        }
    });
}

SoundTileController::~SoundTileController()
{
    releaseResources();
}

bool SoundTileController::isLikelyVideoFile(const QString &path)
{
    QString localPath = path.trimmed();
    if (localPath.isEmpty())
        return false;
    if (localPath.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        localPath = QUrl(localPath).toLocalFile();
    } else {
        const QUrl url = QUrl::fromUserInput(localPath);
        if (url.isLocalFile()) {
            localPath = url.toLocalFile();
        }
    }
    const QString suffix = QFileInfo(localPath).suffix().toLower();
    static const QStringList kVideoSuffixes = {
        QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("webm"),
        QStringLiteral("avi"), QStringLiteral("mov"), QStringLiteral("m4v"),
        QStringLiteral("ogv"), QStringLiteral("wmv"), QStringLiteral("flv"),
        QStringLiteral("ts")
    };
    return kVideoSuffixes.contains(suffix);
}

void SoundTileController::ensurePlayerInitialized()
{
    if (m_player)
        return;

    m_player = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(this);
    if (m_hasExplicitAudioDevice && !m_audioDevice.isNull()) {
        m_audioOutput->setDevice(m_audioDevice);
    }
    m_player->setAudioOutput(m_audioOutput);
    updateEffectiveVolume();

    if (!m_videoOutput.isNull()) {
        m_player->setVideoOutput(m_videoOutput.data());
    }

    connect(m_player, &QMediaPlayer::positionChanged, this, &SoundTileController::onPositionChanged);
    connect(m_player, &QMediaPlayer::durationChanged, this, &SoundTileController::onDurationChanged);
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, &SoundTileController::onPlaybackStateChanged);
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, &SoundTileController::onMediaStatusChanged);
    connect(m_player, &QMediaPlayer::tracksChanged, this, &SoundTileController::onTracksChanged);
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &errorString) {
        qWarning().noquote() << QStringLiteral("[SoundTile] Playback error for '%1' (%2): %3")
                                    .arg(m_displayName, m_filePath, errorString);
    });

    if (!m_filePath.isEmpty()) {
        const QUrl url = QUrl::fromUserInput(m_filePath);
        if (url.isLocalFile() || !url.isValid()) {
            m_player->setSource(QUrl::fromLocalFile(m_filePath));
        } else {
            m_player->setSource(url);
        }
    }

    emit playerChanged();
}

void SoundTileController::ensureMonitorPlayerInitialized()
{
    if (!m_hasMonitorOutputDevice || m_monitorAudioDevice.isNull() || m_filePath.isEmpty()) {
        releaseMonitorPlayer();
        return;
    }
    // Never spin up a duplicate player if monitor targets the same device as primary
    if (m_hasExplicitAudioDevice && !m_audioDevice.isNull() && m_monitorAudioDevice.id() == m_audioDevice.id()) {
        releaseMonitorPlayer();
        return;
    }
    if (m_monitorPlayer) {
        return;
    }

    m_monitorPlayer = new QMediaPlayer(this);
    m_monitorAudioOutput = new QAudioOutput(this);
    m_monitorAudioOutput->setDevice(m_monitorAudioDevice);
    m_monitorPlayer->setAudioOutput(m_monitorAudioOutput);
    updateEffectiveVolume();

    const QUrl url = QUrl::fromUserInput(m_filePath);
    if (url.isLocalFile() || !url.isValid()) {
        m_monitorPlayer->setSource(QUrl::fromLocalFile(m_filePath));
    } else {
        m_monitorPlayer->setSource(url);
    }
}

void SoundTileController::releaseMonitorPlayer()
{
    if (m_monitorPlayer) {
        m_monitorPlayer->disconnect(this);
        m_monitorPlayer->stop();
        m_monitorPlayer->setSource(QUrl());
        m_monitorPlayer->setAudioOutput(nullptr);
        delete m_monitorPlayer;
        m_monitorPlayer = nullptr;
    }
    if (m_monitorAudioOutput) {
        delete m_monitorAudioOutput;
        m_monitorAudioOutput = nullptr;
    }
}

void SoundTileController::releasePlayer()
{
    m_idleReleaseTimer.stop();
    m_fadeTimer.stop();
    m_pendingSeekMs = -1;

    releaseMonitorPlayer();

    const bool hadPlayer = (m_player != nullptr || m_audioOutput != nullptr);
    if (m_player) {
        m_player->disconnect(this);
        m_player->stop();
        m_player->setSource(QUrl());
        m_player->setVideoOutput(nullptr);
        m_player->setAudioOutput(nullptr);
        delete m_player;
        m_player = nullptr;
    }
    if (m_audioOutput) {
        delete m_audioOutput;
        m_audioOutput = nullptr;
    }

    if (m_playbackState != QMediaPlayer::StoppedState) {
        m_playbackState = QMediaPlayer::StoppedState;
        emit playbackStateChanged();
    }
    if (hadPlayer) {
        emit playerChanged();
    }
}

void SoundTileController::releaseResources()
{
    if (m_lufsProcess) {
        m_lufsProcess->disconnect(this);
        if (m_lufsProcess->state() != QProcess::NotRunning) {
            m_lufsProcess->kill();
            m_lufsProcess->waitForFinished(500);
        }
        delete m_lufsProcess;
        m_lufsProcess = nullptr;
    }
    if (m_isAnalyzingLoudness) {
        m_isAnalyzingLoudness = false;
        emit isAnalyzingLoudnessChanged();
    }
    releasePlayer();
}

void SoundTileController::setIdleReleaseTimeoutMsForTesting(int ms)
{
    m_idleReleaseTimer.setInterval(qMax(10, ms));
}

void SoundTileController::setFilePath(const QString &path)
{
    if (m_filePath == path)
        return;

    m_filePath = path;
    releasePlayer();

    if (m_lufsProcess) {
        m_lufsProcess->disconnect(this);
        if (m_lufsProcess->state() != QProcess::NotRunning) {
            m_lufsProcess->kill();
        }
        m_lufsProcess->deleteLater();
        m_lufsProcess = nullptr;
    }
    if (m_isAnalyzingLoudness) {
        m_isAnalyzingLoudness = false;
        emit isAnalyzingLoudnessChanged();
    }
    if (std::isfinite(m_measuredLufs)) {
        m_measuredLufs = std::numeric_limits<double>::quiet_NaN();
        updateEffectiveVolume();
        emit measuredLufsChanged();
        emit loudnessGainChanged();
    }

    if (m_positionMs != 0) {
        m_positionMs = 0;
        emit positionMsChanged();
    }
    if (m_durationMs != 0) {
        m_durationMs = 0;
        emit durationMsChanged();
    }
    m_pendingSeekMs = -1;

    const bool videoLikely = isLikelyVideoFile(m_filePath);
    if (m_hasVideo != videoLikely) {
        m_hasVideo = videoLikely;
        emit hasVideoChanged();
    }

    if (m_displayName.isEmpty() || m_displayName == "<Drop File>") {
        autoDetectDisplayName(path);
    }

    updateWaveform();

    // Only instantiate QMediaPlayer eagerly for video tiles that already have a VideoOutput attached,
    // preserving instant video preview after load or dragging to another tab without holding FDs for audio tiles.
    if (!m_filePath.isEmpty() && m_hasVideo && !m_videoOutput.isNull()) {
        ensurePlayerInitialized();
    }

    emit filePathChanged();
    checkFileExists();
}

void SoundTileController::checkFileExists()
{
    bool missing = false;
    const QString trimmed = m_filePath.trimmed();
    if (!trimmed.isEmpty()) {
        const QUrl url = QUrl::fromUserInput(trimmed);
        if (url.isLocalFile()) {
            const QString localPath = url.toLocalFile();
            missing = localPath.isEmpty() || !QFileInfo::exists(localPath);
        } else if (url.scheme().isEmpty() || url.scheme().length() == 1) {
            missing = !QFileInfo::exists(trimmed);
        } else if (trimmed.startsWith(QStringLiteral("/"))) {
            missing = !QFileInfo::exists(trimmed);
        }
    }
    if (m_isFileMissing != missing) {
        m_isFileMissing = missing;
        emit isFileMissingChanged();
    }
}

void SoundTileController::autoDetectDisplayName(const QString &path)
{
    if (path.isEmpty()) {
        setDisplayName("<Drop File>");
        return;
    }
    QFileInfo info(path);
    setDisplayName(info.completeBaseName());
}

void SoundTileController::updateWaveform()
{
    m_envelopeLevels.clear();
    if (m_filePath.isEmpty()) {
        if (!m_waveform.isEmpty()) {
            m_waveform.clear();
            emit waveformChanged();
        }
        return;
    }

    QString localPath = m_filePath;
    if (localPath.startsWith("file://")) {
        localPath = QUrl(localPath).toLocalFile();
    } else {
        QUrl url = QUrl::fromUserInput(localPath);
        if (url.isLocalFile()) {
            localPath = url.toLocalFile();
        }
    }

    QVariantList points;
    constexpr int numBins = 64;

    // First attempt direct WAV parsing if it's a RIFF PCM file
    QFile file(localPath);
    bool parsedDirect = false;
    if (file.open(QIODevice::ReadOnly)) {
        QByteArray header = file.read(12);
        if (header.size() == 12 && header.startsWith("RIFF") && header.mid(8, 4) == "WAVE") {
            quint16 audioFormat = 0;
            quint16 numChannels = 0;
            quint32 sampleRate = 0;
            quint16 blockAlign = 0;
            quint16 bitsPerSample = 0;
            qint64 dataOffset = 0;
            qint64 dataSize = 0;

            while (!file.atEnd()) {
                QByteArray chunkHeader = file.read(8);
                if (chunkHeader.size() < 8) break;
                QByteArray chunkId = chunkHeader.left(4);
                quint32 chunkSize = *reinterpret_cast<const quint32*>(chunkHeader.constData() + 4);

                if (chunkId == "fmt ") {
                    QByteArray fmtData = file.read(chunkSize);
                    if (fmtData.size() >= 16) {
                        audioFormat = *reinterpret_cast<const quint16*>(fmtData.constData());
                        numChannels = *reinterpret_cast<const quint16*>(fmtData.constData() + 2);
                        sampleRate = *reinterpret_cast<const quint32*>(fmtData.constData() + 4);
                        blockAlign = *reinterpret_cast<const quint16*>(fmtData.constData() + 12);
                        bitsPerSample = *reinterpret_cast<const quint16*>(fmtData.constData() + 14);
                    }
                } else if (chunkId == "data") {
                    dataOffset = file.pos();
                    dataSize = chunkSize;
                    break;
                } else {
                    file.seek(file.pos() + chunkSize);
                }
            }

            if (audioFormat == 1 && bitsPerSample == 16 && blockAlign > 0 && dataSize > 0) {
                file.seek(dataOffset);
                QByteArray audioBytes = file.read(dataSize);
                int totalSamples = audioBytes.size() / blockAlign;
                if (totalSamples > 0) {
                    const qint16 *samples = reinterpret_cast<const qint16*>(audioBytes.constData());
                    int channelStride = blockAlign / 2;
                    QVector<double> rawPeaks(numBins, 0.0);
                    double maxPeak = 0.0;

                    for (int b = 0; b < numBins; ++b) {
                        int startSample = static_cast<int>((static_cast<qint64>(b) * totalSamples) / numBins);
                        int endSample = static_cast<int>((static_cast<qint64>(b + 1) * totalSamples) / numBins);
                        if (endSample <= startSample) endSample = startSample + 1;
                        if (endSample > totalSamples) endSample = totalSamples;

                        double peak = 0.0;
                        int step = qMax(1, (endSample - startSample) / 256);
                        for (int s = startSample; s < endSample; s += step) {
                            qint16 val = samples[s * channelStride];
                            double absVal = qAbs(static_cast<double>(val));
                            if (absVal > peak) peak = absVal;
                        }
                        rawPeaks[b] = peak;
                        if (peak > maxPeak) maxPeak = peak;
                    }

                    for (int b = 0; b < numBins; ++b) {
                        double norm = (maxPeak > 0.0) ? (rawPeaks[b] / maxPeak) : 0.08;
                        norm = qMax(0.08, qMin(1.0, norm));
                        points.append(norm);
                    }
                    m_envelopeLevels = computeTrueAmplitudeEnvelope(samples, totalSamples, channelStride);
                    if (sampleRate > 0) {
                        const qint64 detectedDurationMs = (static_cast<qint64>(totalSamples) * 1000) / static_cast<qint64>(sampleRate);
                        if (detectedDurationMs > 0) {
                            onDurationChanged(detectedDurationMs);
                        }
                    }
                    parsedDirect = true;
                }
            }
        }
        file.close();
    }

    // Fallback: If not PCM WAV (e.g. MP3, OGG, FLAC, M4A, video files with audio tracks, etc.), decode downsampled PCM via ffmpeg
    if (!parsedDirect && !localPath.isEmpty() && QFileInfo::exists(localPath)) {
        QString ffmpegBin = findFfmpegExecutable();
        QStringList ffmpegArgs;
        ffmpegArgs << QStringLiteral("-v") << QStringLiteral("error")
                   << QStringLiteral("-threads") << QStringLiteral("4")
                   << QStringLiteral("-i") << localPath
                   << QStringLiteral("-vn") << QStringLiteral("-ac") << QStringLiteral("1")
                   << QStringLiteral("-ar") << QStringLiteral("2000")
                   << QStringLiteral("-f") << QStringLiteral("s16le") << QStringLiteral("-");

        if (ffmpegBin.isEmpty() && QFile::exists(QStringLiteral("/.flatpak-info"))) {
            const auto flatpakSpawn = QStandardPaths::findExecutable(QStringLiteral("flatpak-spawn"));
            if (!flatpakSpawn.isEmpty()) {
                ffmpegBin = flatpakSpawn;
                ffmpegArgs.prepend(QStringLiteral("ffmpeg"));
                ffmpegArgs.prepend(QStringLiteral("--host"));
            }
        }
        if (!ffmpegBin.isEmpty()) {
            QProcess proc;
#ifdef Q_OS_WIN
            proc.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
                args->flags |= CREATE_NO_WINDOW;
            });
#endif
            proc.start(ffmpegBin, ffmpegArgs);
            if (proc.waitForFinished(5000)) {
                QByteArray pcmData = proc.readAllStandardOutput();
                int totalSamples = pcmData.size() / 2;
                if (totalSamples > 0) {
                    const qint16 *samples = reinterpret_cast<const qint16*>(pcmData.constData());
                    QVector<double> rawPeaks(numBins, 0.0);
                    double maxPeak = 0.0;

                    for (int b = 0; b < numBins; ++b) {
                        int startSample = static_cast<int>((static_cast<qint64>(b) * totalSamples) / numBins);
                        int endSample = static_cast<int>((static_cast<qint64>(b + 1) * totalSamples) / numBins);
                        if (endSample <= startSample) endSample = startSample + 1;
                        if (endSample > totalSamples) endSample = totalSamples;

                        double peak = 0.0;
                        int step = qMax(1, (endSample - startSample) / 128);
                        for (int s = startSample; s < endSample; s += step) {
                            double absVal = qAbs(static_cast<double>(samples[s]));
                            if (absVal > peak) peak = absVal;
                        }
                        rawPeaks[b] = peak;
                        if (peak > maxPeak) maxPeak = peak;
                    }

                    for (int b = 0; b < numBins; ++b) {
                        double norm = (maxPeak > 0.0) ? (rawPeaks[b] / maxPeak) : 0.08;
                        norm = qMax(0.08, qMin(1.0, norm));
                        points.append(norm);
                    }
                    m_envelopeLevels = computeTrueAmplitudeEnvelope(samples, totalSamples, 1);
                    const qint64 detectedDurationMs = (static_cast<qint64>(totalSamples) * 1000) / 2000;
                    if (detectedDurationMs > 0) {
                        onDurationChanged(detectedDurationMs);
                    }
                }
            } else {
                proc.kill();
                proc.waitForFinished(500);
            }
        }
    }

    if (m_waveform != points) {
        m_waveform = points;
        emit waveformChanged();
    }
}

void SoundTileController::setDisplayName(const QString &name)
{
    if (m_displayName == name)
        return;

    m_displayName = name;
    emit displayNameChanged();
}

QKeySequence SoundTileController::parseHotkeyString(const QString &hotkeyString)
{
    const QString trimmed = hotkeyString.trimmed();
    if (trimmed.isEmpty())
        return QKeySequence();

    auto isValidSequence = [](const QKeySequence &seq) {
        if (seq.isEmpty())
            return false;
        for (int i = 0; i < seq.count(); ++i) {
            const int key = static_cast<int>(seq[i].key());
            if (key == 0 || key == Qt::Key_unknown)
                return false;
        }
        return true;
    };

    const QKeySequence portable = QKeySequence::fromString(trimmed, QKeySequence::PortableText);
    if (isValidSequence(portable))
        return portable;

    const QKeySequence native = QKeySequence::fromString(trimmed, QKeySequence::NativeText);
    if (isValidSequence(native))
        return native;

    // Fallback for localized modifier/key names written by older NativeText builds (e.g. French/German)
    static const QHash<QString, QString> kLocalizedTokenMap = {
        {QStringLiteral("maj"), QStringLiteral("Shift")},
        {QStringLiteral("ctrl"), QStringLiteral("Ctrl")},
        {QStringLiteral("strg"), QStringLiteral("Ctrl")},
        {QStringLiteral("umschalt"), QStringLiteral("Shift")},
        {QStringLiteral("espace"), QStringLiteral("Space")},
        {QStringLiteral("leertaste"), QStringLiteral("Space")},
        {QStringLiteral("suppr"), QStringLiteral("Del")},
        {QStringLiteral("entf"), QStringLiteral("Del")},
        {QStringLiteral("échap"), QStringLiteral("Esc")},
        {QStringLiteral("echap"), QStringLiteral("Esc")},
        {QStringLiteral("entrée"), QStringLiteral("Return")},
        {QStringLiteral("entree"), QStringLiteral("Return")},
        {QStringLiteral("retour arrière"), QStringLiteral("Backspace")},
        {QStringLiteral("retour arriere"), QStringLiteral("Backspace")},
        {QStringLiteral("origine"), QStringLiteral("Home")},
        {QStringLiteral("fin"), QStringLiteral("End")},
        {QStringLiteral("pg. préc."), QStringLiteral("PgUp")},
        {QStringLiteral("pg. prec."), QStringLiteral("PgUp")},
        {QStringLiteral("pg. suiv."), QStringLiteral("PgDown")},
        {QStringLiteral("insér"), QStringLiteral("Ins")},
        {QStringLiteral("inser"), QStringLiteral("Ins")}
    };

    QStringList parts = trimmed.split(QLatin1Char('+'));
    bool mappedAny = false;
    for (QString &part : parts) {
        const QString key = part.trimmed().toLower();
        if (kLocalizedTokenMap.contains(key)) {
            part = kLocalizedTokenMap.value(key);
            mappedAny = true;
        } else {
            part = part.trimmed();
        }
    }
    if (mappedAny) {
        const QKeySequence normalized = QKeySequence::fromString(parts.join(QLatin1Char('+')), QKeySequence::PortableText);
        if (isValidSequence(normalized))
            return normalized;
    }

    return QKeySequence();
}

void SoundTileController::setHotkey(const QString &hotkeyString)
{
    const QKeySequence parsed = parseHotkeyString(hotkeyString);
    if (!hotkeyString.trimmed().isEmpty() && parsed.isEmpty()) {
        qWarning().noquote() << QStringLiteral("[Hotkey] Failed to parse hotkey '%1' for tile '%2'")
                                    .arg(hotkeyString.trimmed(), m_displayName);
    }
    setKeySequence(parsed);
}

void SoundTileController::setKeySequence(const QKeySequence &seq)
{
    if (m_hotkey == seq)
        return;

    m_hotkey = seq;
    emit hotkeyChanged();
}

void SoundTileController::setVolume(qreal vol)
{
    vol = qBound(0.0, vol, 1.0);
    if (qFuzzyCompare(m_volume, vol))
        return;

    m_volume = vol;
    updateEffectiveVolume();
    emit volumeChanged();
}

void SoundTileController::setDuckingAttenuation(qreal factor)
{
    factor = qBound(0.0, factor, 1.0);
    if (qFuzzyCompare(m_duckingFactor, factor))
        return;

    m_duckingFactor = factor;
    updateEffectiveVolume();
}

void SoundTileController::setMasterGain(qreal factor)
{
    factor = qBound(0.0, factor, 1.0);
    if (qFuzzyCompare(m_masterFactor, factor))
        return;

    m_masterFactor = factor;
    updateEffectiveVolume();
}

qreal SoundTileController::effectiveVolume() const
{
    return qBound<qreal>(0.0, m_volume * m_duckingFactor * m_masterFactor * loudnessGain() * m_fadeFactor, 1.0);
}

void SoundTileController::updateEffectiveVolume()
{
    const qreal base = effectiveVolume();
    if (m_audioOutput) {
        m_audioOutput->setVolume(static_cast<float>(qBound<qreal>(0.0, base * m_primaryOutputGain, 1.0)));
    }
    if (m_monitorAudioOutput) {
        m_monitorAudioOutput->setVolume(static_cast<float>(qBound<qreal>(0.0, base * m_monitorOutputGain, 1.0)));
    }
}

void SoundTileController::updateFadeFactor()
{
    qreal next = 1.0;
    if (m_playbackState == QMediaPlayer::PlayingState && (m_fadeInMs > 0 || m_fadeOutMs > 0)) {
        const qint64 startMs = m_hasCueRegion ? m_cueBeginMs : 0;
        const qint64 endMs = (m_hasCueRegion && m_cueEndMs > startMs) ? m_cueEndMs : m_durationMs;
        const qint64 posMs = m_player ? m_player->position() : m_positionMs;
        next = computeFadeGain(posMs, startMs, endMs, m_fadeInMs, m_fadeOutMs);
    }

    if (!qFuzzyCompare(m_fadeFactor + 1.0, next + 1.0)) {
        m_fadeFactor = next;
    } else {
        m_fadeFactor = next;
    }
    updateEffectiveVolume();
}

qreal SoundTileController::computeFadeGain(qint64 positionMs, qint64 startMs, qint64 endMs, int fadeInMs, int fadeOutMs)
{
    qreal inGain = 1.0;
    if (fadeInMs > 0) {
        inGain = qBound<qreal>(0.0, static_cast<double>(positionMs - startMs) / static_cast<double>(fadeInMs), 1.0);
    }
    qreal outGain = 1.0;
    if (fadeOutMs > 0 && endMs > startMs) {
        outGain = qBound<qreal>(0.0, static_cast<double>(endMs - positionMs) / static_cast<double>(fadeOutMs), 1.0);
    }
    return qMin(inGain, outGain);
}

bool SoundTileController::hasMeasuredLufs() const
{
    return std::isfinite(m_measuredLufs);
}

qreal SoundTileController::loudnessGain() const
{
    return computeLoudnessGain(m_measuredLufs, m_normTargetLufs, m_normEnabled);
}

qreal SoundTileController::loudnessAdjustmentDb() const
{
    if (!m_normEnabled || !hasMeasuredLufs()) {
        return 0.0;
    }
    const qreal gain = loudnessGain();
    if (gain <= 0.0) {
        return 0.0;
    }
    return 20.0 * std::log10(gain);
}

void SoundTileController::setMeasuredLufs(double lufs)
{
    const bool wasFinite = std::isfinite(m_measuredLufs);
    const bool nowFinite = std::isfinite(lufs);
    if (!wasFinite && !nowFinite) {
        return;
    }
    if (wasFinite && nowFinite && qFuzzyCompare(m_measuredLufs, lufs)) {
        return;
    }
    m_measuredLufs = lufs;
    updateEffectiveVolume();
    emit measuredLufsChanged();
    emit loudnessGainChanged();
}

void SoundTileController::setNormalizationConfig(bool enabled, double targetLufs)
{
    targetLufs = qBound(-24.0, targetLufs, -6.0);
    if (m_normEnabled == enabled && qFuzzyCompare(m_normTargetLufs, targetLufs)) {
        return;
    }
    m_normEnabled = enabled;
    m_normTargetLufs = targetLufs;
    updateEffectiveVolume();
    emit loudnessGainChanged();
}

double SoundTileController::parseEbur128IntegratedLufs(const QString &ffmpegStderr)
{
    const qint64 summaryIdx = ffmpegStderr.lastIndexOf(QStringLiteral("Summary:"));
    const QString searchRegion = (summaryIdx >= 0) ? ffmpegStderr.mid(summaryIdx) : ffmpegStderr;

    static const QRegularExpression re(QStringLiteral(R"(\bI:\s*([-+]?\d+(?:\.\d+)?)\s*LUFS\b)"));
    QRegularExpressionMatchIterator it = re.globalMatch(searchRegion);
    QRegularExpressionMatch lastMatch;
    while (it.hasNext()) {
        lastMatch = it.next();
    }
    if (!lastMatch.hasMatch()) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    bool ok = false;
    const double val = lastMatch.captured(1).toDouble(&ok);
    if (!ok || !std::isfinite(val) || val <= -70.0) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return val;
}

qreal SoundTileController::computeLoudnessGain(double measuredLufs, double targetLufs, bool enabled)
{
    if (!enabled || !std::isfinite(measuredLufs) || !std::isfinite(targetLufs)) {
        return 1.0;
    }
    const double linear = std::pow(10.0, (targetLufs - measuredLufs) / 20.0);
    return qBound<qreal>(0.1, linear, 2.0);
}

void SoundTileController::analyzeLoudness()
{
    if (m_filePath.isEmpty()) {
        return;
    }

    QString localPath = m_filePath;
    if (localPath.startsWith(QStringLiteral("file://"))) {
        localPath = QUrl(localPath).toLocalFile();
    } else {
        QUrl url = QUrl::fromUserInput(localPath);
        if (url.isLocalFile()) {
            localPath = url.toLocalFile();
        }
    }

    if (localPath.isEmpty() || !QFileInfo::exists(localPath)) {
        return;
    }

    if (m_lufsProcess) {
        m_lufsProcess->disconnect(this);
        if (m_lufsProcess->state() != QProcess::NotRunning) {
            m_lufsProcess->kill();
        }
        m_lufsProcess->deleteLater();
        m_lufsProcess = nullptr;
    }

    QString ffmpegBin = findFfmpegExecutable();
    QStringList ffmpegArgs{
        QStringLiteral("-nostats"),
        QStringLiteral("-i"), localPath,
        QStringLiteral("-vn"),
        QStringLiteral("-af"), QStringLiteral("ebur128=framelog=quiet"),
        QStringLiteral("-f"), QStringLiteral("null"),
        QStringLiteral("-")
    };

    if (ffmpegBin.isEmpty() && QFile::exists(QStringLiteral("/.flatpak-info"))) {
        const QString flatpakSpawn = QStandardPaths::findExecutable(QStringLiteral("flatpak-spawn"));
        if (!flatpakSpawn.isEmpty()) {
            ffmpegBin = flatpakSpawn;
            ffmpegArgs.prepend(QStringLiteral("ffmpeg"));
            ffmpegArgs.prepend(QStringLiteral("--host"));
        }
    }

    if (ffmpegBin.isEmpty()) {
        return;
    }

    m_lufsProcess = new QProcess(this);
    if (!m_isAnalyzingLoudness) {
        m_isAnalyzingLoudness = true;
        emit isAnalyzingLoudnessChanged();
    }

    QProcess *proc = m_lufsProcess;
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc](int exitCode, QProcess::ExitStatus exitStatus) {
        const QString errOutput = QString::fromUtf8(proc->readAllStandardError());
        if (m_lufsProcess == proc) {
            m_lufsProcess = nullptr;
        }
        proc->deleteLater();

        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            const double lufs = parseEbur128IntegratedLufs(errOutput);
            if (std::isfinite(lufs)) {
                setMeasuredLufs(lufs);
            }
        }

        if (m_isAnalyzingLoudness) {
            m_isAnalyzingLoudness = false;
            emit isAnalyzingLoudnessChanged();
        }
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
        if (m_lufsProcess == proc) {
            m_lufsProcess = nullptr;
        }
        proc->deleteLater();
        if (m_isAnalyzingLoudness) {
            m_isAnalyzingLoudness = false;
            emit isAnalyzingLoudnessChanged();
        }
    });

#ifdef Q_OS_WIN
    proc->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
        args->flags |= CREATE_NO_WINDOW;
    });
#endif
    proc->start(ffmpegBin, ffmpegArgs);
}

void SoundTileController::setIsLooped(bool loop)
{
    if (m_isLooped == loop)
        return;

    m_isLooped = loop;
    emit isLoopedChanged();
}

void SoundTileController::setTriggerStyle(TriggerStyle style)
{
    if (m_triggerStyle == style)
        return;

    m_triggerStyle = style;
    emit triggerStyleChanged();
}

void SoundTileController::setHasCueRegion(bool enabled)
{
    if (m_hasCueRegion == enabled)
        return;

    m_hasCueRegion = enabled;
    emit hasCueRegionChanged();
}

void SoundTileController::setCueBeginMs(qint64 ms)
{
    ms = qMax(qint64(0), ms);
    if (m_cueBeginMs == ms)
        return;

    m_cueBeginMs = ms;
    emit cueBeginMsChanged();
}

void SoundTileController::setCueEndMs(qint64 ms)
{
    ms = qMax(qint64(0), ms);
    if (m_cueEndMs == ms)
        return;

    m_cueEndMs = ms;
    emit cueEndMsChanged();
}

void SoundTileController::setFadeInMs(int ms)
{
    ms = qBound(0, ms, 10000);
    if (m_fadeInMs == ms)
        return;

    m_fadeInMs = ms;
    updateFadeFactor();
    if (m_playbackState == QMediaPlayer::PlayingState && (m_fadeInMs > 0 || m_fadeOutMs > 0)) {
        if (!m_fadeTimer.isActive()) m_fadeTimer.start();
    } else {
        m_fadeTimer.stop();
    }
    emit fadeInMsChanged();
}

void SoundTileController::setFadeOutMs(int ms)
{
    ms = qBound(0, ms, 10000);
    if (m_fadeOutMs == ms)
        return;

    m_fadeOutMs = ms;
    updateFadeFactor();
    if (m_playbackState == QMediaPlayer::PlayingState && (m_fadeInMs > 0 || m_fadeOutMs > 0)) {
        if (!m_fadeTimer.isActive()) m_fadeTimer.start();
    } else {
        m_fadeTimer.stop();
    }
    emit fadeOutMsChanged();
}

void SoundTileController::setColor(const QString &c)
{
    if (m_color == c)
        return;

    m_color = c;
    emit colorChanged();
}

QAudioDevice SoundTileController::audioOutputDevice() const
{
    return m_audioOutput ? m_audioOutput->device() : m_audioDevice;
}

qreal SoundTileController::currentOutputAmplitude() const
{
    if (m_playbackState != QMediaPlayer::PlayingState) {
        return 0.0;
    }

    qreal amp = 0.5;
    if (!m_envelopeLevels.isEmpty() && m_durationMs > 0) {
        const double progress = qBound(0.0, static_cast<double>(m_positionMs) / static_cast<double>(m_durationMs), 1.0);
        const double pos = progress * static_cast<double>(m_envelopeLevels.size() - 1);
        const int idx0 = static_cast<int>(std::floor(pos));
        const int idx1 = qMin(m_envelopeLevels.size() - 1, idx0 + 1);
        const double frac = pos - static_cast<double>(idx0);
        const double a0 = static_cast<double>(m_envelopeLevels.at(idx0));
        const double a1 = static_cast<double>(m_envelopeLevels.at(idx1));
        amp = a0 + (a1 - a0) * frac;
    }

    return qBound(0.0, amp * m_volume * m_duckingFactor * m_masterFactor * loudnessGain() * m_fadeFactor, 1.0);
}

void SoundTileController::setAudioOutputDevice(const QAudioDevice &device)
{
    m_audioDevice = device;
    m_hasExplicitAudioDevice = true;
    if (!m_audioOutput)
        return;

    const bool changed = (m_audioOutput->device().id() != device.id());
    m_audioOutput->setDevice(device);

    // Qt 6.8 FFmpeg/PulseAudio backend workaround: re-attach QAudioOutput while stopped
    // so the next playback opens the newly selected sink rather than reusing a cached stream target.
    if (changed && m_player && m_player->playbackState() == QMediaPlayer::StoppedState) {
        m_player->setAudioOutput(nullptr);
        m_player->setAudioOutput(m_audioOutput);
    }

    if (m_hasMonitorOutputDevice && !m_monitorAudioDevice.isNull() &&
        !device.isNull() && m_monitorAudioDevice.id() == device.id()) {
        releaseMonitorPlayer();
    }
}

void SoundTileController::setMonitorOutputDevice(const QAudioDevice &device)
{
    if (device.isNull()) {
        m_monitorAudioDevice = QAudioDevice();
        m_hasMonitorOutputDevice = false;
        releaseMonitorPlayer();
        return;
    }

    const bool sameAsPrimary = m_hasExplicitAudioDevice && !m_audioDevice.isNull() &&
                               device.id() == m_audioDevice.id();
    m_monitorAudioDevice = device;
    m_hasMonitorOutputDevice = true;

    if (sameAsPrimary) {
        releaseMonitorPlayer();
        return;
    }

    if (m_monitorAudioOutput) {
        const bool changed = (m_monitorAudioOutput->device().id() != device.id());
        m_monitorAudioOutput->setDevice(device);
        if (changed && m_monitorPlayer && m_monitorPlayer->playbackState() == QMediaPlayer::StoppedState) {
            m_monitorPlayer->setAudioOutput(nullptr);
            m_monitorPlayer->setAudioOutput(m_monitorAudioOutput);
        }
    }
}

void SoundTileController::setRoutingGains(qreal primaryGain, qreal monitorGain)
{
    const qreal clampedPrimary = qBound<qreal>(0.0, primaryGain, 1.5);
    const qreal clampedMonitor = qBound<qreal>(0.0, monitorGain, 1.5);
    if (qFuzzyCompare(m_primaryOutputGain + 1.0, clampedPrimary + 1.0) &&
        qFuzzyCompare(m_monitorOutputGain + 1.0, clampedMonitor + 1.0)) {
        return;
    }
    m_primaryOutputGain = clampedPrimary;
    m_monitorOutputGain = clampedMonitor;
    updateEffectiveVolume();
}

void SoundTileController::trigger()
{
    if (m_filePath.isEmpty())
        return;

    switch (m_triggerStyle) {
    case PlayPause:
        if (m_playbackState == QMediaPlayer::PlayingState) {
            pause();
        } else {
            play();
        }
        break;

    case PlayStop:
        if (m_playbackState == QMediaPlayer::PlayingState) {
            stop();
        } else {
            play();
        }
        break;

    case PlayAgain:
    case SoundEffect:
        seek(m_hasCueRegion ? m_cueBeginMs : 0);
        play();
        break;
    }
}

void SoundTileController::play()
{
    play(true);
}

void SoundTileController::play(bool withPtt)
{
    if (m_filePath.isEmpty())
        return;

    if (withPtt && m_playbackCoordinator) {
        m_playbackCoordinator(this, [this]() {
            playDirect();
        });
        return;
    }
    playDirect();
}

void SoundTileController::playDirect()
{
    if (m_filePath.isEmpty())
        return;

    m_idleReleaseTimer.stop();

    // Refresh the bound audio output device immediately prior to playback so
    // "Default System Output" always tracks live desktop default sink changes.
    if (m_outputDeviceResolver) {
        setAudioOutputDevice(m_outputDeviceResolver());
    }
    if (m_monitorDeviceResolver) {
        setMonitorOutputDevice(m_monitorDeviceResolver());
    }

    const bool hadPlayer = (m_player != nullptr);
    const bool wasAtEndOfMedia = (m_player && m_player->mediaStatus() == QMediaPlayer::EndOfMedia);
    qint64 startPos = m_player
                          ? m_player->position()
                          : (m_pendingSeekMs >= 0 ? m_pendingSeekMs : m_positionMs);
    const qint64 resetPos = m_hasCueRegion ? m_cueBeginMs : 0;
    const bool atCueEnd = (m_hasCueRegion && m_cueEndMs > m_cueBeginMs && startPos >= m_cueEndMs);
    const bool atTrackEnd = (m_durationMs > 0 &&
                             (startPos >= m_durationMs ||
                              (m_playbackState == QMediaPlayer::StoppedState &&
                               m_pendingSeekMs < 0 &&
                               startPos >= qMax(qint64(0), m_durationMs - 50))));
    const bool beforeCueBegin = (m_hasCueRegion && startPos < m_cueBeginMs);
    const bool needsRewind = wasAtEndOfMedia || atCueEnd || atTrackEnd || beforeCueBegin;
    if (needsRewind) {
        startPos = resetPos;
    }

    ensurePlayerInitialized();
    if (!m_player)
        return;

    const bool shouldSeek = (needsRewind || !hadPlayer || m_pendingSeekMs >= 0 || m_player->position() != startPos) &&
                            (startPos > 0 || needsRewind || m_player->position() != 0);
    if (shouldSeek) {
        const auto status = m_player->mediaStatus();
        m_player->setPosition(startPos);
        if (status == QMediaPlayer::LoadedMedia ||
            status == QMediaPlayer::BufferedMedia ||
            status == QMediaPlayer::EndOfMedia) {
            m_pendingSeekMs = -1;
        } else {
            m_pendingSeekMs = startPos;
        }
        if (m_positionMs != startPos) {
            m_positionMs = startPos;
            emit positionMsChanged();
        }
    }

    if (m_fadeInMs > 0 || m_fadeOutMs > 0) {
        const qint64 fadeStartMs = m_hasCueRegion ? m_cueBeginMs : 0;
        const qint64 fadeEndMs = (m_hasCueRegion && m_cueEndMs > fadeStartMs) ? m_cueEndMs : m_durationMs;
        m_fadeFactor = computeFadeGain(startPos, fadeStartMs, fadeEndMs, m_fadeInMs, m_fadeOutMs);
        updateEffectiveVolume();
        if (!m_fadeTimer.isActive()) {
            m_fadeTimer.start();
        }
    }

    m_player->play();

    ensureMonitorPlayerInitialized();
    if (m_monitorPlayer) {
        if (startPos > 0 || needsRewind || m_monitorPlayer->position() != startPos) {
            m_monitorPlayer->setPosition(startPos);
        }
        m_monitorPlayer->play();
    }
}

void SoundTileController::pause()
{
    m_fadeTimer.stop();
    if (m_player) {
        m_player->pause();
    }
    if (m_monitorPlayer) {
        m_monitorPlayer->pause();
    }
    if (m_stopCoordinator) {
        m_stopCoordinator(this);
    }
}

void SoundTileController::stop()
{
    m_fadeTimer.stop();
    m_pendingSeekMs = -1;
    if (m_player) {
        m_player->stop();
    }
    if (m_monitorPlayer) {
        m_monitorPlayer->stop();
    }
    m_fadeFactor = 1.0;
    updateEffectiveVolume();
    const qint64 resetPos = m_hasCueRegion ? m_cueBeginMs : 0;
    if (m_player) {
        m_player->setPosition(resetPos);
    }
    if (m_monitorPlayer) {
        m_monitorPlayer->setPosition(resetPos);
    }
    if (m_positionMs != resetPos) {
        m_positionMs = resetPos;
        emit positionMsChanged();
    }
    if (m_playbackState != QMediaPlayer::StoppedState) {
        m_playbackState = QMediaPlayer::StoppedState;
        emit playbackStateChanged();
    }
    if (m_player && !(m_hasVideo && !m_videoOutput.isNull())) {
        m_idleReleaseTimer.start();
    }
    if (m_stopCoordinator) {
        m_stopCoordinator(this);
    }
}

void SoundTileController::seek(qint64 ms)
{
    if (m_durationMs > 0) {
        ms = qBound(qint64(0), ms, m_durationMs);
    } else {
        ms = qMax(qint64(0), ms);
    }
    if (m_player) {
        m_player->setPosition(ms);
    } else {
        m_pendingSeekMs = ms;
    }
    if (m_monitorPlayer) {
        m_monitorPlayer->setPosition(ms);
    }
    m_positionMs = ms;
    updateFadeFactor();
    emit positionMsChanged();
}

void SoundTileController::onPositionChanged(qint64 pos)
{
    m_positionMs = pos;
    if (m_fadeInMs > 0 || m_fadeOutMs > 0) {
        updateFadeFactor();
    }
    emit positionMsChanged();

    // Check cue boundary
    if (m_hasCueRegion && m_cueEndMs > m_cueBeginMs && pos >= m_cueEndMs) {
        if (m_isLooped) {
            if (m_player) {
                m_player->setPosition(m_cueBeginMs);
            }
            if (m_monitorPlayer) {
                m_monitorPlayer->setPosition(m_cueBeginMs);
            }
        } else {
            stop();
            emit playbackFinished();
        }
    }
}

void SoundTileController::onDurationChanged(qint64 dur)
{
    if (dur <= 0 && m_durationMs > 0 && m_player && m_player->mediaStatus() == QMediaPlayer::NoMedia) {
        return;
    }
    if (m_durationMs != dur) {
        m_durationMs = dur;
        emit durationMsChanged();
    }

    if (m_hasCueRegion && m_cueEndMs == 0 && dur > 0) {
        setCueEndMs(dur);
    }
}

void SoundTileController::onPlaybackStateChanged(QMediaPlayer::PlaybackState state)
{
    if (m_playbackState == state)
        return;

    auto oldState = m_playbackState;
    m_playbackState = state;
    if (state == QMediaPlayer::PlayingState) {
        m_idleReleaseTimer.stop();
        if (m_fadeInMs > 0 || m_fadeOutMs > 0) {
            updateFadeFactor();
            if (!m_fadeTimer.isActive()) {
                m_fadeTimer.start();
            }
        }
    } else {
        m_fadeTimer.stop();
        m_fadeFactor = 1.0;
        updateEffectiveVolume();
        if (state == QMediaPlayer::StoppedState && m_player && !(m_hasVideo && !m_videoOutput.isNull())) {
            m_idleReleaseTimer.start();
        }
    }
    emit playbackStateChanged();

    if (oldState == QMediaPlayer::PlayingState && state != QMediaPlayer::PlayingState) {
        if (m_stopCoordinator) {
            m_stopCoordinator(this);
        }
    }
}

void SoundTileController::onMediaStatusChanged(QMediaPlayer::MediaStatus status)
{
    if ((status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia) &&
        m_pendingSeekMs >= 0 && m_player) {
        m_player->setPosition(m_pendingSeekMs);
        m_pendingSeekMs = -1;
    }
    if (status == QMediaPlayer::EndOfMedia) {
        if (m_isLooped) {
            seek(m_hasCueRegion ? m_cueBeginMs : 0);
            if (m_player) {
                m_player->play();
            }
            if (m_monitorPlayer) {
                m_monitorPlayer->play();
            }
        } else {
            const qint64 resetPos = m_hasCueRegion ? m_cueBeginMs : 0;
            m_pendingSeekMs = -1;
            m_playbackState = QMediaPlayer::StoppedState;
            if (m_player) {
                m_player->setPosition(resetPos);
            }
            if (m_monitorPlayer) {
                m_monitorPlayer->stop();
                m_monitorPlayer->setPosition(resetPos);
            }
            if (m_positionMs != resetPos) {
                m_positionMs = resetPos;
                emit positionMsChanged();
            }
            emit playbackStateChanged();
            emit playbackFinished();
            if (m_stopCoordinator) {
                m_stopCoordinator(this);
            }
            if (m_player && !(m_hasVideo && !m_videoOutput.isNull())) {
                m_idleReleaseTimer.start();
            }
        }
    }
}

void SoundTileController::onTracksChanged()
{
    if (!m_player)
        return;
    bool videoDetected = m_player->videoTracks().size() > 0;
    if (m_hasVideo != videoDetected) {
        m_hasVideo = videoDetected;
        emit hasVideoChanged();
    }
}

QJsonObject SoundTileController::toJson() const
{
    QJsonObject json;
    json["id"] = m_id;
    json["filePath"] = m_filePath;
    json["displayName"] = m_displayName;
    json["hotkey"] = m_hotkey.toString(QKeySequence::PortableText);
    json["volume"] = m_volume;
    json["isLooped"] = m_isLooped;
    json["triggerStyle"] = static_cast<int>(m_triggerStyle);
    json["color"] = m_color;
    json["fadeInMs"] = m_fadeInMs;
    json["fadeOutMs"] = m_fadeOutMs;
    if (hasMeasuredLufs()) {
        json["measuredLufs"] = m_measuredLufs;
    }

    QJsonObject cueObj;
    cueObj["enabled"] = m_hasCueRegion;
    cueObj["beginMs"] = m_cueBeginMs;
    cueObj["endMs"] = m_cueEndMs;
    json["cue"] = cueObj;

    return json;
}

bool SoundTileController::fromJson(const QJsonObject &json)
{
    if (json.contains("id")) {
        m_id = json["id"].toString();
    }
    if (json.contains("filePath")) {
        setFilePath(json["filePath"].toString());
    }
    if (json.contains("displayName")) {
        setDisplayName(json["displayName"].toString());
    }
    if (json.contains("hotkey")) {
        setHotkey(json["hotkey"].toString());
    }
    if (json.contains("volume")) {
        setVolume(json["volume"].toDouble(1.0));
    }
    if (json.contains("isLooped")) {
        setIsLooped(json["isLooped"].toBool(false));
    }
    if (json.contains("triggerStyle")) {
        setTriggerStyle(static_cast<TriggerStyle>(json["triggerStyle"].toInt(0)));
    }
    if (json.contains("color")) {
        setColor(json["color"].toString("#3A3D40"));
    }
    setFadeInMs(json.value("fadeInMs").toInt(0));
    setFadeOutMs(json.value("fadeOutMs").toInt(0));
    if (json.contains("cue") && json["cue"].isObject()) {
        QJsonObject cueObj = json["cue"].toObject();
        setHasCueRegion(cueObj["enabled"].toBool(false));
        setCueBeginMs(cueObj["beginMs"].toInteger(0));
        setCueEndMs(cueObj["endMs"].toInteger(0));
    } else if (json.contains("hasCueRegion")) {
        setHasCueRegion(json["hasCueRegion"].toBool(false));
        setCueBeginMs(json["cueBeginMs"].toInteger(0));
        setCueEndMs(json["cueEndMs"].toInteger(0));
    }
    if (json.contains("measuredLufs") && json["measuredLufs"].isDouble()) {
        setMeasuredLufs(json["measuredLufs"].toDouble());
    } else {
        setMeasuredLufs(std::numeric_limits<double>::quiet_NaN());
    }

    return true;
}

void SoundTileController::setVideoOutput(QObject *output)
{
    if (m_videoOutput.data() == output)
        return;

    m_videoOutput = output;
    if (output != nullptr && isLikelyVideoFile(m_filePath) && !m_filePath.isEmpty()) {
        ensurePlayerInitialized();
    }
    if (m_player) {
        m_player->setVideoOutput(output);
    }
    emit videoOutputChanged();
}

QObject* SoundTileController::videoOutput() const
{
    return m_videoOutput.data();
}
