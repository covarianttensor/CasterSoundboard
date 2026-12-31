#include "WindowsMicPassthrough.h"
#include "VirtualCableDetector.h"

#include <QAudioSink>
#include <QAudioSource>
#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QIODevice>
#include <QVector>
#include <QtMath>
#include <algorithm>
#include <cstring>

namespace Audio {
namespace {

bool isAudioHardwareSuppressed()
{
    if (qEnvironmentVariableIsSet("CASTER_DISABLE_SYNTHETIC_INPUT")) {
        return true;
    }
    if (QCoreApplication::instance() &&
        QGuiApplication::platformName().compare(QStringLiteral("offscreen"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    return false;
}

float readSampleAsFloat(const char *base, int byteOffset, QAudioFormat::SampleFormat fmt)
{
    switch (fmt) {
    case QAudioFormat::Int16: {
        qint16 s = 0;
        std::memcpy(&s, base + byteOffset, sizeof(qint16));
        return static_cast<float>(s) / 32768.0f;
    }
    case QAudioFormat::Float: {
        float f = 0.0f;
        std::memcpy(&f, base + byteOffset, sizeof(float));
        return f;
    }
    default:
        return 0.0f;
    }
}

void writeFloatSample(char *base, int byteOffset, float value, QAudioFormat::SampleFormat fmt)
{
    const float clamped = std::clamp(value, -1.0f, 1.0f);
    switch (fmt) {
    case QAudioFormat::Int16: {
        const qint16 s = static_cast<qint16>(qRound(std::clamp(clamped * 32767.0f, -32768.0f, 32767.0f)));
        std::memcpy(base + byteOffset, &s, sizeof(qint16));
        break;
    }
    case QAudioFormat::Float: {
        std::memcpy(base + byteOffset, &clamped, sizeof(float));
        break;
    }
    default:
        break;
    }
}

QAudioFormat pickSupportedFormat(const QAudioDevice &device, int preferredRate, int preferredChannels)
{
    QAudioFormat desired;
    desired.setSampleRate(preferredRate);
    desired.setChannelCount(preferredChannels);
    desired.setSampleFormat(QAudioFormat::Float);
    if (device.isFormatSupported(desired)) {
        return desired;
    }

    desired.setSampleFormat(QAudioFormat::Int16);
    if (device.isFormatSupported(desired)) {
        return desired;
    }

    QAudioFormat pref = device.preferredFormat();
    if (pref.sampleFormat() != QAudioFormat::Float && pref.sampleFormat() != QAudioFormat::Int16) {
        pref.setSampleFormat(QAudioFormat::Float);
        if (!device.isFormatSupported(pref)) {
            pref.setSampleFormat(QAudioFormat::Int16);
        }
    }
    return pref;
}

} // namespace

WindowsMicPassthrough::WindowsMicPassthrough(QObject *parent)
    : QObject(parent)
{
}

WindowsMicPassthrough::~WindowsMicPassthrough()
{
    stop();
}

QByteArray WindowsMicPassthrough::transformPcm(const char *srcData,
                                               int srcBytes,
                                               const QAudioFormat &srcFmt,
                                               const QAudioFormat &dstFmt,
                                               float gain,
                                               bool muted)
{
    if (!srcData || srcBytes <= 0 || !srcFmt.isValid() || !dstFmt.isValid()) {
        return {};
    }

    const int srcCh = srcFmt.channelCount();
    const int dstCh = dstFmt.channelCount();
    const int srcBps = srcFmt.bytesPerSample();
    const int dstBps = dstFmt.bytesPerSample();
    const int srcFrameBytes = srcFmt.bytesPerFrame();
    const int dstFrameBytes = dstFmt.bytesPerFrame();
    if ((srcCh != 1 && srcCh != 2) || (dstCh != 1 && dstCh != 2) ||
        srcFrameBytes <= 0 || dstFrameBytes <= 0 ||
        srcFmt.sampleRate() <= 0 || dstFmt.sampleRate() <= 0) {
        return {};
    }
    if ((srcFmt.sampleFormat() != QAudioFormat::Int16 && srcFmt.sampleFormat() != QAudioFormat::Float) ||
        (dstFmt.sampleFormat() != QAudioFormat::Int16 && dstFmt.sampleFormat() != QAudioFormat::Float)) {
        return {};
    }

    const int srcFrames = srcBytes / srcFrameBytes;
    if (srcFrames <= 0) {
        return {};
    }

    const int dstFrames = (srcFmt.sampleRate() == dstFmt.sampleRate())
        ? srcFrames
        : qMax(1, static_cast<int>(qRound64(static_cast<double>(srcFrames) *
                                            static_cast<double>(dstFmt.sampleRate()) /
                                            static_cast<double>(srcFmt.sampleRate()))));

    QByteArray out(dstFrames * dstFrameBytes, '\0');
    if (muted || gain <= 0.0f) {
        return out;
    }

    // Fast path: identical sample rate
    if (srcFmt.sampleRate() == dstFmt.sampleRate()) {
        for (int i = 0; i < srcFrames; ++i) {
            const int sOff = i * srcFrameBytes;
            const int dOff = i * dstFrameBytes;
            if (srcCh == 1 && dstCh == 1) {
                const float v = readSampleAsFloat(srcData, sOff, srcFmt.sampleFormat()) * gain;
                writeFloatSample(out.data(), dOff, v, dstFmt.sampleFormat());
            } else if (srcCh == 1 && dstCh == 2) {
                const float v = readSampleAsFloat(srcData, sOff, srcFmt.sampleFormat()) * gain;
                writeFloatSample(out.data(), dOff, v, dstFmt.sampleFormat());
                writeFloatSample(out.data(), dOff + dstBps, v, dstFmt.sampleFormat());
            } else if (srcCh == 2 && dstCh == 1) {
                const float l = readSampleAsFloat(srcData, sOff, srcFmt.sampleFormat());
                const float r = readSampleAsFloat(srcData, sOff + srcBps, srcFmt.sampleFormat());
                writeFloatSample(out.data(), dOff, 0.5f * (l + r) * gain, dstFmt.sampleFormat());
            } else {
                const float l = readSampleAsFloat(srcData, sOff, srcFmt.sampleFormat()) * gain;
                const float r = readSampleAsFloat(srcData, sOff + srcBps, srcFmt.sampleFormat()) * gain;
                writeFloatSample(out.data(), dOff, l, dstFmt.sampleFormat());
                writeFloatSample(out.data(), dOff + dstBps, r, dstFmt.sampleFormat());
            }
        }
        return out;
    }

    // Linear resampling path
    const double ratio = (dstFrames > 1)
        ? static_cast<double>(srcFrames - 1) / static_cast<double>(dstFrames - 1)
        : 0.0;
    for (int i = 0; i < dstFrames; ++i) {
        const double srcPos = static_cast<double>(i) * ratio;
        const int idx0 = std::clamp(static_cast<int>(std::floor(srcPos)), 0, srcFrames - 1);
        const int idx1 = qMin(srcFrames - 1, idx0 + 1);
        const float frac = static_cast<float>(srcPos - static_cast<double>(idx0));

        const int sOff0 = idx0 * srcFrameBytes;
        const int sOff1 = idx1 * srcFrameBytes;
        const int dOff = i * dstFrameBytes;

        auto sampleFrameCh = [&](int ch) -> float {
            const float v0 = readSampleAsFloat(srcData, sOff0 + ch * srcBps, srcFmt.sampleFormat());
            const float v1 = readSampleAsFloat(srcData, sOff1 + ch * srcBps, srcFmt.sampleFormat());
            return v0 + (v1 - v0) * frac;
        };

        if (srcCh == 1 && dstCh == 1) {
            writeFloatSample(out.data(), dOff, sampleFrameCh(0) * gain, dstFmt.sampleFormat());
        } else if (srcCh == 1 && dstCh == 2) {
            const float v = sampleFrameCh(0) * gain;
            writeFloatSample(out.data(), dOff, v, dstFmt.sampleFormat());
            writeFloatSample(out.data(), dOff + dstBps, v, dstFmt.sampleFormat());
        } else if (srcCh == 2 && dstCh == 1) {
            const float v = 0.5f * (sampleFrameCh(0) + sampleFrameCh(1)) * gain;
            writeFloatSample(out.data(), dOff, v, dstFmt.sampleFormat());
        } else {
            writeFloatSample(out.data(), dOff, sampleFrameCh(0) * gain, dstFmt.sampleFormat());
            writeFloatSample(out.data(), dOff + dstBps, sampleFrameCh(1) * gain, dstFmt.sampleFormat());
        }
    }

    return out;
}

bool WindowsMicPassthrough::start(const QAudioDevice &micDevice,
                                  const QAudioDevice &virtualCableOutDevice,
                                  qreal gain,
                                  bool muted)
{
    m_gain = static_cast<float>(qBound(0.0, gain, 1.5));
    m_muted = muted;

    if (micDevice.isNull() || virtualCableOutDevice.isNull()) {
        stop();
        m_lastError = tr("Missing microphone or virtual cable output device.");
        return false;
    }

    if (VirtualCableDetector::isFeedbackPair(micDevice.description(), virtualCableOutDevice.description())) {
        stop();
        m_lastError = tr("Refusing to mix '%1' into '%2' to avoid an audio feedback loop.")
                          .arg(micDevice.description(), virtualCableOutDevice.description());
        emit errorOccurred(m_lastError);
        return false;
    }

    // Already running with identical device pair
    if (m_active && m_activeMicId == micDevice.id() && m_activeOutputId == virtualCableOutDevice.id()) {
        return true;
    }

    stop();
    m_lastError.clear();

    if (isAudioHardwareSuppressed()) {
        m_lastError = tr("Software mic passthrough disabled in offscreen/test mode.");
        return false;
    }

    const int targetRate = virtualCableOutDevice.preferredFormat().sampleRate() > 0
        ? virtualCableOutDevice.preferredFormat().sampleRate()
        : 48000;
    m_srcFormat = pickSupportedFormat(micDevice, targetRate, 1);
    m_dstFormat = pickSupportedFormat(virtualCableOutDevice, targetRate, 2);

    if (!m_srcFormat.isValid() || !m_dstFormat.isValid()) {
        m_lastError = tr("Could not negotiate a compatible PCM format for mic passthrough.");
        emit errorOccurred(m_lastError);
        return false;
    }

    m_source = new QAudioSource(micDevice, m_srcFormat, this);
    m_sink = new QAudioSink(virtualCableOutDevice, m_dstFormat, this);

    // Target ~40ms buffers for responsive low-latency mixing without excessive underruns
    const int srcBufBytes = qMax(m_srcFormat.bytesPerFrame() * 256,
                                 (m_srcFormat.sampleRate() / 25) * m_srcFormat.bytesPerFrame());
    const int dstBufBytes = qMax(m_dstFormat.bytesPerFrame() * 256,
                                 (m_dstFormat.sampleRate() / 25) * m_dstFormat.bytesPerFrame());
    m_source->setBufferSize(srcBufBytes);
    m_sink->setBufferSize(dstBufBytes * 2);

    m_sinkIo = m_sink->start();
    m_sourceIo = m_source->start();
    if (!m_sourceIo || !m_sinkIo) {
        m_lastError = tr("Failed to open Windows audio streams for microphone passthrough.");
        stop();
        emit errorOccurred(m_lastError);
        return false;
    }

    connect(m_sourceIo, &QIODevice::readyRead, this, &WindowsMicPassthrough::pumpAudio);

    m_activeMicId = micDevice.id();
    m_activeOutputId = virtualCableOutDevice.id();
    m_active = true;
    qInfo().noquote() << QStringLiteral("[MicPassthrough] Started: '%1' (%2Hz %3ch) -> '%4' (%5Hz %6ch)")
                             .arg(micDevice.description())
                             .arg(m_srcFormat.sampleRate())
                             .arg(m_srcFormat.channelCount())
                             .arg(virtualCableOutDevice.description())
                             .arg(m_dstFormat.sampleRate())
                             .arg(m_dstFormat.channelCount());
    emit activeChanged(true);
    return true;
}

void WindowsMicPassthrough::stop()
{
    const bool wasActive = m_active;
    if (m_sourceIo) {
        m_sourceIo->disconnect(this);
        m_sourceIo.clear();
    }
    if (m_source) {
        m_source->stop();
        delete m_source;
        m_source = nullptr;
    }
    if (m_sink) {
        m_sink->stop();
        delete m_sink;
        m_sink = nullptr;
    }
    m_sinkIo.clear();
    m_activeMicId.clear();
    m_activeOutputId.clear();
    m_active = false;
    if (wasActive) {
        qInfo() << "[MicPassthrough] Stopped.";
        emit activeChanged(false);
    }
}

void WindowsMicPassthrough::setGain(qreal gain)
{
    m_gain = static_cast<float>(qBound(0.0, gain, 1.5));
}

void WindowsMicPassthrough::setMuted(bool muted)
{
    m_muted = muted;
}

void WindowsMicPassthrough::pumpAudio()
{
    if (!m_active || !m_sourceIo || !m_sinkIo || !m_sink) {
        return;
    }

    const qint64 available = m_sourceIo->bytesAvailable();
    if (available <= 0) {
        return;
    }

    const QByteArray raw = m_sourceIo->read(available);
    if (raw.isEmpty()) {
        return;
    }

    const int bytesFree = m_sink->bytesFree();
    if (bytesFree <= 0) {
        // Drop excess frame chunk to prevent latency drift
        return;
    }

    const QByteArray converted = transformPcm(raw.constData(), raw.size(), m_srcFormat, m_dstFormat, m_gain, m_muted);
    if (converted.isEmpty()) {
        return;
    }

    const int dstFrameBytes = m_dstFormat.bytesPerFrame();
    const int writable = (qMin(converted.size(), bytesFree) / dstFrameBytes) * dstFrameBytes;
    if (writable > 0) {
        m_sinkIo->write(converted.constData(), writable);
    }
}

} // namespace Audio
