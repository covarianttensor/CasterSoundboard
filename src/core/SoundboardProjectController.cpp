#include "SoundboardProjectController.h"
#include "SoundboardTabModel.h"
#include "SoundboardGridModel.h"
#include "SoundTileController.h"
#include "PttController.h"
#include "LegacyProjectImporter.h"
#include "SystemDiagnostics.h"
#include "CasterVersion.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QUrl>
#include <memory>
#include <QJsonDocument>
#include <QJsonArray>
#include <QGuiApplication>
#include <QClipboard>
#include <QDebug>

SoundboardProjectController::SoundboardProjectController(QObject *parent)
    : QObject(parent)
{
    m_tabModel = new SoundboardTabModel(this);
    m_pttController = new PttController(this);
    m_mediaDevices = new QMediaDevices(this);

    connect(m_pttController, &PttController::profilesChanged, this, [this]() {
        setupPttCoordination();
        setDirty(true);
    });

    connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged, this, [this]() {
        applyOutputDeviceToAllTiles();
        emit availableAudioOutputsChanged();
    });
    connect(m_tabModel, &QAbstractItemModel::dataChanged, this, [this]() {
        setupPttCoordination();
        setDirty(true);
    });
    connect(m_tabModel, &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex &, int first, int last) {
        for (int i = first; i <= last; ++i) {
            SoundboardGridModel *g = m_tabModel->gridModelAt(i);
            if (g) {
                connectGridModel(g);
            }
        }
        applyOutputDeviceToAllTiles();
        applyDuckingToAllTiles();
        applyMasterVolumeToAllTiles();
        applyNormalizationToAllTiles();
        setupPttCoordination();
        refreshMissingFiles();
        setDirty(true);
    });
    connect(m_tabModel, &QAbstractItemModel::rowsRemoved, this, [this]() {
        setupPttCoordination();
        refreshMissingFiles();
        setDirty(true);
    });
    connect(m_tabModel, &QAbstractItemModel::rowsMoved, this, [this]() {
        setupPttCoordination();
        setDirty(true);
    });
    connect(m_tabModel, &SoundboardTabModel::currentGridModelChanged, this, [this]() {
        applyOutputDeviceToAllTiles();
        setupPttCoordination();
    });
    connect(m_tabModel, &SoundboardTabModel::tabRenamed, m_pttController, &PttController::handleTabRenamed);
    connect(m_tabModel, &SoundboardTabModel::tabRemoved, m_pttController, &PttController::handleTabRemoved);
    connect(m_tabModel, &SoundboardTabModel::tabCloned, m_pttController, &PttController::handleTabCloned);

    m_duckingRampTimer.setInterval(30);
    connect(&m_duckingRampTimer, &QTimer::timeout, this, &SoundboardProjectController::onDuckingRampTick);

    QSettings uiSettings(QStringLiteral("JupiterBroadcasting"), QStringLiteral("CasterSoundboard"));
    m_compactListView = uiSettings.value(QStringLiteral("ui/compactListView"), false).toBool();

    newProject();
}

SoundboardProjectController::~SoundboardProjectController()
{
}

void SoundboardProjectController::setWindowWidth(int w)
{
    w = qMax(400, w);
    if (m_windowWidth == w)
        return;
    m_windowWidth = w;
    setDirty(true);
    emit windowGeometryChanged();
}

void SoundboardProjectController::setWindowHeight(int h)
{
    h = qMax(300, h);
    if (m_windowHeight == h)
        return;
    m_windowHeight = h;
    setDirty(true);
    emit windowGeometryChanged();
}

void SoundboardProjectController::setIsFullScreen(bool fs)
{
    if (m_isFullScreen == fs)
        return;
    m_isFullScreen = fs;
    setDirty(true);
    emit isFullScreenChanged();
}

void SoundboardProjectController::setIsMaximized(bool max)
{
    if (m_isMaximized == max)
        return;
    m_isMaximized = max;
    setDirty(true);
    emit isMaximizedChanged();
}

void SoundboardProjectController::setTileScale(qreal scale)
{
    scale = qBound(0.5, scale, 2.5);
    if (qFuzzyCompare(m_tileScale, scale))
        return;
    m_tileScale = scale;
    setDirty(true);
    emit tileScaleChanged();
}

void SoundboardProjectController::setMasterVolume(qreal vol)
{
    vol = qBound(0.0, vol, 1.0);
    if (qFuzzyCompare(m_masterVolume, vol))
        return;
    m_masterVolume = vol;
    applyMasterVolumeToAllTiles();
    setDirty(true);
    emit masterVolumeChanged();
}

void SoundboardProjectController::setIsSfxMuted(bool muted)
{
    if (m_isSfxMuted == muted)
        return;
    m_isSfxMuted = muted;
    applyMasterVolumeToAllTiles();
    setDirty(true);
    emit isSfxMutedChanged();
}

void SoundboardProjectController::toggleSfxMuted()
{
    setIsSfxMuted(!m_isSfxMuted);
}

void SoundboardProjectController::setIsDuckingActive(bool active)
{
    if (m_isDuckingActive == active)
        return;
    m_isDuckingActive = active;
    emit isDuckingActiveChanged();
    emit effectiveDuckingChanged();
    startDuckingRamp();
}

