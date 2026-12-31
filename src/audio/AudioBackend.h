#ifndef CASTER_AUDIO_BACKEND_H
#define CASTER_AUDIO_BACKEND_H
#include <QString>
#include <QStringList>
#include <QVector>
#include <QVariantMap>
#include <cmath>
#include <memory>

namespace Audio {
struct Endpoint {
    QString id, label;
    bool input = false, available = true, active = false;
    bool recoverySupported = false;
    QString healthWarning;
    QVariantMap metadata;
};
struct Configuration {
    QString microphone, systemOutput, monitorOutput;
    QString virtualMicName;
    QString virtualCableOutput;
    bool mix = true, monitor = true, defaultInput = false;
    double micMixVolume = 1.0;
    double sfxToMicVolume = 1.0;
    double monitorVolume = 1.0;
    bool sfxToMicMuted = false;
    bool monitorMuted = false;
    bool micPassthroughMuted = false;
    bool operator==(const Configuration &o) const {
        return microphone == o.microphone && systemOutput == o.systemOutput &&
            monitorOutput == o.monitorOutput && virtualMicName == o.virtualMicName &&
            virtualCableOutput == o.virtualCableOutput &&
            mix == o.mix && monitor == o.monitor && defaultInput == o.defaultInput &&
            std::abs(micMixVolume - o.micMixVolume) < 1e-4 &&
            std::abs(sfxToMicVolume - o.sfxToMicVolume) < 1e-4 &&
            std::abs(monitorVolume - o.monitorVolume) < 1e-4 &&
            sfxToMicMuted == o.sfxToMicMuted &&
            monitorMuted == o.monitorMuted &&
            micPassthroughMuted == o.micPassthroughMuted;
    }
};
struct Capabilities {
    Capabilities(bool p = false, bool v = false, bool l = false, bool d = false, bool s = false, bool h = false, bool restart = false)
        : profiles(p), virtualSinks(v), loopbacks(l), defaults(d), streamRetargeting(s), hotplug(h), serviceRestart(restart) {}
    bool profiles, virtualSinks, loopbacks;
    bool defaults, streamRetargeting, hotplug, serviceRestart;
};
struct Discovery {
    QString backend, status, error;
    Capabilities capabilities;
    QVector<Endpoint> endpoints;
    QString defaultOutputEndpointId;
    QString defaultInputEndpointId;
};
struct Plan {
    Configuration desired;
    QStringList changes;
    QString error;
    QVariantMap metadata;
};
struct Result {
    Result(bool success = false, QString text = QString(), QString target = QString(), QString source = QString())
        : ok(success), message(text), playbackTarget(target), voiceSource(source) {}
    bool ok;
    QString message, playbackTarget, voiceSource;
};
// All provider operations run on one worker thread. Models have no platform fields.
class Backend {
public:
    virtual ~Backend() {}
    virtual Discovery probe() = 0;
    virtual Discovery enumerateDevices() = 0;
    virtual Plan validateConfiguration(const Configuration &) = 0;
    virtual Result apply(const Plan &) = 0;
    virtual Result stopManagedRouting() = 0;
    virtual Result status() = 0;
    virtual Result routePlayback(qint64 processId) = 0;
    virtual Result updateMixer(const Configuration &) { return {true, "Mixer updated."}; }
    virtual Plan validateRecovery(const QString &) {
        Plan p; p.error = "Device recovery is not supported by this backend."; return p;
    }
    virtual Result recoverDevice(const Plan &) { return {false, "Device recovery is not supported by this backend."}; }
    virtual Plan validateServiceRestart() { Plan p; p.error = "Service restart is not supported by this backend."; return p; }
    virtual Result restartAudioServices(const Plan &) { return {false, "Service restart is not supported by this backend."}; }
};
std::unique_ptr<Backend> createBackend();
}
Q_DECLARE_METATYPE(Audio::Configuration)
Q_DECLARE_METATYPE(Audio::Discovery)
Q_DECLARE_METATYPE(Audio::Plan)
Q_DECLARE_METATYPE(Audio::Result)
#endif
