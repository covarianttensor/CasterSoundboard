#include "AudioRoutingController.h"
#include "SoundboardProjectController.h"
#include "VirtualCableDetector.h"
#include "WindowsMicPassthrough.h"
#include <QAudioDevice>
#include <QMediaDevices>
#include <QRegularExpression>
#include <QDateTime>
#include <QDebug>

AudioRoutingController::AudioRoutingController(QObject *parent)
    : QObject(parent)
{
    m_audioController = new Audio::AudioDeviceController(this);

    connect(m_audioController, &Audio::AudioDeviceController::busyChanged, this, [this](bool b) {
        m_isBusy = b;
        emit busyChanged();
    });

    connect(m_audioController, &Audio::AudioDeviceController::devicesChanged, this, &AudioRoutingController::onDevicesChanged);
    connect(m_audioController, &Audio::AudioDeviceController::previewReady, this, &AudioRoutingController::onPreviewReady);
    connect(m_audioController, &Audio::AudioDeviceController::recoveryPreviewReady, this, &AudioRoutingController::onRecoveryPreviewReady);
    connect(m_audioController, &Audio::AudioDeviceController::restartPreviewReady, this, &AudioRoutingController::onRestartPreviewReady);
    connect(m_audioController, &Audio::AudioDeviceController::resultReady, this, &AudioRoutingController::onResultReady);
    connect(m_audioController, &Audio::AudioDeviceController::playbackRoutingChanged, this, &AudioRoutingController::onPlaybackRoutingChanged);

    // Load saved preferences
    Audio::Configuration prefs = m_audioController->saved();
    m_mixMicrophone = prefs.mix;
    m_monitorSoundboard = prefs.monitor;
    m_micMixVolume = qBound(0.0, prefs.micMixVolume, 1.5);
    m_sfxToMicVolume = qBound(0.0, prefs.sfxToMicVolume, 1.5);
    m_monitorVolume = qBound(0.0, prefs.monitorVolume, 1.5);
    m_sfxToMicMuted = prefs.sfxToMicMuted;
    m_monitorMuted = prefs.monitorMuted;
    m_micPassthroughMuted = prefs.micPassthroughMuted;
    m_useAsDefaultInput = prefs.defaultInput;
    if (!prefs.virtualMicName.isEmpty()) {
        m_virtualMicName = QString(prefs.virtualMicName).replace('_', ' ');
    }

#ifdef Q_OS_WIN
    m_winMicPassthrough = new Audio::WindowsMicPassthrough(this);
    connect(m_winMicPassthrough, &Audio::WindowsMicPassthrough::activeChanged,
            this, &AudioRoutingController::routingChanged);
    connect(m_winMicPassthrough, &Audio::WindowsMicPassthrough::errorOccurred,
            this, [this](const QString &msg) {
                m_diagnosticsLog.prepend(tr("[%1] Mic passthrough error: %2\n")
                                             .arg(QDateTime::currentDateTime().toString("hh:mm:ss"), msg));
                emit diagnosticsLogChanged();
            });
#endif

    m_mixerDebounceTimer.setSingleShot(true);
    m_mixerDebounceTimer.setInterval(60);
    connect(&m_mixerDebounceTimer, &QTimer::timeout, this, &AudioRoutingController::dispatchMixerUpdate);

    m_diagnosticsLog = tr("[%1] Audio Devices controller initialized.\n")
                           .arg(QDateTime::currentDateTime().toString("hh:mm:ss"));

    updateEndpointLists({});
    refresh();
}

AudioRoutingController::~AudioRoutingController()
{
}

void AudioRoutingController::setProjectController(SoundboardProjectController *project)
{
    m_project = project;
}

bool AudioRoutingController::isRouting() const
{
    if (m_testingRoutingActive)
        return true;
    return m_audioController && m_audioController->isRouting();
}

void AudioRoutingController::setRoutingActiveForTesting(bool active)
{
    if (m_testingRoutingActive == active)
        return;
    m_testingRoutingActive = active;
    emit routingChanged();
}

void AudioRoutingController::setSelectedMicrophone(const QString &mic)
{
    if (m_selectedMicrophone == mic)
        return;
    m_selectedMicrophone = mic;
    emit configurationChanged();
}