void SoundboardProjectController::setDuckingVolumeRatio(qreal ratio)
{
    ratio = qBound(0.0, ratio, 1.0);
    if (qFuzzyCompare(m_duckingVolumeRatio, ratio))
        return;
    m_duckingVolumeRatio = ratio;
    if (isEffectiveDuckingActive()) {
        startDuckingRamp();
    }
    setDirty(true);
    emit duckingVolumeRatioChanged();
}

void SoundboardProjectController::setAutoDuckEnabled(bool enabled)
{
    if (m_autoDuckEnabled == enabled)
        return;
    m_autoDuckEnabled = enabled;
    setDirty(true);
    emit autoDuckEnabledChanged();

    if (!m_autoDuckEnabled && m_isAutoDuckingActive) {
        m_isAutoDuckingActive = false;
        m_autoDuckHoldRemainingMs = 0;
        emit isAutoDuckingActiveChanged();
        emit effectiveDuckingChanged();
        startDuckingRamp();
    }
}

void SoundboardProjectController::setAutoDuckThresholdDb(double db)
{
    db = qBound(-45.0, db, -10.0);
    if (qFuzzyCompare(m_autoDuckThresholdDb, db))
        return;
    m_autoDuckThresholdDb = db;
    setDirty(true);
    emit autoDuckThresholdDbChanged();
}

void SoundboardProjectController::setAutoDuckHoldMs(int ms)
{
    ms = qBound(200, ms, 2500);
    if (m_autoDuckHoldMs == ms)
        return;
    m_autoDuckHoldMs = ms;
    setDirty(true);
    emit autoDuckHoldMsChanged();
}

qreal SoundboardProjectController::stepDuckingGain(qreal current, qreal target, int elapsedMs)
{
    if (qFuzzyCompare(current + 1.0, target + 1.0)) {
        return target;
    }
    const qreal dt = qMax(1, elapsedMs);
    const qreal step = (target < current)
        ? (dt / 90.0)   // ~90ms responsive attack
        : (dt / 280.0); // ~280ms smooth release
    if (target < current) {
        const qreal next = current - step;
        return (next - target <= 0.002) ? target : qMax(target, next);
    }
    const qreal next = current + step;
    return (target - next <= 0.002) ? target : qMin(target, next);
}

void SoundboardProjectController::processVoiceLevelDb(double micDb, int elapsedMs)
{
    if (!m_autoDuckEnabled) {
        if (m_isAutoDuckingActive) {
            m_isAutoDuckingActive = false;
            m_autoDuckHoldRemainingMs = 0;
            emit isAutoDuckingActiveChanged();
            emit effectiveDuckingChanged();
            startDuckingRamp();
        }
        return;
    }

    if (micDb >= m_autoDuckThresholdDb) {
        m_autoDuckHoldRemainingMs = m_autoDuckHoldMs;
        if (!m_isAutoDuckingActive) {
            m_isAutoDuckingActive = true;
            emit isAutoDuckingActiveChanged();
            emit effectiveDuckingChanged();
            startDuckingRamp();
        }
        return;
    }

    if (m_isAutoDuckingActive) {
        m_autoDuckHoldRemainingMs = qMax(0, m_autoDuckHoldRemainingMs - qMax(1, elapsedMs));
        if (m_autoDuckHoldRemainingMs == 0) {
            m_isAutoDuckingActive = false;
            emit isAutoDuckingActiveChanged();
            emit effectiveDuckingChanged();
            startDuckingRamp();
        }
    }
}

void SoundboardProjectController::startDuckingRamp()
{
    if (!m_duckingRampTimer.isActive()) {
        m_duckingRampTimer.start();
    }
    onDuckingRampTick();
}

void SoundboardProjectController::onDuckingRampTick()
{
    const qreal target = isEffectiveDuckingActive() ? m_duckingVolumeRatio : 1.0;
    const qreal next = stepDuckingGain(m_currentDuckingGain, target, m_duckingRampTimer.interval());
    if (!qFuzzyCompare(m_currentDuckingGain + 1.0, next + 1.0)) {
        m_currentDuckingGain = next;
        applyDuckingToAllTiles();
        emit effectiveDuckingFactorChanged();
    } else if (!qFuzzyCompare(m_currentDuckingGain + 1.0, target + 1.0)) {
        m_currentDuckingGain = target;
        applyDuckingToAllTiles();
        emit effectiveDuckingFactorChanged();
    }

    if (qFuzzyCompare(m_currentDuckingGain + 1.0, target + 1.0)) {
        m_currentDuckingGain = target;
        m_duckingRampTimer.stop();
    }
}

void SoundboardProjectController::setAutoNormalizeEnabled(bool enabled)
{
    if (m_autoNormalizeEnabled == enabled)
        return;
    m_autoNormalizeEnabled = enabled;
    applyNormalizationToAllTiles();
    if (m_autoNormalizeEnabled) {
        analyzeAllTilesLoudness(false);
    }
    setDirty(true);
    emit autoNormalizeEnabledChanged();
}

