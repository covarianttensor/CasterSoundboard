#ifndef SOUNDBOARDPROJECTCONTROLLER_H
#define SOUNDBOARDPROJECTCONTROLLER_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QPointer>
#include <QList>
#include <QTimer>
#include "SoundboardTabModel.h"

class SoundboardGridModel;
class SoundTileController;
class PttController;

class SoundboardProjectController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(SoundboardTabModel* tabModel READ tabModel CONSTANT)
    Q_PROPERTY(QString filePath READ filePath NOTIFY filePathChanged)
    Q_PROPERTY(bool isDirty READ isDirty NOTIFY isDirtyChanged)
    Q_PROPERTY(int windowWidth READ windowWidth WRITE setWindowWidth NOTIFY windowGeometryChanged)
    Q_PROPERTY(int windowHeight READ windowHeight WRITE setWindowHeight NOTIFY windowGeometryChanged)
    Q_PROPERTY(bool isFullScreen READ isFullScreen WRITE setIsFullScreen NOTIFY isFullScreenChanged)
    Q_PROPERTY(bool isMaximized READ isMaximized WRITE setIsMaximized NOTIFY isMaximizedChanged)
    Q_PROPERTY(qreal tileScale READ tileScale WRITE setTileScale NOTIFY tileScaleChanged)
    Q_PROPERTY(qreal masterVolume READ masterVolume WRITE setMasterVolume NOTIFY masterVolumeChanged)
    Q_PROPERTY(bool isSfxMuted READ isSfxMuted WRITE setIsSfxMuted NOTIFY isSfxMutedChanged)
    Q_PROPERTY(bool isDuckingActive READ isDuckingActive WRITE setIsDuckingActive NOTIFY isDuckingActiveChanged)
    Q_PROPERTY(qreal duckingVolumeRatio READ duckingVolumeRatio WRITE setDuckingVolumeRatio NOTIFY duckingVolumeRatioChanged)
    Q_PROPERTY(bool autoDuckEnabled READ autoDuckEnabled WRITE setAutoDuckEnabled NOTIFY autoDuckEnabledChanged)
    Q_PROPERTY(double autoDuckThresholdDb READ autoDuckThresholdDb WRITE setAutoDuckThresholdDb NOTIFY autoDuckThresholdDbChanged)
    Q_PROPERTY(int autoDuckHoldMs READ autoDuckHoldMs WRITE setAutoDuckHoldMs NOTIFY autoDuckHoldMsChanged)
    Q_PROPERTY(bool isAutoDuckingActive READ isAutoDuckingActive NOTIFY isAutoDuckingActiveChanged)
    Q_PROPERTY(bool isEffectiveDuckingActive READ isEffectiveDuckingActive NOTIFY effectiveDuckingChanged)
    Q_PROPERTY(qreal effectiveDuckingFactor READ effectiveDuckingFactor NOTIFY effectiveDuckingFactorChanged)
    Q_PROPERTY(bool autoNormalizeEnabled READ autoNormalizeEnabled WRITE setAutoNormalizeEnabled NOTIFY autoNormalizeEnabledChanged)
    Q_PROPERTY(double targetLufs READ targetLufs WRITE setTargetLufs NOTIFY targetLufsChanged)
    Q_PROPERTY(int loudnessAnalyzingCount READ loudnessAnalyzingCount NOTIFY loudnessAnalyzingCountChanged)
    Q_PROPERTY(int missingFilesCount READ missingFilesCount NOTIFY missingFilesCountChanged)
    Q_PROPERTY(bool compactListView READ compactListView WRITE setCompactListView NOTIFY compactListViewChanged)
    Q_PROPERTY(QString outputDeviceName READ outputDeviceName WRITE setOutputDeviceName NOTIFY outputDeviceNameChanged)
    Q_PROPERTY(QString managedRoutingSinkName READ managedRoutingSinkName NOTIFY managedRoutingSinkNameChanged)
    Q_PROPERTY(QString managedMonitorDeviceName READ managedMonitorDeviceName NOTIFY managedMonitorDeviceNameChanged)
    Q_PROPERTY(QStringList availableAudioOutputs READ availableAudioOutputs NOTIFY availableAudioOutputsChanged)
    Q_PROPERTY(int hotkeyScope READ hotkeyScope WRITE setHotkeyScope NOTIFY hotkeyScopeChanged)
    Q_PROPERTY(int sharedHotkeyMode READ sharedHotkeyMode WRITE setSharedHotkeyMode NOTIFY sharedHotkeyModeChanged)
    Q_PROPERTY(QString stopAllHotkey READ stopAllHotkey WRITE setStopAllHotkey NOTIFY stopAllHotkeyChanged)
    Q_PROPERTY(QString duckingHotkey READ duckingHotkey WRITE setDuckingHotkey NOTIFY duckingHotkeyChanged)
    Q_PROPERTY(QString openProjectHotkey READ openProjectHotkey WRITE setOpenProjectHotkey NOTIFY openProjectHotkeyChanged)
    Q_PROPERTY(QString saveProjectHotkey READ saveProjectHotkey WRITE setSaveProjectHotkey NOTIFY saveProjectHotkeyChanged)
    Q_PROPERTY(QString saveAsProjectHotkey READ saveAsProjectHotkey WRITE setSaveAsProjectHotkey NOTIFY saveAsProjectHotkeyChanged)
    Q_PROPERTY(QString newTabHotkey READ newTabHotkey WRITE setNewTabHotkey NOTIFY newTabHotkeyChanged)
    Q_PROPERTY(QString importDirectoryHotkey READ importDirectoryHotkey WRITE setImportDirectoryHotkey NOTIFY importDirectoryHotkeyChanged)
    Q_PROPERTY(QString renameTabHotkey READ renameTabHotkey WRITE setRenameTabHotkey NOTIFY renameTabHotkeyChanged)
    Q_PROPERTY(QString pttDialogHotkey READ pttDialogHotkey WRITE setPttDialogHotkey NOTIFY pttDialogHotkeyChanged)
    Q_PROPERTY(QString muteHotkeysHotkey READ muteHotkeysHotkey WRITE setMuteHotkeysHotkey NOTIFY muteHotkeysHotkeyChanged)
    Q_PROPERTY(QString searchHotkey READ searchHotkey WRITE setSearchHotkey NOTIFY searchHotkeyChanged)
    Q_PROPERTY(bool reopenLastProject READ reopenLastProject WRITE setReopenLastProject NOTIFY reopenLastProjectChanged)
    Q_PROPERTY(QString lastProjectPath READ lastProjectPath NOTIFY lastProjectPathChanged)
    Q_PROPERTY(bool persistAppDefaults READ persistAppDefaults WRITE setPersistAppDefaults NOTIFY persistAppDefaultsChanged)
    Q_PROPERTY(bool hardwareVideoDecodingEnabled READ hardwareVideoDecodingEnabled WRITE setHardwareVideoDecodingEnabled NOTIFY hardwareVideoDecodingEnabledChanged)
    Q_PROPERTY(bool hardwareVideoDecodingActive READ hardwareVideoDecodingActive CONSTANT)
    Q_PROPERTY(bool hardwareVideoDecodingSupported READ hardwareVideoDecodingSupported CONSTANT)
    Q_PROPERTY(QString videoDecodingStatusLabel READ videoDecodingStatusLabel CONSTANT)
    Q_PROPERTY(QString videoDecodingModeTag READ videoDecodingModeTag CONSTANT)
    Q_PROPERTY(QString videoDecodingSummary READ videoDecodingSummary CONSTANT)
    Q_PROPERTY(bool videoDecodingRestartRequired READ videoDecodingRestartRequired NOTIFY hardwareVideoDecodingEnabledChanged)
    Q_PROPERTY(PttController* pttController READ pttController CONSTANT)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(bool isDevBuild READ isDevBuild CONSTANT)