void AudioRoutingController::setSelectedSystemOutput(const QString &out)
{
    if (m_selectedSystemOutput == out)
        return;
    m_selectedSystemOutput = out;
    emit configurationChanged();
}

void AudioRoutingController::setSelectedMonitorOutput(const QString &mon)
{
    if (m_selectedMonitorOutput == mon)
        return;
    m_selectedMonitorOutput = mon;
    emit configurationChanged();
}

void AudioRoutingController::setMixMicrophone(bool mix)
{
    if (m_mixMicrophone == mix)
        return;
    m_mixMicrophone = mix;
    emit configurationChanged();
}

void AudioRoutingController::setMonitorSoundboard(bool mon)
{
    if (m_monitorSoundboard == mon)
        return;
    m_monitorSoundboard = mon;
    emit configurationChanged();
}

void AudioRoutingController::setMicMixVolume(qreal vol)
{
    vol = qBound(0.0, vol, 1.5);
    if (qFuzzyCompare(m_micMixVolume, vol))
        return;
    m_micMixVolume = vol;
    emit mixerChanged();
    m_mixerDebounceTimer.start();
}

void AudioRoutingController::setSfxToMicVolume(qreal vol)
{
    vol = qBound(0.0, vol, 1.5);
    if (qFuzzyCompare(m_sfxToMicVolume, vol))
        return;
    m_sfxToMicVolume = vol;
    emit mixerChanged();
    m_mixerDebounceTimer.start();
}

void AudioRoutingController::setSfxToMicMuted(bool muted)
{
    if (m_sfxToMicMuted == muted)
        return;
    m_sfxToMicMuted = muted;
    emit mixerChanged();
    m_mixerDebounceTimer.stop();
    dispatchMixerUpdate();
}

void AudioRoutingController::toggleSfxToMicMuted()
{
    setSfxToMicMuted(!m_sfxToMicMuted);
}

void AudioRoutingController::setMonitorVolume(qreal vol)
{
    vol = qBound(0.0, vol, 1.5);
    if (qFuzzyCompare(m_monitorVolume, vol))
        return;
    m_monitorVolume = vol;
    emit mixerChanged();
    m_mixerDebounceTimer.start();
}

void AudioRoutingController::setMonitorMuted(bool muted)
{
    if (m_monitorMuted == muted)
        return;
    m_monitorMuted = muted;
    emit mixerChanged();
    m_mixerDebounceTimer.stop();
    dispatchMixerUpdate();
}

void AudioRoutingController::toggleMonitorMuted()
{
    setMonitorMuted(!m_monitorMuted);
}

void AudioRoutingController::setMicPassthroughMuted(bool muted)
{
    if (m_micPassthroughMuted == muted)
        return;
    m_micPassthroughMuted = muted;
    emit mixerChanged();
    m_mixerDebounceTimer.stop();
    dispatchMixerUpdate();
}

void AudioRoutingController::toggleMicPassthroughMuted()
{
    setMicPassthroughMuted(!m_micPassthroughMuted);
}

void AudioRoutingController::setUseAsDefaultInput(bool def)
{
    if (m_useAsDefaultInput == def)
        return;
    m_useAsDefaultInput = def;
    emit configurationChanged();
}

void AudioRoutingController::setVirtualMicName(const QString &name)
{
    if (m_virtualMicName == name)
        return;
    m_virtualMicName = name;
    emit configurationChanged();
}

QString AudioRoutingController::detectedVirtualCableOutput() const
{
    if (m_virtualCablePairs.isEmpty()) {
        return QString();
    }
    if (!m_selectedVirtualCableOutput.isEmpty()) {
        for (const auto &pair : m_virtualCablePairs) {
            if (pair.outputLabel == m_selectedVirtualCableOutput ||
                pair.outputId == m_selectedVirtualCableOutput) {
                return pair.outputLabel;
            }
        }
    }
    return m_virtualCablePairs.first().outputLabel;
}

QString AudioRoutingController::detectedVirtualCableInput() const
{
    if (m_virtualCablePairs.isEmpty()) {
        return QString();
    }
    const QString target = detectedVirtualCableOutput();
    for (const auto &pair : m_virtualCablePairs) {
        if (pair.outputLabel == target) {
            return pair.inputLabel;
        }
    }
    return m_virtualCablePairs.first().inputLabel;
}