void SoundboardProjectController::setTargetLufs(double lufs)
{
    lufs = qBound(-24.0, lufs, -6.0);
    if (qFuzzyCompare(m_targetLufs, lufs))
        return;
    m_targetLufs = lufs;
    applyNormalizationToAllTiles();
    setDirty(true);
    emit targetLufsChanged();
}

void SoundboardProjectController::setOutputDeviceName(const QString &deviceName)
{
    if (m_outputDeviceName == deviceName)
        return;
    m_outputDeviceName = deviceName;
    applyOutputDeviceToAllTiles();
    setDirty(true);
    emit outputDeviceNameChanged();
}

void SoundboardProjectController::setManagedRoutingSinkName(const QString &sinkName)
{
    if (m_managedRoutingSinkName == sinkName)
        return;
    m_managedRoutingSinkName = sinkName;
    applyOutputDeviceToAllTiles();
    applyMasterVolumeToAllTiles();
    emit managedRoutingSinkNameChanged();
}

QStringList SoundboardProjectController::availableAudioOutputs() const
{
    QStringList list;
    list.append(tr("Default System Output"));
    const auto outputs = QMediaDevices::audioOutputs();
    for (const auto &dev : outputs) {
        const QString desc = dev.description();
        const QString id = QString::fromUtf8(dev.id());
        // Exclude Caster's own managed internal virtual sinks from the Direct Playback list
        if (desc.contains("Caster_Soundboard", Qt::CaseInsensitive) ||
            desc.contains("Caster Virtual Mic Mixer", Qt::CaseInsensitive) ||
            id.startsWith("SoundboardSink", Qt::CaseInsensitive) ||
            id.endsWith("_Mix", Qt::CaseInsensitive)) {
            continue;
        }
        if (!desc.isEmpty() && !list.contains(desc)) {
            list.append(desc);
        }
    }
    return list;
}

void SoundboardProjectController::refreshAudioDevices()
{
    emit availableAudioOutputsChanged();
}

void SoundboardProjectController::setHotkeyScope(int scope)
{
    scope = qBound(0, scope, 1);
    if (m_hotkeyScope == scope)
        return;
    m_hotkeyScope = scope;
    setDirty(true);
    emit hotkeyScopeChanged();
}

void SoundboardProjectController::setSharedHotkeyMode(int mode)
{
    mode = qBound(0, mode, 3);
    if (m_sharedHotkeyMode == mode)
        return;
    m_sharedHotkeyMode = mode;
    setDirty(true);
    emit sharedHotkeyModeChanged();
}

void SoundboardProjectController::setStopAllHotkey(const QString &hotkey)
{
    if (m_stopAllHotkey == hotkey)
        return;
    m_stopAllHotkey = hotkey;
    setDirty(true);
    emit stopAllHotkeyChanged();
}

void SoundboardProjectController::setDuckingHotkey(const QString &hotkey)
{
    if (m_duckingHotkey == hotkey)
        return;
    m_duckingHotkey = hotkey;
    setDirty(true);
    emit duckingHotkeyChanged();
}

void SoundboardProjectController::setOpenProjectHotkey(const QString &hotkey)
{
    if (m_openProjectHotkey == hotkey)
        return;
    m_openProjectHotkey = hotkey;
    setDirty(true);
    emit openProjectHotkeyChanged();
}

void SoundboardProjectController::setSaveProjectHotkey(const QString &hotkey)
{
    if (m_saveProjectHotkey == hotkey)
        return;
    m_saveProjectHotkey = hotkey;
    setDirty(true);
    emit saveProjectHotkeyChanged();
}

void SoundboardProjectController::setSaveAsProjectHotkey(const QString &hotkey)
{
    if (m_saveAsProjectHotkey == hotkey)
        return;
    m_saveAsProjectHotkey = hotkey;
    setDirty(true);
    emit saveAsProjectHotkeyChanged();
}

void SoundboardProjectController::setNewTabHotkey(const QString &hotkey)
{
    if (m_newTabHotkey == hotkey)
        return;
    m_newTabHotkey = hotkey;
    setDirty(true);
    emit newTabHotkeyChanged();
}

void SoundboardProjectController::setImportDirectoryHotkey(const QString &hotkey)
{
    if (m_importDirectoryHotkey == hotkey)
        return;
    m_importDirectoryHotkey = hotkey;
    setDirty(true);
    emit importDirectoryHotkeyChanged();
}

void SoundboardProjectController::setRenameTabHotkey(const QString &hotkey)
{
    if (m_renameTabHotkey == hotkey)
        return;
    m_renameTabHotkey = hotkey;
    setDirty(true);
    emit renameTabHotkeyChanged();
}

void SoundboardProjectController::setPttDialogHotkey(const QString &hotkey)
{
    if (m_pttDialogHotkey == hotkey)
        return;
    m_pttDialogHotkey = hotkey;
    setDirty(true);
    emit pttDialogHotkeyChanged();
}

void SoundboardProjectController::setMuteHotkeysHotkey(const QString &hotkey)
{
    if (m_muteHotkeysHotkey == hotkey)
        return;
    m_muteHotkeysHotkey = hotkey;
    setDirty(true);
    emit muteHotkeysHotkeyChanged();
}

