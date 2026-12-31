#ifndef CASTER_WINDOWS_AUDIO_BACKEND_H
#define CASTER_WINDOWS_AUDIO_BACKEND_H

#include "AudioBackend.h"

namespace Audio {

class WindowsAudioBackend : public Backend
{
public:
    WindowsAudioBackend() = default;
    ~WindowsAudioBackend() override = default;

    Discovery probe() override;
    Discovery enumerateDevices() override;
    Plan validateConfiguration(const Configuration &config) override;
    Result apply(const Plan &plan) override;
    Result stopManagedRouting() override;
    Result status() override;
    Result routePlayback(qint64 processId) override;
    Result updateMixer(const Configuration &config) override;

private:
    QString m_activeMode;
    QString m_activeTargetId;
    QString m_activeTargetLabel;
    QString m_activeVoiceSource;
    bool m_routingActive = false;
};

} // namespace Audio

#endif // CASTER_WINDOWS_AUDIO_BACKEND_H