void AudioRoutingController::setSelectedVirtualCableOutput(const QString &outputLabel)
{
    if (m_selectedVirtualCableOutput == outputLabel) {
        return;
    }
    m_selectedVirtualCableOutput = outputLabel;
    emit configurationChanged();
    emit devicesChanged();
}

bool AudioRoutingController::micPassthroughActive() const
{
    return m_winMicPassthrough && m_winMicPassthrough->isActive();
}

void AudioRoutingController::setSelectedRecoveryDevice(const QString &dev)
{
    if (m_selectedRecoveryDevice == dev)
        return;
    m_selectedRecoveryDevice = dev;
    emit selectedRecoveryDeviceChanged();
}

void AudioRoutingController::refresh()
{
    if (!m_audioController)
        return;
    m_statusMessage = tr("Scanning audio devices...");
    emit statusMessageChanged();
    m_audioController->request(Audio::AudioDeviceController::Refresh);
}

Audio::Configuration AudioRoutingController::buildConfiguration() const
{
    Audio::Configuration config;
    config.microphone = endpointIdForLabel(m_selectedMicrophone, true);
    // Do not overwrite the desktop's global default output sink when enabling/updating
    // virtual audio routing. Leave systemOutput empty so PulseCompatBackend skips
    // `pactl set-default-sink` and leaves OS speakers untouched.
    config.systemOutput.clear();
    config.monitorOutput = endpointIdForLabel(m_selectedMonitorOutput, false);

    // If no microphone is selected, automatically disable mixing so validation succeeds
    if (config.microphone.isEmpty()) {
        config.mix = false;
    } else {
        config.mix = m_mixMicrophone;
    }

    // If monitor output is empty (e.g. "Default System Output"), resolve to actual desktop default
    if (config.monitorOutput.isEmpty()) {
        config.monitorOutput = m_defaultOutputId;
    }
    config.monitor = m_monitorSoundboard;
    config.defaultInput = m_useAsDefaultInput;
    config.micMixVolume = m_micMixVolume;
    config.sfxToMicVolume = m_sfxToMicVolume;
    config.monitorVolume = m_monitorVolume;
    config.sfxToMicMuted = m_sfxToMicMuted;
    config.monitorMuted = m_monitorMuted;
    config.micPassthroughMuted = m_micPassthroughMuted;

    QString sanitized = m_virtualMicName.trimmed();
    sanitized.replace(QRegularExpression("[^A-Za-z0-9_ -]"), "");
    sanitized.replace(' ', '_');
    if (sanitized.isEmpty()) {
        sanitized = "Virtual_Microphone";
    }
    config.virtualMicName = sanitized;

    if (!m_selectedVirtualCableOutput.isEmpty()) {
        config.virtualCableOutput = endpointIdForLabel(m_selectedVirtualCableOutput, false);
        if (config.virtualCableOutput.isEmpty()) {
            config.virtualCableOutput = m_selectedVirtualCableOutput;
        }
    }
    return config;
}

void AudioRoutingController::dispatchMixerUpdate()
{
    if (!m_audioController)
        return;
    m_audioController->request(Audio::AudioDeviceController::UpdateMixer, buildConfiguration());
#ifdef Q_OS_WIN
    syncWindowsRoutingBridge();
#endif
}

