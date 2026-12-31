#ifndef CASTER_WINDOWS_MIC_PASSTHROUGH_H
#define CASTER_WINDOWS_MIC_PASSTHROUGH_H

#include <QAudioDevice>
#include <QAudioFormat>
#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>

class QAudioSource;
class QAudioSink;
class QIODevice;

namespace Audio {

/**
 * @brief Low-latency software microphone passthrough to a Windows virtual cable output
 *        (e.g. VB-Cable Input) so voice chat receives both microphone audio and SFX.
 */
class WindowsMicPassthrough : public QObject
{
    Q_OBJECT

public:
    explicit WindowsMicPassthrough(QObject *parent = nullptr);
    ~WindowsMicPassthrough() override;

    bool start(const QAudioDevice &micDevice,
               const QAudioDevice &virtualCableOutDevice,
               qreal gain = 1.0,
               bool muted = false);
    void stop();

    void setGain(qreal gain);
    void setMuted(bool muted);

    bool isActive() const { return m_active; }
    QString lastError() const { return m_lastError; }
    QByteArray activeMicId() const { return m_activeMicId; }
    QByteArray activeOutputId() const { return m_activeOutputId; }

    /**
     * @brief Pure, unit-testable PCM format/channel/rate/gain converter.
     * Supports Int16 and Float sample formats, 1- or 2-channel upmix/downmix,
     * linear resampling, gain clamping to [-1.0, 1.0], and mute zero-fill.
     */
    static QByteArray transformPcm(const char *srcData,
                                   int srcBytes,
                                   const QAudioFormat &srcFmt,
                                   const QAudioFormat &dstFmt,
                                   float gain,
                                   bool muted);

signals:
    void activeChanged(bool active);
    void errorOccurred(const QString &message);

private slots:
    void pumpAudio();

private:
    QAudioSource *m_source{nullptr};
    QAudioSink *m_sink{nullptr};
    QPointer<QIODevice> m_sourceIo;
    QPointer<QIODevice> m_sinkIo;
    QAudioFormat m_srcFormat;
    QAudioFormat m_dstFormat;
    QByteArray m_activeMicId;
    QByteArray m_activeOutputId;
    float m_gain{1.0f};
    bool m_muted{false};
    bool m_active{false};
    QString m_lastError;
};

} // namespace Audio

#endif // CASTER_WINDOWS_MIC_PASSTHROUGH_H