public:
    enum HotkeyScope {
        TabScoped = 0, // Mode B: Sound Banks (Tab-Scoped Tiles) - default
        Global = 1     // Mode A: Global across all tabs
    };
    Q_ENUM(HotkeyScope)

    enum SharedHotkeyMode {
        FirstMatch = 0, // Default: trigger first matching tile
        CycleNext = 1,  // Round-robin through tiles sharing the hotkey
        PlayRandom = 2, // Trigger a random tile sharing the hotkey
        PlayAll = 3     // Layer all tiles sharing the hotkey simultaneously
    };
    Q_ENUM(SharedHotkeyMode)

    explicit SoundboardProjectController(QObject *parent = nullptr);
    ~SoundboardProjectController() override;

    SoundboardTabModel* tabModel() const { return m_tabModel; }
    PttController* pttController() const { return m_pttController; }

    QString appVersion() const;
    bool isDevBuild() const;

    QString filePath() const { return m_filePath; }
    bool isDirty() const { return m_isDirty; }

    int windowWidth() const { return m_windowWidth; }
    void setWindowWidth(int w);

    int windowHeight() const { return m_windowHeight; }
    void setWindowHeight(int h);

    bool isFullScreen() const { return m_isFullScreen; }
    void setIsFullScreen(bool fs);

    bool isMaximized() const { return m_isMaximized; }
    void setIsMaximized(bool max);

    qreal tileScale() const { return m_tileScale; }
    void setTileScale(qreal scale);

    qreal masterVolume() const { return m_masterVolume; }
    void setMasterVolume(qreal vol);

    bool isSfxMuted() const { return m_isSfxMuted; }
    void setIsSfxMuted(bool muted);
    Q_INVOKABLE void toggleSfxMuted();

    bool isDuckingActive() const { return m_isDuckingActive; }
    void setIsDuckingActive(bool active);

    qreal duckingVolumeRatio() const { return m_duckingVolumeRatio; }
    void setDuckingVolumeRatio(qreal ratio);

    bool autoDuckEnabled() const { return m_autoDuckEnabled; }
    void setAutoDuckEnabled(bool enabled);

    double autoDuckThresholdDb() const { return m_autoDuckThresholdDb; }
    void setAutoDuckThresholdDb(double db);

    int autoDuckHoldMs() const { return m_autoDuckHoldMs; }
    void setAutoDuckHoldMs(int ms);

    bool isAutoDuckingActive() const { return m_isAutoDuckingActive; }
    bool isEffectiveDuckingActive() const { return m_isDuckingActive || m_isAutoDuckingActive; }
    qreal effectiveDuckingFactor() const { return m_currentDuckingGain; }

    void processVoiceLevelDb(double micDb, int elapsedMs = 33);
    static qreal stepDuckingGain(qreal current, qreal target, int elapsedMs);

    bool autoNormalizeEnabled() const { return m_autoNormalizeEnabled; }
    void setAutoNormalizeEnabled(bool enabled);

    double targetLufs() const { return m_targetLufs; }
    void setTargetLufs(double lufs);

    int loudnessAnalyzingCount() const { return m_lufsActive.size() + m_lufsQueue.size(); }
    Q_INVOKABLE void analyzeAllTilesLoudness(bool forceReanalyze = false);

    int missingFilesCount() const { return m_missingFilesCount; }
    Q_INVOKABLE void refreshMissingFiles();
    Q_INVOKABLE int relocateMissingFilesInFolder(const QString &folderPath);

    bool compactListView() const { return m_compactListView; }
    void setCompactListView(bool compact);

    QString outputDeviceName() const { return m_outputDeviceName; }
    void setOutputDeviceName(const QString &deviceName);

    QString managedRoutingSinkName() const { return m_managedRoutingSinkName; }
    void setManagedRoutingSinkName(const QString &sinkName);

    QString managedMonitorDeviceName() const { return m_managedMonitorDeviceName; }
    void setManagedMonitorDeviceName(const QString &deviceName);

    void setManagedRoutingGains(qreal primaryGain, qreal monitorGain);

    int hotkeyScope() const { return m_hotkeyScope; }
    void setHotkeyScope(int scope);

    int sharedHotkeyMode() const { return m_sharedHotkeyMode; }
    void setSharedHotkeyMode(int mode);

    QString stopAllHotkey() const { return m_stopAllHotkey; }
    void setStopAllHotkey(const QString &hotkey);

    QString duckingHotkey() const { return m_duckingHotkey; }
    void setDuckingHotkey(const QString &hotkey);

    QString openProjectHotkey() const { return m_openProjectHotkey; }
    void setOpenProjectHotkey(const QString &hotkey);

    QString saveProjectHotkey() const { return m_saveProjectHotkey; }
    void setSaveProjectHotkey(const QString &hotkey);

    QString saveAsProjectHotkey() const { return m_saveAsProjectHotkey; }
    void setSaveAsProjectHotkey(const QString &hotkey);

    QString newTabHotkey() const { return m_newTabHotkey; }
    void setNewTabHotkey(const QString &hotkey);

    QString importDirectoryHotkey() const { return m_importDirectoryHotkey; }
    void setImportDirectoryHotkey(const QString &hotkey);

    QString renameTabHotkey() const { return m_renameTabHotkey; }
    void setRenameTabHotkey(const QString &hotkey);

    QString pttDialogHotkey() const { return m_pttDialogHotkey; }
    void setPttDialogHotkey(const QString &hotkey);

    QString muteHotkeysHotkey() const { return m_muteHotkeysHotkey; }
    void setMuteHotkeysHotkey(const QString &hotkey);

    QString searchHotkey() const { return m_searchHotkey; }
    void setSearchHotkey(const QString &hotkey);

    QStringList availableAudioOutputs() const;
    QAudioDevice currentAudioOutputDevice() const;
    QAudioDevice currentMonitorOutputDevice() const;
    Q_INVOKABLE void refreshAudioDevices();
    Q_INVOKABLE void copyToClipboard(const QString &text);
    Q_INVOKABLE QVariantMap systemDiagnostics(bool forceRefresh = false) const;
    Q_INVOKABLE QString sanitizePathForDiagnostics(const QString &filePath) const;
    Q_INVOKABLE bool isLegacyFile(const QString &filePath) const;
    Q_INVOKABLE static QString normalizeLocalFilePath(const QString &pathOrUrl);
    Q_INVOKABLE static QString resolveSaveProjectPath(const QString &pathOrUrl);

    bool reopenLastProject() const { return m_reopenLastProject; }
    void setReopenLastProject(bool enabled);

    QString lastProjectPath() const { return m_lastProjectPath; }
    Q_INVOKABLE void clearLastProjectPath();
    bool loadLastProjectIfEnabled();

    bool persistAppDefaults() const { return m_persistAppDefaults; }
    void setPersistAppDefaults(bool enabled);
    Q_INVOKABLE void saveCurrentSettingsAsDefaults();
    Q_INVOKABLE void resetSavedDefaults();

    bool hardwareVideoDecodingEnabled() const { return m_hardwareVideoDecodingEnabled; }
    void setHardwareVideoDecodingEnabled(bool enabled);
    bool hardwareVideoDecodingActive() const;
    bool hardwareVideoDecodingSupported() const;
    QString videoDecodingStatusLabel() const;
    QString videoDecodingModeTag() const;
    QString videoDecodingSummary() const;
    bool videoDecodingRestartRequired() const;

    bool isPersistenceSuspended() const { return m_persistenceSuspended; }
    void setPersistenceSuspended(bool suspended) { m_persistenceSuspended = suspended; }

    // Serialization
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject &json);