void AudioRoutingController::syncWindowsRoutingBridge()
{
#ifdef Q_OS_WIN
    const bool active = isRouting();
    const Audio::Configuration cfg = buildConfiguration();
    const bool cableMode = active && !cfg.virtualCableOutput.isEmpty() && virtualCableDetected();

    if (!cableMode) {
        if (m_winMicPassthrough) {
            m_winMicPassthrough->stop();
        }
        if (m_project) {
            m_project->setManagedMonitorDeviceName(QString());
            m_project->setManagedRoutingGains(1.0, 1.0);
        }
        if (m_dualMonitorActive) {
            m_dualMonitorActive = false;
            emit routingChanged();
        }
        return;
    }

    // Dual-output monitoring: mirror SFX to headphones/monitor if distinct from virtual cable
    QString resolvedMonitorId;
    if (m_monitorSoundboard) {
        const QString monCandidate = cfg.monitorOutput.isEmpty() ? m_defaultOutputId : cfg.monitorOutput;
        if (!monCandidate.isEmpty() && monCandidate != cfg.virtualCableOutput) {
            resolvedMonitorId = monCandidate;
        }
    }

    const qreal sfxToMicGain = m_sfxToMicMuted ? 0.0 : m_sfxToMicVolume;
    const qreal monitorGain = m_monitorMuted ? 0.0 : m_monitorVolume;
    if (m_project) {
        m_project->setManagedMonitorDeviceName(resolvedMonitorId);
        m_project->setManagedRoutingGains(sfxToMicGain, monitorGain);
    }

    const bool nextDual = !resolvedMonitorId.isEmpty();
    if (m_dualMonitorActive != nextDual) {
        m_dualMonitorActive = nextDual;
        emit routingChanged();
    }

    // Software microphone passthrough into the virtual cable output
    if (m_winMicPassthrough) {
        if (m_mixMicrophone && !cfg.microphone.isEmpty()) {
            QAudioDevice micDev;
            for (const auto &dev : QMediaDevices::audioInputs()) {
                if (QString::fromUtf8(dev.id()) == cfg.microphone || dev.description() == m_selectedMicrophone) {
                    micDev = dev;
                    break;
                }
            }
            QAudioDevice cableDev;
            for (const auto &dev : QMediaDevices::audioOutputs()) {
                if (QString::fromUtf8(dev.id()) == cfg.virtualCableOutput || dev.description() == m_selectedVirtualCableOutput) {
                    cableDev = dev;
                    break;
                }
            }
            if (!micDev.isNull() && !cableDev.isNull() &&
                !Audio::VirtualCableDetector::isFeedbackPair(micDev.description(), cableDev.description())) {
                m_winMicPassthrough->setGain(m_micMixVolume);
                m_winMicPassthrough->setMuted(m_micPassthroughMuted);
                if (!m_winMicPassthrough->isActive() ||
                    m_winMicPassthrough->activeMicId() != micDev.id() ||
                    m_winMicPassthrough->activeOutputId() != cableDev.id()) {
                    m_winMicPassthrough->start(micDev, cableDev, m_micMixVolume, m_micPassthroughMuted);
                }
            } else {
                m_winMicPassthrough->stop();
            }
        } else {
            m_winMicPassthrough->stop();
        }
    }
#endif
}

void AudioRoutingController::apply()
{
    if (!m_audioController)
        return;

    m_lastErrorMessage.clear();
    emit errorChanged();

    const Audio::Configuration config = buildConfiguration();
    qInfo().noquote() << QStringLiteral("[AudioRouting] Apply requested (mix=%1, monitor=%2, virtualMic=%3)")
                             .arg(config.mix ? QStringLiteral("true") : QStringLiteral("false"),
                                  config.monitor ? QStringLiteral("true") : QStringLiteral("false"),
                                  config.virtualMicName);

    m_statusMessage = tr("Validating routing plan...");
    emit statusMessageChanged();

    m_audioController->request(Audio::AudioDeviceController::Preview, config);
}

void AudioRoutingController::stopSharing()
{
    if (!m_audioController)
        return;
    qInfo() << "[AudioRouting] Stop requested.";
    m_statusMessage = tr("Stopping virtual audio routing...");
    emit statusMessageChanged();
    m_audioController->request(Audio::AudioDeviceController::Stop);
}

void AudioRoutingController::recoverSelectedDevice()
{
    if (!m_audioController)
        return;
    QString id = m_recoveryLabelToId.value(m_selectedRecoveryDevice);
    if (id.isEmpty())
        return;
    Audio::Plan p;
    p.metadata["recoveryEndpoint"] = id;
    m_statusMessage = tr("Checking recovery plan...");
    emit statusMessageChanged();
    m_audioController->request(Audio::AudioDeviceController::RecoveryPreview, Audio::Configuration(), p);
}

void AudioRoutingController::restartDesktopAudio()
{
    if (!m_audioController)
        return;
    m_statusMessage = tr("Validating audio service restart...");
    emit statusMessageChanged();
    m_audioController->request(Audio::AudioDeviceController::RestartPreview);
}