void SoundboardProjectController::setSearchHotkey(const QString &hotkey)
{
    if (m_searchHotkey == hotkey)
        return;
    m_searchHotkey = hotkey;
    setDirty(true);
    emit searchHotkeyChanged();
}

void SoundboardProjectController::setDirty(bool dirty)
{
    if (m_isDirty == dirty)
        return;
    m_isDirty = dirty;
    emit isDirtyChanged();
}

bool SoundboardProjectController::newProject()
{
    stopAllSounds();

    m_tabModel->clear();
    m_tabModel->addTab("Sound Set 1");

    m_filePath.clear();
    m_isDirty = false;
    m_isSfxMuted = false;
    m_isDuckingActive = false;
    m_autoDuckEnabled = false;
    m_autoDuckThresholdDb = -30.0;
    m_autoDuckHoldMs = 600;
    m_isAutoDuckingActive = false;
    m_autoDuckHoldRemainingMs = 0;
    m_currentDuckingGain = 1.0;
    m_duckingRampTimer.stop();
    m_autoNormalizeEnabled = false;
    m_targetLufs = -14.0;
    m_lufsQueue.clear();
    m_lufsActive.clear();
    m_hotkeyScope = TabScoped;
    m_sharedHotkeyMode = FirstMatch;
    m_isMaximized = false;
    m_stopAllHotkey = "Ctrl+Space";
    m_duckingHotkey = "Ctrl+D";
    m_openProjectHotkey = "Ctrl+O";
    m_saveProjectHotkey = "Ctrl+S";
    m_saveAsProjectHotkey = "Ctrl+Shift+S";
    m_newTabHotkey = "Ctrl+N";
    m_importDirectoryHotkey = "Ctrl+I";
    m_renameTabHotkey = "F2";
    m_pttDialogHotkey = "Ctrl+Shift+P";
    m_muteHotkeysHotkey = "Ctrl+M";
    m_searchHotkey = "Ctrl+F";

    emit filePathChanged();
    emit isDirtyChanged();
    emit isSfxMutedChanged();
    emit isDuckingActiveChanged();
    emit autoDuckEnabledChanged();
    emit autoDuckThresholdDbChanged();
    emit autoDuckHoldMsChanged();
    emit isAutoDuckingActiveChanged();
    emit effectiveDuckingChanged();
    emit effectiveDuckingFactorChanged();
    emit autoNormalizeEnabledChanged();
    emit targetLufsChanged();
    emit loudnessAnalyzingCountChanged();
    emit hotkeyScopeChanged();
    emit sharedHotkeyModeChanged();
    emit isMaximizedChanged();
    emit stopAllHotkeyChanged();
    emit duckingHotkeyChanged();
    emit openProjectHotkeyChanged();
    emit saveProjectHotkeyChanged();
    emit saveAsProjectHotkeyChanged();
    emit newTabHotkeyChanged();
    emit importDirectoryHotkeyChanged();
    emit renameTabHotkeyChanged();
    emit pttDialogHotkeyChanged();
    emit muteHotkeysHotkeyChanged();
    emit searchHotkeyChanged();
    refreshMissingFiles();
    return true;
}

bool SoundboardProjectController::isLegacyFile(const QString &filePath) const
{
    return LegacyProjectImporter::isLegacyFile(filePath);
}

bool SoundboardProjectController::loadProject(const QString &filePath)
{
    if (filePath.isEmpty())
        return false;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(tr("Could not open file for reading: %1").arg(file.errorString()));
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    QJsonObject root;
    bool isLegacy = false;

    if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
        root = doc.object();
    } else if (LegacyProjectImporter::isLegacyBinary(data)) {
        auto result = LegacyProjectImporter::importLegacyProject(data);
        if (!result.success) {
            emit errorOccurred(tr("Invalid or unsupported project file."));
            return false;
        }
        root = result.projectJson;
        isLegacy = true;
    } else {
        emit errorOccurred(tr("Invalid or unsupported project file."));
        return false;
    }

    stopAllSounds();

    if (!fromJson(root)) {
        emit errorOccurred(tr("Failed to parse project contents."));
        return false;
    }

    // An imported legacy board must use Save As, preserving the binary original.
    m_filePath = isLegacy ? QString() : QFileInfo(filePath).absoluteFilePath();
    m_isDirty = isLegacy;

    emit filePathChanged();
    emit isDirtyChanged();
    refreshMissingFiles();
    emit projectLoaded();
    return true;
}

bool SoundboardProjectController::saveProject(const QString &filePath)
{
    if (filePath.isEmpty())
        return false;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        emit errorOccurred(tr("Could not open file for writing: %1").arg(file.errorString()));
        return false;
    }

    QJsonObject root = toJson();
    QJsonDocument doc(root);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    m_filePath = QFileInfo(filePath).absoluteFilePath();
    m_isDirty = false;

    emit filePathChanged();
    emit isDirtyChanged();
    emit projectSaved();
    return true;
}

bool SoundboardProjectController::save()
{
    if (m_filePath.isEmpty())
        return false;
    return saveProject(m_filePath);
}