public slots:
    bool newProject();
    bool loadProject(const QString &filePath);
    bool saveProject(const QString &filePath);
    bool save();

    void stopAllSounds();
    void toggleAudioDucking();

signals:
    void filePathChanged();
    void isDirtyChanged();
    void windowGeometryChanged();
    void isFullScreenChanged();
    void isMaximizedChanged();
    void tileScaleChanged();
    void masterVolumeChanged();
    void isSfxMutedChanged();
    void isDuckingActiveChanged();
    void duckingVolumeRatioChanged();
    void autoDuckEnabledChanged();
    void autoDuckThresholdDbChanged();
    void autoDuckHoldMsChanged();
    void isAutoDuckingActiveChanged();
    void effectiveDuckingChanged();
    void effectiveDuckingFactorChanged();
    void autoNormalizeEnabledChanged();
    void targetLufsChanged();
    void loudnessAnalyzingCountChanged();
    void missingFilesCountChanged();
    void compactListViewChanged();
    void outputDeviceNameChanged();
    void managedRoutingSinkNameChanged();
    void managedMonitorDeviceNameChanged();
    void availableAudioOutputsChanged();
    void hotkeyScopeChanged();
    void sharedHotkeyModeChanged();
    void stopAllHotkeyChanged();
    void duckingHotkeyChanged();
    void openProjectHotkeyChanged();
    void saveProjectHotkeyChanged();
    void saveAsProjectHotkeyChanged();
    void newTabHotkeyChanged();
    void importDirectoryHotkeyChanged();
    void renameTabHotkeyChanged();
    void pttDialogHotkeyChanged();
    void muteHotkeysHotkeyChanged();
    void searchHotkeyChanged();
    void reopenLastProjectChanged();
    void lastProjectPathChanged();
    void persistAppDefaultsChanged();
    void hardwareVideoDecodingEnabledChanged();
    void projectLoaded();
    void projectSaved();
    void errorOccurred(const QString &errorMessage);

