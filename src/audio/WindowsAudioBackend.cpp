#include "WindowsAudioBackend.h"

#include <QAudioDevice>
#include <QMediaDevices>

namespace Audio {

Discovery WindowsAudioBackend::probe()
{
    return enumerateDevices();
}

Discovery WindowsAudioBackend::enumerateDevices()
{
    Discovery d;
    d.backend = QStringLiteral("windows-wasapi");
    d.capabilities = Capabilities(
        /*profiles=*/false,
        /*virtualSinks=*/false,
        /*loopbacks=*/false,
        /*defaults=*/false,
        /*streamRetargeting=*/true,
        /*hotplug=*/true,
        /*serviceRestart=*/false);

    const QAudioDevice defaultInput = QMediaDevices::defaultAudioInput();
    const QAudioDevice defaultOutput = QMediaDevices::defaultAudioOutput();
    if (!defaultInput.isNull()) {
        d.defaultInputEndpointId = QString::fromUtf8(defaultInput.id());
    }
    if (!defaultOutput.isNull()) {
        d.defaultOutputEndpointId = QString::fromUtf8(defaultOutput.id());
    }

    const auto inputs = QMediaDevices::audioInputs();
    for (const auto &dev : inputs) {
        Endpoint ep;
        ep.id = QString::fromUtf8(dev.id());
        ep.label = dev.description().isEmpty() ? ep.id : dev.description();
        ep.input = true;
        ep.available = true;
        ep.active = true;
        ep.recoverySupported = false;
        d.endpoints.append(ep);
    }

    const auto outputs = QMediaDevices::audioOutputs();
    for (const auto &dev : outputs) {
        Endpoint ep;
        ep.id = QString::fromUtf8(dev.id());
        ep.label = dev.description().isEmpty() ? ep.id : dev.description();
        ep.input = false;
        ep.available = true;
        ep.active = true;
        ep.recoverySupported = false;
        d.endpoints.append(ep);
    }

    d.status = QStringLiteral("Windows WASAPI ready (select an output device for direct routing, or use OBS Application Audio Capture / VB-Cable).");
    return d;
}

Plan WindowsAudioBackend::validateConfiguration(const Configuration &config)
{
    Plan plan;
    plan.desired = config;

    QString requestedId;
    if (config.monitor && !config.monitorOutput.isEmpty()) {
        requestedId = config.monitorOutput;
    } else if (!config.systemOutput.isEmpty()) {
        requestedId = config.systemOutput;
    } else {
        const QAudioDevice defaultOutput = QMediaDevices::defaultAudioOutput();
        if (!defaultOutput.isNull()) {
            requestedId = QString::fromUtf8(defaultOutput.id());
        }
    }

    const auto outputs = QMediaDevices::audioOutputs();
    QAudioDevice matched;
    for (const auto &dev : outputs) {
        const QString devId = QString::fromUtf8(dev.id());
        if (!requestedId.isEmpty() && (devId == requestedId || dev.description() == requestedId)) {
            matched = dev;
            break;
        }
    }

    if (matched.isNull() && requestedId.isEmpty()) {
        matched = QMediaDevices::defaultAudioOutput();
    }

    if (matched.isNull()) {
        plan.error = QStringLiteral("Selected Windows output device is no longer available.");
        return plan;
    }

    const QString targetId = QString::fromUtf8(matched.id());
    const QString targetLabel = matched.description().isEmpty() ? targetId : matched.description();

    plan.metadata.insert(QStringLiteral("targetId"), targetId);
    plan.metadata.insert(QStringLiteral("targetLabel"), targetLabel);
    plan.changes.append(QStringLiteral("Route soundboard playback directly to Windows WASAPI output: %1").arg(targetLabel));
    return plan;
}

Result WindowsAudioBackend::apply(const Plan &plan)
{
    if (!plan.error.isEmpty()) {
        return Result(false, plan.error);
    }

    const QString targetId = plan.metadata.value(QStringLiteral("targetId")).toString();
    const QString targetLabel = plan.metadata.value(QStringLiteral("targetLabel")).toString();
    if (targetId.isEmpty()) {
        return Result(false, QStringLiteral("No valid Windows audio output device resolved."));
    }

    m_activeTargetId = targetId;
    m_activeTargetLabel = targetLabel.isEmpty() ? targetId : targetLabel;
    m_routingActive = true;

    return Result(true,
                  QStringLiteral("Direct Windows output routing active: %1").arg(m_activeTargetLabel),
                  m_activeTargetId,
                  QString());
}

Result WindowsAudioBackend::stopManagedRouting()
{
    m_activeTargetId.clear();
    m_activeTargetLabel.clear();
    m_routingActive = false;
    return Result(true, QStringLiteral("Direct Windows audio routing stopped."));
}

Result WindowsAudioBackend::status()
{
    if (m_routingActive && !m_activeTargetId.isEmpty()) {
        return Result(true,
                      QStringLiteral("Direct Windows output routing active: %1").arg(m_activeTargetLabel),
                      m_activeTargetId,
                      QString());
    }
    return Result(true, QStringLiteral("Windows WASAPI ready (direct output routing inactive)."));
}

Result WindowsAudioBackend::routePlayback(qint64)
{
    if (m_routingActive && !m_activeTargetId.isEmpty()) {
        return Result(true,
                      QStringLiteral("Soundboard playback directed to %1.").arg(m_activeTargetLabel),
                      m_activeTargetId,
                      QString());
    }
    return Result(true, QStringLiteral("Using default Windows audio output."));
}

Result WindowsAudioBackend::updateMixer(const Configuration &)
{
    return Result(true, QStringLiteral("Mixer updated."));
}

std::unique_ptr<Backend> createBackend()
{
    return std::unique_ptr<Backend>(new WindowsAudioBackend());
}

} // namespace Audio