void SoundboardProjectController::stopAllSounds()
{
    if (m_isAutoDuckingActive) {
        m_isAutoDuckingActive = false;
        m_autoDuckHoldRemainingMs = 0;
        emit isAutoDuckingActiveChanged();
        emit effectiveDuckingChanged();
        startDuckingRamp();
    }
    if (m_pttController) {
        m_pttController->stopAll();
    }
    for (int t = 0; t < m_tabModel->count(); ++t) {
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (grid) {
            for (SoundTileController *tile : grid->tiles()) {
                if (tile && tile->playbackState() != QMediaPlayer::StoppedState) {
                    tile->stop();
                }
            }
        }
    }
}

void SoundboardProjectController::toggleAudioDucking()
{
    setIsDuckingActive(!m_isDuckingActive);
}

void SoundboardProjectController::applyDuckingToAllTiles()
{
    const qreal factor = m_currentDuckingGain;
    for (int t = 0; t < m_tabModel->count(); ++t) {
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (grid) {
            for (SoundTileController *tile : grid->tiles()) {
                if (tile) {
                    tile->setDuckingAttenuation(factor);
                }
            }
        }
    }
}

void SoundboardProjectController::applyMasterVolumeToAllTiles()
{
    // When managed virtual routing is active, keep SoundboardSink at unity (1.0) so
    // sfx_to_mic and sfx_monitor loopbacks maintain completely independent levels & mutes.
    const qreal factor = m_managedRoutingSinkName.isEmpty()
        ? (m_isSfxMuted ? 0.0 : m_masterVolume)
        : 1.0;
    for (int t = 0; t < m_tabModel->count(); ++t) {
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (grid) {
            for (SoundTileController *tile : grid->tiles()) {
                if (tile) {
                    tile->setMasterGain(factor);
                }
            }
        }
    }
}

void SoundboardProjectController::applyNormalizationToAllTiles()
{
    for (int t = 0; t < m_tabModel->count(); ++t) {
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (grid) {
            for (SoundTileController *tile : grid->tiles()) {
                if (tile) {
                    tile->setNormalizationConfig(m_autoNormalizeEnabled, m_targetLufs);
                }
            }
        }
    }
}

void SoundboardProjectController::analyzeAllTilesLoudness(bool forceReanalyze)
{
    for (int t = 0; t < m_tabModel->count(); ++t) {
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (!grid) continue;
        for (SoundTileController *tile : grid->tiles()) {
            if (!tile || tile->filePath().isEmpty()) continue;
            if (!forceReanalyze && tile->hasMeasuredLufs()) continue;

            QString localPath = tile->filePath();
            if (localPath.startsWith(QStringLiteral("file://"))) {
                localPath = QUrl(localPath).toLocalFile();
            } else {
                QUrl url = QUrl::fromUserInput(localPath);
                if (url.isLocalFile()) {
                    localPath = url.toLocalFile();
                }
            }
            if (localPath.isEmpty() || !QFileInfo::exists(localPath)) continue;

            QPointer<SoundTileController> ptr(tile);
            if (!m_lufsActive.contains(ptr) && !m_lufsQueue.contains(ptr)) {
                m_lufsQueue.append(ptr);
            }
        }
    }
    pumpLoudnessQueue();
}

void SoundboardProjectController::pumpLoudnessQueue()
{
    for (int i = m_lufsActive.size() - 1; i >= 0; --i) {
        if (m_lufsActive[i].isNull() || !m_lufsActive[i]->isAnalyzingLoudness()) {
            m_lufsActive.removeAt(i);
        }
    }

    constexpr int kMaxConcurrentLufs = 2;
    while (m_lufsActive.size() < kMaxConcurrentLufs && !m_lufsQueue.isEmpty()) {
        QPointer<SoundTileController> tile = m_lufsQueue.takeFirst();
        if (tile.isNull()) continue;

        tile->analyzeLoudness();
        if (tile->isAnalyzingLoudness()) {
            m_lufsActive.append(tile);
            auto conn = std::make_shared<QMetaObject::Connection>();
            *conn = connect(tile.data(), &SoundTileController::isAnalyzingLoudnessChanged, this, [this, tile, conn]() {
                if (tile.isNull() || !tile->isAnalyzingLoudness()) {
                    disconnect(*conn);
                    m_lufsActive.removeAll(tile);
                    pumpLoudnessQueue();
                }
            });
            connect(tile.data(), &QObject::destroyed, this, [this]() {
                pumpLoudnessQueue();
            });
        }
    }

    emit loudnessAnalyzingCountChanged();
}

QAudioDevice SoundboardProjectController::currentAudioOutputDevice() const
{
    const QString &effectiveTarget = !m_managedRoutingSinkName.isEmpty()
                                         ? m_managedRoutingSinkName
                                         : m_outputDeviceName;
    const auto devices = QMediaDevices::audioOutputs();
    if (!effectiveTarget.isEmpty() &&
        effectiveTarget != tr("Default System Output") &&
        effectiveTarget != QStringLiteral("Default System Output")) {
        // 1. Direct exact match on description or ID
        for (const auto &dev : devices) {
            if (dev.description() == effectiveTarget || dev.id() == effectiveTarget.toUtf8()) {
                return dev;
            }
        }

        // 2. Substring match or virtual managed sink name (e.g. SoundboardSink or Caster_Soundboard)
        for (const auto &dev : devices) {
            const QString desc = dev.description();
            const QByteArray id = dev.id();
            if (id.contains(effectiveTarget.toUtf8()) ||
                desc.contains(effectiveTarget, Qt::CaseInsensitive) ||
                (effectiveTarget.contains("Soundboard", Qt::CaseInsensitive) &&
                 (desc.contains("Caster_Soundboard", Qt::CaseInsensitive) ||
                  desc.contains("Caster Soundboard", Qt::CaseInsensitive) ||
                  desc.contains("Soundboard", Qt::CaseInsensitive)))) {
                return dev;
            }
        }
    }

    return QMediaDevices::defaultAudioOutput();
}

