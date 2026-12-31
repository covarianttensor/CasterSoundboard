#ifndef AUDIOROUTINGCONTROLLER_H
#define AUDIOROUTINGCONTROLLER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QMap>
#include <QTimer>

#include "AudioDeviceController.h"
#include "VirtualCableDetector.h"

class SoundboardProjectController;
namespace Audio {
class WindowsMicPassthrough;
}

class AudioRoutingController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool isRouting READ isRouting NOTIFY routingChanged)
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString diagnosticsLog READ diagnosticsLog NOTIFY diagnosticsLogChanged)

    Q_PROPERTY(QStringList inputDevices READ inputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QStringList outputDevices READ outputDevices NOTIFY devicesChanged)
    Q_PROPERTY(QStringList recoveryDevices READ recoveryDevices NOTIFY devicesChanged)

    Q_PROPERTY(QString selectedMicrophone READ selectedMicrophone WRITE setSelectedMicrophone NOTIFY configurationChanged)
    Q_PROPERTY(QString selectedSystemOutput READ selectedSystemOutput WRITE setSelectedSystemOutput NOTIFY configurationChanged)
    Q_PROPERTY(QString selectedMonitorOutput READ selectedMonitorOutput WRITE setSelectedMonitorOutput NOTIFY configurationChanged)
    Q_PROPERTY(QString selectedRecoveryDevice READ selectedRecoveryDevice WRITE setSelectedRecoveryDevice NOTIFY selectedRecoveryDeviceChanged)

    Q_PROPERTY(bool mixMicrophone READ mixMicrophone WRITE setMixMicrophone NOTIFY configurationChanged)
    Q_PROPERTY(bool monitorSoundboard READ monitorSoundboard WRITE setMonitorSoundboard NOTIFY configurationChanged)
    Q_PROPERTY(qreal micMixVolume READ micMixVolume WRITE setMicMixVolume NOTIFY mixerChanged)
    Q_PROPERTY(qreal sfxToMicVolume READ sfxToMicVolume WRITE setSfxToMicVolume NOTIFY mixerChanged)
    Q_PROPERTY(qreal monitorVolume READ monitorVolume WRITE setMonitorVolume NOTIFY mixerChanged)
    Q_PROPERTY(bool sfxToMicMuted READ sfxToMicMuted WRITE setSfxToMicMuted NOTIFY mixerChanged)
    Q_PROPERTY(bool monitorMuted READ monitorMuted WRITE setMonitorMuted NOTIFY mixerChanged)
    Q_PROPERTY(bool micPassthroughMuted READ micPassthroughMuted WRITE setMicPassthroughMuted NOTIFY mixerChanged)
    Q_PROPERTY(bool useAsDefaultInput READ useAsDefaultInput WRITE setUseAsDefaultInput NOTIFY configurationChanged)
    Q_PROPERTY(QString virtualMicName READ virtualMicName WRITE setVirtualMicName NOTIFY configurationChanged)
    Q_PROPERTY(bool virtualCableDetected READ virtualCableDetected NOTIFY devicesChanged)
    Q_PROPERTY(QString detectedVirtualCableOutput READ detectedVirtualCableOutput NOTIFY devicesChanged)
    Q_PROPERTY(QString detectedVirtualCableInput READ detectedVirtualCableInput NOTIFY devicesChanged)
    Q_PROPERTY(QStringList virtualCableOutputs READ virtualCableOutputs NOTIFY devicesChanged)
    Q_PROPERTY(QString selectedVirtualCableOutput READ selectedVirtualCableOutput WRITE setSelectedVirtualCableOutput NOTIFY configurationChanged)
    Q_PROPERTY(bool micPassthroughActive READ micPassthroughActive NOTIFY routingChanged)
    Q_PROPERTY(bool dualMonitorActive READ dualMonitorActive NOTIFY routingChanged)

    Q_PROPERTY(bool hasError READ hasError NOTIFY errorChanged)
    Q_PROPERTY(QString lastErrorMessage READ lastErrorMessage NOTIFY errorChanged)