void AudioRoutingController::onDevicesChanged(const Audio::Discovery &discovery)
{
    updateEndpointLists(discovery.endpoints,
                        discovery.defaultOutputEndpointId,
                        discovery.defaultInputEndpointId);

    QString logEntry = tr("[%1] Probed backend: %2 | Status: %3\n")
                           .arg(QDateTime::currentDateTime().toString("hh:mm:ss"))
                           .arg(discovery.backend.isEmpty() ? "Unknown" : discovery.backend)
                           .arg(discovery.status.isEmpty() ? "Ready" : discovery.status);
    m_diagnosticsLog.prepend(logEntry);
    emit diagnosticsLogChanged();

    m_statusMessage = discovery.status.isEmpty() ? tr("Devices updated") : discovery.status;
    emit statusMessageChanged();
}

void AudioRoutingController::onPreviewReady(const Audio::Plan &plan)
{
    if (!plan.error.isEmpty()) {
        qWarning().noquote() << "[AudioRouting] Validation error:" << plan.error;
        m_statusMessage = tr("Validation error: %1").arg(plan.error);
        m_lastErrorMessage = plan.error;
        m_diagnosticsLog.prepend(tr("[%1] Validation error: %2\n")
                                     .arg(QDateTime::currentDateTime().toString("hh:mm:ss"), plan.error));
        emit statusMessageChanged();
        emit diagnosticsLogChanged();
        emit errorChanged();
        return;
    }

    m_lastErrorMessage.clear();
    emit errorChanged();
    m_statusMessage = tr("Applying virtual audio routing...");
    emit statusMessageChanged();

    m_audioController->request(Audio::AudioDeviceController::Apply, plan.desired, plan);
}

void AudioRoutingController::onRecoveryPreviewReady(const Audio::Plan &plan)
{
    if (!plan.error.isEmpty()) {
        qWarning().noquote() << "[AudioRouting] Recovery error:" << plan.error;
        m_statusMessage = tr("Recovery error: %1").arg(plan.error);
        m_diagnosticsLog.prepend(tr("[%1] Recovery error: %2\n")
                                     .arg(QDateTime::currentDateTime().toString("hh:mm:ss"), plan.error));
        emit statusMessageChanged();
        emit diagnosticsLogChanged();
        return;
    }

    m_diagnosticsLog.prepend(tr("[%1] Planned device recovery:\n%2\n")
                                 .arg(QDateTime::currentDateTime().toString("hh:mm:ss"), plan.changes.join('\n')));
    m_statusMessage = tr("Recovering audio device...");
    emit statusMessageChanged();
    emit diagnosticsLogChanged();

    m_audioController->request(Audio::AudioDeviceController::Recover, Audio::Configuration(), plan);
}

void AudioRoutingController::onRestartPreviewReady(const Audio::Plan &plan)
{
    if (!plan.error.isEmpty()) {
        m_statusMessage = tr("Service restart error: %1").arg(plan.error);
        m_diagnosticsLog.prepend(tr("[%1] Service restart error: %2\n")
                                     .arg(QDateTime::currentDateTime().toString("hh:mm:ss"), plan.error));
        emit statusMessageChanged();
        emit diagnosticsLogChanged();
        return;
    }

    m_diagnosticsLog.prepend(tr("[%1] Planned audio restart:\n%2\n")
                                 .arg(QDateTime::currentDateTime().toString("hh:mm:ss"), plan.changes.join('\n')));
    m_statusMessage = tr("Restarting desktop audio service...");
    emit statusMessageChanged();
    emit diagnosticsLogChanged();

    m_audioController->request(Audio::AudioDeviceController::Restart, Audio::Configuration(), plan);
}

void AudioRoutingController::onResultReady(const Audio::Result &result)
{
    m_statusMessage = result.message;
    m_diagnosticsLog.prepend(tr("[%1] Result (%2): %3\n")
                                 .arg(QDateTime::currentDateTime().toString("hh:mm:ss"))
                                 .arg(result.ok ? "OK" : "ERROR")
                                 .arg(result.message));
    if (!result.ok) {
        qWarning().noquote() << "[AudioRouting] Result ERROR:" << result.message;
        m_lastErrorMessage = result.message;
        emit errorChanged();
    } else {
        qInfo().noquote() << "[AudioRouting] Result OK:" << result.message;
        m_lastErrorMessage.clear();
        emit errorChanged();
    }
    emit statusMessageChanged();
    emit diagnosticsLogChanged();
    emit routingChanged();
}