void SoundboardProjectController::connectGridModel(SoundboardGridModel *grid)
{
    if (!grid)
        return;

    grid->disconnect(this);

    connect(grid, &QAbstractItemModel::rowsInserted, this, [this]() {
        applyOutputDeviceToAllTiles();
        applyDuckingToAllTiles();
        applyMasterVolumeToAllTiles();
        applyNormalizationToAllTiles();
        setupPttCoordination();
        refreshMissingFiles();
        setDirty(true);
    });

    connect(grid, &QAbstractItemModel::rowsRemoved, this, [this]() {
        setupPttCoordination();
        refreshMissingFiles();
        setDirty(true);
    });

    connect(grid, &QAbstractItemModel::rowsMoved, this, [this]() {
        setDirty(true);
    });

    connect(grid, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &, const QModelIndex &, const QList<int> &roles) {
        bool isUserEdit = false;
        if (roles.isEmpty()) {
            isUserEdit = true;
        } else {
            for (int r : roles) {
                if (r != SoundboardGridModel::PlaybackStateRole &&
                    r != SoundboardGridModel::PositionMsRole &&
                    r != SoundboardGridModel::DurationMsRole &&
                    r != SoundboardGridModel::HasVideoRole &&
                    r != SoundboardGridModel::TileRole &&
                    r != SoundboardGridModel::IdRole) {
                    isUserEdit = true;
                    break;
                }
            }
        }
        if (isUserEdit) {
            setupPttCoordination();
            setDirty(true);
        }
    });
}

void SoundboardProjectController::applyOutputDeviceToAllTiles()
{
    QAudioDevice targetDevice = currentAudioOutputDevice();

    for (int t = 0; t < m_tabModel->count(); ++t) {
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (grid) {
            for (SoundTileController *tile : grid->tiles()) {
                if (tile) {
                    tile->setAudioOutputDevice(targetDevice);
                }
            }
        }
    }
}

void SoundboardProjectController::setupPttCoordination()
{
    for (int t = 0; t < m_tabModel->count(); ++t) {
        const QString tabName = m_tabModel->tabNameAt(t);
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (!grid) continue;
        for (SoundTileController *tile : grid->tiles()) {
            if (!tile) continue;
            tile->setPlaybackCoordinator([this, tabName](SoundTileController *tile, std::function<void()> onReady) {
                if (m_pttController) {
                    m_pttController->coordinatePlayback(tile, tabName, onReady);
                } else if (onReady) {
                    onReady();
                }
            });
            tile->setStopCoordinator([this](SoundTileController *tile) {
                if (m_pttController) {
                    m_pttController->coordinatePlaybackFinished(tile);
                }
            });
            tile->setOutputDeviceResolver([this]() {
                return currentAudioOutputDevice();
            });
            connect(tile, &SoundTileController::isFileMissingChanged,
                    this, &SoundboardProjectController::refreshMissingFiles, Qt::UniqueConnection);
        }
    }
}

void SoundboardProjectController::setCompactListView(bool compact)
{
    if (m_compactListView == compact)
        return;
    m_compactListView = compact;
    QSettings uiSettings(QStringLiteral("JupiterBroadcasting"), QStringLiteral("CasterSoundboard"));
    uiSettings.setValue(QStringLiteral("ui/compactListView"), m_compactListView);
    emit compactListViewChanged();
}

void SoundboardProjectController::refreshMissingFiles()
{
    int missing = 0;
    if (m_tabModel) {
        for (int t = 0; t < m_tabModel->count(); ++t) {
            SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
            if (!grid) continue;
            for (SoundTileController *tile : grid->tiles()) {
                if (!tile) continue;
                tile->checkFileExists();
                if (tile->isFileMissing()) {
                    ++missing;
                }
            }
        }
    }
    if (m_missingFilesCount != missing) {
        m_missingFilesCount = missing;
        emit missingFilesCountChanged();
    }
}

