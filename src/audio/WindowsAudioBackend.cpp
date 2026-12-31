#include "WindowsAudioBackend.h"
#include "VirtualCableDetector.h"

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

    const auto pairs = VirtualCableDetector::detectPairs(d.endpoints);
    if (!pairs.isEmpty()) {
        d.capabilities.virtualSinks = true;
        d.capabilities.loopbacks = true;
        const auto &first = pairs.first();
        d.status = QStringLiteral("Windows WASAPI ready — virtual cable detected: %1 (Virtual Mic: %2)")
                       .arg(first.outputLabel,
                            first.inputLabel.isEmpty() ? QStringLiteral("unpaired") : first.inputLabel);
    } else {
        d.status = QStringLiteral("Windows WASAPI ready (select an output device for direct routing, or install VB-Cable for virtual mic mixing).");
    }
    return d;
}

Plan WindowsAudioBackend::validateConfiguration(const Configuration &config)
{
    Plan plan;
    plan.desired = config;

    const auto inputs = QMediaDevices::audioInputs();
    const auto outputs = QMediaDevices::audioOutputs();

    QVector<Endpoint> endpoints;
    for (const auto &dev : inputs) {
        Endpoint ep;
        ep.id = QString::fromUtf8(dev.id());
        ep.label = dev.description().isEmpty() ? ep.id : dev.description();
        ep.input = true;
        ep.available = true;
        endpoints.append(ep);
    }
    for (const auto &dev : outputs) {
        Endpoint ep;
        ep.id = QString::fromUtf8(dev.id());
        ep.label = dev.description().isEmpty() ? ep.id : dev.description();
        ep.input = false;
        ep.available = true;
        endpoints.append(ep);
    }

    auto findOutput = [&](const QString &key) -> QAudioDevice {
        if (key.isEmpty()) {
            return {};
        }
        for (const auto &dev : outputs) {
            if (QString::fromUtf8(dev.id()) == key || dev.description() == key) {
                return dev;
            }
        }
        return {};
    };

    auto findInput = [&](const QString &key) -> QAudioDevice {
        if (key.isEmpty()) {
            return {};
        }
        for (const auto &dev : inputs) {
            if (QString::fromUtf8(dev.id()) == key || dev.description() == key) {
                return dev;
            }
        }
        return {};
    };

    // Prefer virtual cable dual-output routing when a virtual cable output is selected and present.
    if (!config.virtualCableOutput.isEmpty()) {
        const QAudioDevice cableOut = findOutput(config.virtualCableOutput);
        if (!cableOut.isNull()) {
            const QString cableId = QString::fromUtf8(cableOut.id());
            const QString cableLabel = cableOut.description().isEmpty() ? cableId : cableOut.description();

            if (config.mix && !config.microphone.isEmpty()) {
                const QAudioDevice micDev = findInput(config.microphone);
                const QString micLabel = micDev.isNull() ? config.microphone : micDev.description();
                if (VirtualCableDetector::isFeedbackPair(micLabel, cableLabel)) {
                    plan.error = QStringLiteral("Selected microphone '%1' is paired with '%2'. Choose a physical microphone to avoid an audio feedback loop.")
                                     .arg(micLabel, cableLabel);
                    return plan;
                }
            }

            QString voiceSource;
            const auto pairs = VirtualCableDetector::detectPairs(endpoints);
            for (const auto &pair : pairs) {
                if (pair.outputId == cableId || pair.outputLabel == cableLabel) {
                    voiceSource = pair.inputLabel.isEmpty() ? pair.inputId : pair.inputLabel;
                    break;
                }
            }

            QString monitorId;
            QString monitorLabel;
            if (config.monitor) {
                QAudioDevice monDev = findOutput(config.monitorOutput);
                if (monDev.isNull()) {
                    monDev = QMediaDevices::defaultAudioOutput();
                }
                if (!monDev.isNull() && monDev.id() != cableOut.id()) {
                    monitorId = QString::fromUtf8(monDev.id());
                    monitorLabel = monDev.description().isEmpty() ? monitorId : monDev.description();
                }
            }

            plan.metadata.insert(QStringLiteral("mode"), QStringLiteral("virtual-cable"));
            plan.metadata.insert(QStringLiteral("targetId"), cableId);
            plan.metadata.insert(QStringLiteral("targetLabel"), cableLabel);
            plan.metadata.insert(QStringLiteral("voiceSource"), voiceSource);
            plan.metadata.insert(QStringLiteral("monitorId"), monitorId);
            plan.metadata.insert(QStringLiteral("monitorLabel"), monitorLabel);

            plan.changes.append(QStringLiteral("Route soundboard playback to virtual cable: %1").arg(cableLabel));
            if (!monitorLabel.isEmpty()) {
                plan.changes.append(QStringLiteral("Mirror soundboard playback to headphones/monitor: %1").arg(monitorLabel));
            }
            if (config.mix && !config.microphone.isEmpty()) {
                plan.changes.append(QStringLiteral("Mix microphone into virtual cable via low-latency software passthrough."));
            }
            return plan;
        }
    }

    // Fallback: Phase 1 direct output routing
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

    QAudioDevice matched = findOutput(requestedId);
    if (matched.isNull() && requestedId.isEmpty()) {
        matched = QMediaDevices::defaultAudioOutput();
    }

    if (matched.isNull()) {
        plan.error = QStringLiteral("Selected Windows output device is no longer available.");
        return plan;
    }

    const QString targetId = QString::fromUtf8(matched.id());
    const QString targetLabel = matched.description().isEmpty() ? targetId : matched.description();

    plan.metadata.insert(QStringLiteral("mode"), QStringLiteral("direct"));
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

    const QString mode = plan.metadata.value(QStringLiteral("mode"), QStringLiteral("direct")).toString();
    const QString targetId = plan.metadata.value(QStringLiteral("targetId")).toString();
    const QString targetLabel = plan.metadata.value(QStringLiteral("targetLabel")).toString();
    const QString voiceSource = plan.metadata.value(QStringLiteral("voiceSource")).toString();
    const QString monitorLabel = plan.metadata.value(QStringLiteral("monitorLabel")).toString();

    if (targetId.isEmpty()) {
        return Result(false, QStringLiteral("No valid Windows audio output device resolved."));
    }

    m_activeMode = mode;
    m_activeTargetId = targetId;
    m_activeTargetLabel = targetLabel.isEmpty() ? targetId : targetLabel;
    m_activeVoiceSource = voiceSource;
    m_routingActive = true;

    QString message;
    if (mode == QStringLiteral("virtual-cable")) {
        message = QStringLiteral("Virtual cable routing active: %1").arg(m_activeTargetLabel);
        if (!monitorLabel.isEmpty()) {
            message += QStringLiteral(" + Monitor: %1").arg(monitorLabel);
        }
        if (!voiceSource.isEmpty()) {
            message += QStringLiteral(" (Virtual Mic: %1)").arg(voiceSource);
        }
    } else {
        message = QStringLiteral("Direct Windows output routing active: %1").arg(m_activeTargetLabel);
    }

    return Result(true, message, m_activeTargetId, m_activeVoiceSource);
}

Result WindowsAudioBackend::stopManagedRouting()
{
    m_activeMode.clear();
    m_activeTargetId.clear();
    m_activeTargetLabel.clear();
    m_activeVoiceSource.clear();
    m_routingActive = false;
    return Result(true, QStringLiteral("Windows audio routing stopped."));
}

Result WindowsAudioBackend::status()
{
    if (m_routingActive && !m_activeTargetId.isEmpty()) {
        const QString prefix = (m_activeMode == QStringLiteral("virtual-cable"))
            ? QStringLiteral("Virtual cable routing active: %1")
            : QStringLiteral("Direct Windows output routing active: %1");
        return Result(true,
                      prefix.arg(m_activeTargetLabel),
                      m_activeTargetId,
                      m_activeVoiceSource);
    }
    return Result(true, QStringLiteral("Windows WASAPI ready (audio routing inactive)."));
}

Result WindowsAudioBackend::routePlayback(qint64)
{
    if (m_routingActive && !m_activeTargetId.isEmpty()) {
        return Result(true,
                      QStringLiteral("Soundboard playback directed to %1.").arg(m_activeTargetLabel),
                      m_activeTargetId,
                      m_activeVoiceSource);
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