void AudioRoutingController::onPlaybackRoutingChanged(bool active)
{
    emit routingChanged();
    if (m_project) {
        if (active && !m_audioController->playbackSinkName().isEmpty()) {
            // Temporarily direct tile playback into the managed virtual sink without
            // overwriting the user's configured Direct Playback Output preference.
            m_project->setManagedRoutingSinkName(m_audioController->playbackSinkName());
        } else {
            // Clear the temporary override so the user's configured Direct Playback
            // Output (including "Default System Output") is cleanly restored.
            m_project->setManagedRoutingSinkName(QString());
        }
        m_project->refreshAudioDevices();
    }
#ifdef Q_OS_WIN
    syncWindowsRoutingBridge();
#endif
}

void AudioRoutingController::updateEndpointLists(const QVector<Audio::Endpoint> &endpoints,
                                                 const QString &defaultOutputId,
                                                 const QString &defaultInputId)
{
    m_inputDeviceNames.clear();
    m_outputDeviceNames.clear();
    m_recoveryDeviceNames.clear();
    m_inputLabelToId.clear();
    m_inputIdToLabel.clear();
    m_outputLabelToId.clear();
    m_outputIdToLabel.clear();
    m_recoveryLabelToId.clear();

    m_defaultOutputId = defaultOutputId;
    m_defaultInputId = defaultInputId;

    // Fallback to the first active/available endpoint only if the server's actual
    // default sink/source did not map to a physical card endpoint.
    for (const auto &ep : endpoints) {
        if (!ep.input && ep.available && m_defaultOutputId.isEmpty()) {
            if (ep.active) {
                m_defaultOutputId = ep.id;
            }
        }
        if (ep.input && ep.available && m_defaultInputId.isEmpty()) {
            if (ep.active) {
                m_defaultInputId = ep.id;
            }
        }
    }
    for (const auto &ep : endpoints) {
        if (!ep.input && ep.available && m_defaultOutputId.isEmpty()) {
            m_defaultOutputId = ep.id;
        }
        if (ep.input && ep.available && m_defaultInputId.isEmpty()) {
            m_defaultInputId = ep.id;
        }
    }

    m_inputDeviceNames.append(tr("None / Disconnected"));
    m_inputLabelToId.insert(tr("None / Disconnected"), QString());

    m_outputDeviceNames.append(tr("Default System Output"));
    m_outputLabelToId.insert(tr("Default System Output"), m_defaultOutputId);

    m_recoveryDeviceNames.append(tr("Choose a device to enable or reset..."));
    m_recoveryLabelToId.insert(tr("Choose a device to enable or reset..."), QString());

    for (const auto &ep : endpoints) {
        QString label = ep.label.isEmpty() ? ep.id : ep.label;
        if (ep.input) {
            if (!m_inputDeviceNames.contains(label)) {
                m_inputDeviceNames.append(label);
                m_inputLabelToId.insert(label, ep.id);
                m_inputIdToLabel.insert(ep.id, label);
            }
        } else {
            if (!m_outputDeviceNames.contains(label)) {
                m_outputDeviceNames.append(label);
                m_outputLabelToId.insert(label, ep.id);
                m_outputIdToLabel.insert(ep.id, label);
            }
        }

        if (!m_recoveryDeviceNames.contains(label)) {
            m_recoveryDeviceNames.append(label);
            m_recoveryLabelToId.insert(label, ep.id);
        }
    }

    if (m_selectedRecoveryDevice.isEmpty() || !m_recoveryDeviceNames.contains(m_selectedRecoveryDevice)) {
        m_selectedRecoveryDevice = m_recoveryDeviceNames.first();
        emit selectedRecoveryDeviceChanged();
    }

    // Detect virtual cable playback/recording pairs (VB-Cable, VoiceMeeter, VAC)
    m_virtualCablePairs = Audio::VirtualCableDetector::detectPairs(endpoints);
    m_virtualCableOutputs.clear();
    for (const auto &pair : m_virtualCablePairs) {
        if (!m_virtualCableOutputs.contains(pair.outputLabel)) {
            m_virtualCableOutputs.append(pair.outputLabel);
        }
    }

    Audio::Configuration prefs = m_audioController->saved();
    if (!m_virtualCablePairs.isEmpty()) {
        QString matchedCable;
        for (const auto &pair : m_virtualCablePairs) {
            if (!prefs.virtualCableOutput.isEmpty() &&
                (pair.outputId == prefs.virtualCableOutput || pair.outputLabel == prefs.virtualCableOutput)) {
                matchedCable = pair.outputLabel;
                break;
            }
        }
        if (matchedCable.isEmpty() && !m_selectedVirtualCableOutput.isEmpty() &&
            m_virtualCableOutputs.contains(m_selectedVirtualCableOutput)) {
            matchedCable = m_selectedVirtualCableOutput;
        }
        if (matchedCable.isEmpty()) {
            matchedCable = m_virtualCablePairs.first().outputLabel;
        }
        m_selectedVirtualCableOutput = matchedCable;
    } else {
        m_selectedVirtualCableOutput.clear();
    }

    if (!prefs.microphone.isEmpty() && m_inputIdToLabel.contains(prefs.microphone)) {
        m_selectedMicrophone = m_inputIdToLabel.value(prefs.microphone);
    } else if (m_selectedMicrophone.isEmpty() && m_inputDeviceNames.size() > 1) {
        // Avoid auto-selecting a virtual cable recording endpoint as the default physical mic.
        QString fallbackMic;
        for (int i = 1; i < m_inputDeviceNames.size(); ++i) {
            const QString &candidate = m_inputDeviceNames.at(i);
            if (!Audio::VirtualCableDetector::isVirtualCableInputLabel(candidate)) {
                fallbackMic = candidate;
                break;
            }
        }
        m_selectedMicrophone = fallbackMic.isEmpty() ? m_inputDeviceNames.at(0) : fallbackMic;
    }

    if (!prefs.systemOutput.isEmpty() && m_outputIdToLabel.contains(prefs.systemOutput)) {
        m_selectedSystemOutput = m_outputIdToLabel.value(prefs.systemOutput);
    } else if (m_selectedSystemOutput.isEmpty()) {
        m_selectedSystemOutput = m_outputDeviceNames.first();
    }

    if (!prefs.monitorOutput.isEmpty() && m_outputIdToLabel.contains(prefs.monitorOutput)) {
        m_selectedMonitorOutput = m_outputIdToLabel.value(prefs.monitorOutput);
    } else if (m_selectedMonitorOutput.isEmpty()) {
        m_selectedMonitorOutput = m_outputDeviceNames.first();
    }

    emit devicesChanged();
    emit configurationChanged();
}