public:
    explicit AudioRoutingController(QObject *parent = nullptr);
    ~AudioRoutingController() override;

    void setProjectController(SoundboardProjectController *project);

    bool isRouting() const;
    void setRoutingActiveForTesting(bool active);
    bool isBusy() const { return m_isBusy; }
    QString statusMessage() const { return m_statusMessage; }
    QString diagnosticsLog() const { return m_diagnosticsLog; }

    QStringList inputDevices() const { return m_inputDeviceNames; }
    QStringList outputDevices() const { return m_outputDeviceNames; }

    QString selectedMicrophone() const { return m_selectedMicrophone; }
    void setSelectedMicrophone(const QString &mic);

    QString selectedSystemOutput() const { return m_selectedSystemOutput; }
    void setSelectedSystemOutput(const QString &out);

    QString selectedMonitorOutput() const { return m_selectedMonitorOutput; }
    void setSelectedMonitorOutput(const QString &mon);

    QString selectedRecoveryDevice() const { return m_selectedRecoveryDevice; }
    void setSelectedRecoveryDevice(const QString &dev);

    QStringList recoveryDevices() const { return m_recoveryDeviceNames; }

    bool mixMicrophone() const { return m_mixMicrophone; }
    void setMixMicrophone(bool mix);

    bool monitorSoundboard() const { return m_monitorSoundboard; }
    void setMonitorSoundboard(bool mon);

    qreal micMixVolume() const { return m_micMixVolume; }
    void setMicMixVolume(qreal vol);

    qreal sfxToMicVolume() const { return m_sfxToMicVolume; }
    void setSfxToMicVolume(qreal vol);

    bool sfxToMicMuted() const { return m_sfxToMicMuted; }
    void setSfxToMicMuted(bool muted);
    Q_INVOKABLE void toggleSfxToMicMuted();

    qreal monitorVolume() const { return m_monitorVolume; }
    void setMonitorVolume(qreal vol);

    bool monitorMuted() const { return m_monitorMuted; }
    void setMonitorMuted(bool muted);
    Q_INVOKABLE void toggleMonitorMuted();

    bool micPassthroughMuted() const { return m_micPassthroughMuted; }
    void setMicPassthroughMuted(bool muted);
    Q_INVOKABLE void toggleMicPassthroughMuted();

    bool useAsDefaultInput() const { return m_useAsDefaultInput; }
    void setUseAsDefaultInput(bool def);

    QString virtualMicName() const { return m_virtualMicName; }
    void setVirtualMicName(const QString &name);

    bool virtualCableDetected() const { return !m_virtualCablePairs.isEmpty(); }
    QString detectedVirtualCableOutput() const;
    QString detectedVirtualCableInput() const;
    QStringList virtualCableOutputs() const { return m_virtualCableOutputs; }
    QString selectedVirtualCableOutput() const { return m_selectedVirtualCableOutput; }
    void setSelectedVirtualCableOutput(const QString &outputLabel);
    bool micPassthroughActive() const;
    bool dualMonitorActive() const { return m_dualMonitorActive; }

    bool hasError() const { return !m_lastErrorMessage.isEmpty(); }
    QString lastErrorMessage() const { return m_lastErrorMessage; }
    Q_INVOKABLE void clearError() { m_lastErrorMessage.clear(); emit errorChanged(); }

public slots:
    void refresh();
    void apply();
    void stopSharing();
    void recoverSelectedDevice();
    void restartDesktopAudio();

signals:
    void routingChanged();
    void busyChanged();
    void statusMessageChanged();
    void diagnosticsLogChanged();
    void devicesChanged();
    void configurationChanged();
    void mixerChanged();
    void selectedRecoveryDeviceChanged();
    void errorChanged();

private slots:
    void onDevicesChanged(const Audio::Discovery &discovery);
    void onPreviewReady(const Audio::Plan &plan);
    void onRecoveryPreviewReady(const Audio::Plan &plan);
    void onRestartPreviewReady(const Audio::Plan &plan);
    void onResultReady(const Audio::Result &result);
    void onPlaybackRoutingChanged(bool active);

private:
    void updateEndpointLists(const QVector<Audio::Endpoint> &endpoints,
                             const QString &defaultOutputId = QString(),
                             const QString &defaultInputId = QString());
    Audio::Configuration buildConfiguration() const;
    void dispatchMixerUpdate();
    void syncWindowsRoutingBridge();
    QString endpointIdForLabel(const QString &label, bool isInput) const;
    QString labelForEndpointId(const QString &id, bool isInput) const;

    Audio::AudioDeviceController *m_audioController{nullptr};
    SoundboardProjectController *m_project{nullptr};

    bool m_isBusy{false};
    QString m_statusMessage{"Ready"};
    QString m_diagnosticsLog;
    QString m_lastErrorMessage;
    QString m_defaultOutputId;
    QString m_defaultInputId;

    QStringList m_inputDeviceNames;
    QStringList m_outputDeviceNames;
    QStringList m_recoveryDeviceNames;
    QMap<QString, QString> m_inputLabelToId;
    QMap<QString, QString> m_inputIdToLabel;
    QMap<QString, QString> m_outputLabelToId;
    QMap<QString, QString> m_outputIdToLabel;
    QMap<QString, QString> m_recoveryLabelToId;

    QString m_selectedMicrophone;
    QString m_selectedSystemOutput;
    QString m_selectedMonitorOutput;
    QString m_selectedRecoveryDevice;

    bool m_mixMicrophone{true};
    bool m_monitorSoundboard{true};
    qreal m_micMixVolume{1.0};
    qreal m_sfxToMicVolume{1.0};
    qreal m_monitorVolume{1.0};
    bool m_sfxToMicMuted{false};
    bool m_monitorMuted{false};
    bool m_micPassthroughMuted{false};
    bool m_useAsDefaultInput{false};
    bool m_testingRoutingActive{false};
    bool m_dualMonitorActive{false};
    QString m_virtualMicName{"Caster Soundboard Mic"};
    QVector<Audio::VirtualCablePair> m_virtualCablePairs;
    QStringList m_virtualCableOutputs;
    QString m_selectedVirtualCableOutput;
    Audio::WindowsMicPassthrough *m_winMicPassthrough{nullptr};
    QTimer m_mixerDebounceTimer;
};

#endif // AUDIOROUTINGCONTROLLER_H