int SoundboardProjectController::relocateMissingFilesInFolder(const QString &folderPath)
{
    QString cleanFolder = folderPath.trimmed();
    if (cleanFolder.startsWith(QStringLiteral("file://"))) {
        cleanFolder = QUrl(cleanFolder).toLocalFile();
    } else {
        const QUrl url = QUrl::fromUserInput(cleanFolder);
        if (url.isLocalFile()) {
            cleanFolder = url.toLocalFile();
        }
    }
    cleanFolder = QDir::cleanPath(cleanFolder);
    if (cleanFolder.isEmpty() || !QDir(cleanFolder).exists() || !m_tabModel) {
        return 0;
    }

    static const QStringList mediaFilters = {
        QStringLiteral("*.wav"), QStringLiteral("*.mp3"), QStringLiteral("*.ogg"),
        QStringLiteral("*.flac"), QStringLiteral("*.aac"), QStringLiteral("*.m4a"),
        QStringLiteral("*.opus"), QStringLiteral("*.mp4"), QStringLiteral("*.mkv"),
        QStringLiteral("*.webm"), QStringLiteral("*.avi")
    };

    QHash<QString, QString> indexByLowerName;
    QDirIterator it(cleanFolder, mediaFilters, QDir::Files | QDir::Readable,
                    QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
    while (it.hasNext()) {
        it.next();
        const QFileInfo fi = it.fileInfo();
        const QString key = fi.fileName().toLower();
        if (!indexByLowerName.contains(key)) {
            indexByLowerName.insert(key, fi.absoluteFilePath());
        }
    }

    int recovered = 0;
    for (int t = 0; t < m_tabModel->count(); ++t) {
        SoundboardGridModel *grid = m_tabModel->gridModelAt(t);
        if (!grid) continue;
        for (SoundTileController *tile : grid->tiles()) {
            if (!tile || !tile->isFileMissing()) continue;
            QString raw = tile->filePath().trimmed();
            if (raw.startsWith(QStringLiteral("file://"))) {
                raw = QUrl(raw).toLocalFile();
            }
            const QString fileNameKey = QFileInfo(raw).fileName().toLower();
            if (!fileNameKey.isEmpty() && indexByLowerName.contains(fileNameKey)) {
                tile->setFilePath(indexByLowerName.value(fileNameKey));
                ++recovered;
            }
        }
    }

    if (recovered > 0) {
        setDirty(true);
    }
    refreshMissingFiles();
    return recovered;
}

QJsonObject SoundboardProjectController::toJson() const
{
    QJsonObject root;
    root["formatVersion"] = 2;

    // Window & UI settings
    QJsonObject windowObj;
    windowObj["width"] = m_windowWidth;
    windowObj["height"] = m_windowHeight;
    windowObj["fullScreen"] = m_isFullScreen;
    windowObj["maximized"] = m_isMaximized;
    windowObj["tileScale"] = m_tileScale;
    root["window"] = windowObj;

    // Audio & general settings
    QJsonObject audioObj;
    audioObj["masterVolume"] = m_masterVolume;
    audioObj["sfxMuted"] = m_isSfxMuted;
    audioObj["duckingRatio"] = m_duckingVolumeRatio;
    audioObj["autoDuckEnabled"] = m_autoDuckEnabled;
    audioObj["autoDuckThresholdDb"] = m_autoDuckThresholdDb;
    audioObj["autoDuckHoldMs"] = m_autoDuckHoldMs;
    audioObj["autoNormalizeEnabled"] = m_autoNormalizeEnabled;
    audioObj["targetLufs"] = m_targetLufs;
    audioObj["outputDevice"] = m_outputDeviceName;
    root["audio"] = audioObj;

    // Active tab
    root["activeTabIndex"] = m_tabModel->currentIndex();

    // Hotkey settings
    root["hotkeyScope"] = m_hotkeyScope;
    root["sharedHotkeyMode"] = m_sharedHotkeyMode;

    // Global and top bar action shortcuts
    QJsonObject shortcutsObj;
    shortcutsObj["stopAll"] = m_stopAllHotkey;
    shortcutsObj["ducking"] = m_duckingHotkey;
    shortcutsObj["openProject"] = m_openProjectHotkey;
    shortcutsObj["saveProject"] = m_saveProjectHotkey;
    shortcutsObj["saveAsProject"] = m_saveAsProjectHotkey;
    shortcutsObj["newTab"] = m_newTabHotkey;
    shortcutsObj["importDirectory"] = m_importDirectoryHotkey;
    shortcutsObj["renameTab"] = m_renameTabHotkey;
    shortcutsObj["pttDialog"] = m_pttDialogHotkey;
    shortcutsObj["muteHotkeys"] = m_muteHotkeysHotkey;
    shortcutsObj["search"] = m_searchHotkey;
    root["shortcuts"] = shortcutsObj;

    // Push-to-Talk (PTT) profiles
    if (m_pttController) {
        root["pttProfiles"] = m_pttController->toJson();
    }

    // Tabs & sounds
    root["tabs"] = m_tabModel->toJson();

    return root;
}

bool SoundboardProjectController::fromJson(const QJsonObject &json)
{
    QJsonObject win;
    if (json.contains("window") && json["window"].isObject()) {
        win = json["window"].toObject();
    } else if (json.contains("workspace") && json["workspace"].isObject()) {
        win = json["workspace"].toObject();
    }
    if (!win.isEmpty()) {
        setWindowWidth(win.contains("width") ? win["width"].toInt(1180) : win["windowWidth"].toInt(1180));
        setWindowHeight(win.contains("height") ? win["height"].toInt(720) : win["windowHeight"].toInt(720));
        setIsFullScreen(win.contains("fullScreen") ? win["fullScreen"].toBool(false) : win["isFullScreen"].toBool(false));
        setIsMaximized(win.contains("maximized") ? win["maximized"].toBool(false) : win.contains("isMaximized") ? win["isMaximized"].toBool(false) : false);
        setTileScale(win["tileScale"].toDouble(1.0));
    }

    if (json.contains("audio") && json["audio"].isObject()) {
        QJsonObject audio = json["audio"].toObject();
        setMasterVolume(audio["masterVolume"].toDouble(1.0));
        setIsSfxMuted(audio["sfxMuted"].toBool(false));
        setDuckingVolumeRatio(audio["duckingRatio"].toDouble(0.25));
        setAutoDuckEnabled(audio.value("autoDuckEnabled").toBool(false));
        setAutoDuckThresholdDb(audio.value("autoDuckThresholdDb").toDouble(-30.0));
        setAutoDuckHoldMs(audio.value("autoDuckHoldMs").toInt(600));
        setAutoNormalizeEnabled(audio["autoNormalizeEnabled"].toBool(false));
        setTargetLufs(audio["targetLufs"].toDouble(-14.0));
        setOutputDeviceName(audio["outputDevice"].toString());
    } else {
        setAutoDuckEnabled(false);
        setAutoDuckThresholdDb(-30.0);
        setAutoDuckHoldMs(600);
        setAutoNormalizeEnabled(false);
        setTargetLufs(-14.0);
    }

    if (json.contains("hotkeyScope")) {
        setHotkeyScope(json["hotkeyScope"].toInt(TabScoped));
    } else {
        setHotkeyScope(TabScoped);
    }

    if (json.contains("sharedHotkeyMode")) {
        setSharedHotkeyMode(json["sharedHotkeyMode"].toInt(FirstMatch));
    } else {
        setSharedHotkeyMode(FirstMatch);
    }

    if (json.contains("shortcuts") && json["shortcuts"].isObject()) {
        QJsonObject shortcuts = json["shortcuts"].toObject();
        setStopAllHotkey(shortcuts["stopAll"].toString("Ctrl+Space"));
        setDuckingHotkey(shortcuts["ducking"].toString("Ctrl+D"));
        setOpenProjectHotkey(shortcuts.value("openProject").toString("Ctrl+O"));
        setSaveProjectHotkey(shortcuts.value("saveProject").toString("Ctrl+S"));
        setSaveAsProjectHotkey(shortcuts.value("saveAsProject").toString("Ctrl+Shift+S"));
        setNewTabHotkey(shortcuts.value("newTab").toString("Ctrl+N"));
        setImportDirectoryHotkey(shortcuts.value("importDirectory").toString("Ctrl+I"));
        setRenameTabHotkey(shortcuts.value("renameTab").toString("F2"));
        setPttDialogHotkey(shortcuts.value("pttDialog").toString("Ctrl+Shift+P"));
        setMuteHotkeysHotkey(shortcuts.value("muteHotkeys").toString("Ctrl+M"));
        setSearchHotkey(shortcuts.value("search").toString("Ctrl+F"));
    } else {
        setStopAllHotkey("Ctrl+Space");
        setDuckingHotkey("Ctrl+D");
        setOpenProjectHotkey("Ctrl+O");
        setSaveProjectHotkey("Ctrl+S");
        setSaveAsProjectHotkey("Ctrl+Shift+S");
        setNewTabHotkey("Ctrl+N");
        setImportDirectoryHotkey("Ctrl+I");
        setRenameTabHotkey("F2");
        setPttDialogHotkey("Ctrl+Shift+P");
        setMuteHotkeysHotkey("Ctrl+M");
        setSearchHotkey("Ctrl+F");
    }

    if (json.contains("pttProfiles") && json["pttProfiles"].isArray()) {
        if (m_pttController) {
            m_pttController->fromJson(json["pttProfiles"].toArray());
        }
    } else if (m_pttController) {
        m_pttController->fromJson(QJsonArray());
    }

    if (json.contains("tabs") && json["tabs"].isArray()) {
        m_tabModel->fromJson(json["tabs"].toArray());
    }

    if (json.contains("activeTabIndex")) {
        m_tabModel->setCurrentIndex(json["activeTabIndex"].toInt(0));
    }

    applyOutputDeviceToAllTiles();
    applyDuckingToAllTiles();
    applyMasterVolumeToAllTiles();
    applyNormalizationToAllTiles();
    setupPttCoordination();

    return true;
}

void SoundboardProjectController::copyToClipboard(const QString &text)
{
    if (auto clip = QGuiApplication::clipboard()) {
        clip->setText(text);
    }
}

QVariantMap SoundboardProjectController::systemDiagnostics(bool forceRefresh) const
{
    return SystemDiagnostics::collect(forceRefresh);
}

QString SoundboardProjectController::sanitizePathForDiagnostics(const QString &filePath) const
{
    return SystemDiagnostics::sanitizePathForDiagnostics(filePath, QDir::homePath());
}

QString SoundboardProjectController::appVersion() const
{
    return QStringLiteral(CASTER_VERSION_STRING);
}

bool SoundboardProjectController::isDevBuild() const
{
    return CASTER_VERSION_IS_DEV;
}