private:
    void setDirty(bool dirty);
    void connectGridModel(SoundboardGridModel *grid);
    void applyDuckingToAllTiles();
    void startDuckingRamp();
    void onDuckingRampTick();
    void applyMasterVolumeToAllTiles();
    void applyNormalizationToAllTiles();
    void applyOutputDeviceToAllTiles();
    void setupPttCoordination();
    void pumpLoudnessQueue();
    void saveDefaultSetting(const QString &key, const QVariant &value);
    void recordLastProjectPath(const QString &path);

    SoundboardTabModel *m_tabModel{nullptr};
    PttController *m_pttController{nullptr};
    QMediaDevices *m_mediaDevices{nullptr};
    QString m_filePath;
    bool m_isDirty{false};

    // Workspace settings
    int m_windowWidth{1180};
    int m_windowHeight{720};
    bool m_isFullScreen{false};
    bool m_isMaximized{false};
    qreal m_tileScale{1.0};
    qreal m_masterVolume{1.0};
    bool m_isSfxMuted{false};
    bool m_isDuckingActive{false};
    qreal m_duckingVolumeRatio{0.25};
    bool m_autoDuckEnabled{false};
    double m_autoDuckThresholdDb{-30.0};
    int m_autoDuckHoldMs{600};
    bool m_isAutoDuckingActive{false};
    int m_autoDuckHoldRemainingMs{0};
    qreal m_currentDuckingGain{1.0};
    QTimer m_duckingRampTimer;
    int m_missingFilesCount{0};
    bool m_compactListView{false};
    bool m_autoNormalizeEnabled{false};
    double m_targetLufs{-14.0};
    QList<QPointer<SoundTileController>> m_lufsQueue;
    QList<QPointer<SoundTileController>> m_lufsActive;
    QString m_outputDeviceName;
    QString m_managedRoutingSinkName;
    QString m_managedMonitorDeviceName;
    qreal m_managedPrimaryGain{1.0};
    qreal m_managedMonitorGain{1.0};
    int m_hotkeyScope{TabScoped};
    int m_sharedHotkeyMode{FirstMatch};
    QString m_stopAllHotkey{"Ctrl+Space"};
    QString m_duckingHotkey{"Ctrl+D"};
    QString m_openProjectHotkey{"Ctrl+O"};
    QString m_saveProjectHotkey{"Ctrl+S"};
    QString m_saveAsProjectHotkey{"Ctrl+Shift+S"};
    QString m_newTabHotkey{"Ctrl+N"};
    QString m_importDirectoryHotkey{"Ctrl+I"};
    QString m_renameTabHotkey{"F2"};
    QString m_pttDialogHotkey{"Ctrl+Shift+P"};
    QString m_muteHotkeysHotkey{"Ctrl+M"};
    QString m_searchHotkey{"Ctrl+F"};
    bool m_reopenLastProject{true};
    QString m_lastProjectPath;
    bool m_persistAppDefaults{true};
    bool m_hardwareVideoDecodingEnabled{true};
    bool m_loadingProject{false};
    bool m_persistenceSuspended{false};
};

#endif // SOUNDBOARDPROJECTCONTROLLER_H