QString AudioRoutingController::endpointIdForLabel(const QString &label, bool isInput) const
{
    if (label.isEmpty() || label == tr("Default System Output") || label == "Default System Output") {
        return isInput ? QString() : m_defaultOutputId;
    }
    if (label == tr("None / Disconnected") || label == "None / Disconnected") {
        return QString();
    }

    const auto &map = isInput ? m_inputLabelToId : m_outputLabelToId;
    if (map.contains(label) && !map.value(label).isEmpty()) {
        return map.value(label);
    }

    // Fuzzy matching against Qt Multimedia descriptions or device names
    const QString cleanLabel = label.toLower();
    for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
        if (it.value().isEmpty())
            continue;
        const QString keyLower = it.key().toLower();
        if (keyLower.contains(cleanLabel) || cleanLabel.contains(keyLower)) {
            return it.value();
        }
        const QStringList words = cleanLabel.split(QRegularExpression("[^a-z0-9]+"), Qt::SkipEmptyParts);
        for (const QString &w : words) {
            if (w.length() >= 4 && (keyLower.contains(w) || it.value().toLower().contains(w))) {
                return it.value();
            }
        }
    }

    return isInput ? QString() : m_defaultOutputId;
}

QString AudioRoutingController::labelForEndpointId(const QString &id, bool isInput) const
{
    if (isInput) {
        return m_inputIdToLabel.value(id, tr("None / Disconnected"));
    } else {
        return m_outputIdToLabel.value(id, tr("Default System Output"));
    }
}
