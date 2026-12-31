#include "HotkeyManager.h"
#include "WaylandGlobalShortcuts.h"
#include "SoundTileController.h"
#include "SoundboardProjectController.h"
#include "SoundboardTabModel.h"
#include "SoundboardGridModel.h"
#include "PttController.h"
#include <QInputDevice>
#include <QRandomGenerator>

HotkeyManager::HotkeyManager(QObject *parent)
    : QObject(parent)
{
    m_portalTimer.start();
}

HotkeyManager::~HotkeyManager()
{
    clear();
}

void HotkeyManager::setIsMuted(bool mute)
{
    if (m_isMuted == mute)
        return;
    m_isMuted = mute;
    emit isMutedChanged();
}

void HotkeyManager::toggleMute()
{
    setIsMuted(!m_isMuted);
}

bool HotkeyManager::isCapturingKey() const
{
    if (m_isCapturingKey)
        return true;
    if (m_monitoredProject && m_monitoredProject->pttController()) {
        return m_monitoredProject->pttController()->isCapturingKey();
    }
    return false;
}

void HotkeyManager::setIsCapturingKey(bool capturing)
{
    if (m_isCapturingKey != capturing) {
        m_isCapturingKey = capturing;
        emit isCapturingKeyChanged(capturing);
    }
    if (m_monitoredProject && m_monitoredProject->pttController()) {
        m_monitoredProject->pttController()->setIsCapturingKey(capturing);
    }
}

int HotkeyManager::sharedHotkeyMode() const
{
    if (m_monitoredProject) {
        return m_monitoredProject->sharedHotkeyMode();
    }
    return m_sharedHotkeyMode;
}

void HotkeyManager::setSharedHotkeyMode(int mode)
{
    mode = qBound(0, mode, 3);
    if (m_monitoredProject) {
        m_monitoredProject->setSharedHotkeyMode(mode);
        return;
    }
    if (m_sharedHotkeyMode == mode) {
        return;
    }
    m_sharedHotkeyMode = mode;
    m_cycleCursor.clear();
    m_lastRandomIndex.clear();
    emit sharedHotkeyModeChanged();
}

void HotkeyManager::registerTile(SoundTileController *tile)
{
    if (!tile || m_registeredTiles.contains(tile))
        return;

    m_registeredTiles.append(tile);
    connect(tile, &SoundTileController::hotkeyChanged, this, &HotkeyManager::onTileHotkeyChanged);
    connect(tile, &QObject::destroyed, this, &HotkeyManager::onTileDestroyed);

    rebuildMap();
}

void HotkeyManager::unregisterTile(SoundTileController *tile)
{
    if (!tile || !m_registeredTiles.contains(tile))
        return;

    m_registeredTiles.removeAll(tile);
    disconnect(tile, &SoundTileController::hotkeyChanged, this, &HotkeyManager::onTileHotkeyChanged);
    disconnect(tile, &QObject::destroyed, this, &HotkeyManager::onTileDestroyed);

    rebuildMap();
}

void HotkeyManager::clear()
{
    for (SoundTileController *tile : m_registeredTiles) {
        if (tile) {
            disconnect(tile, &SoundTileController::hotkeyChanged, this, &HotkeyManager::onTileHotkeyChanged);
            disconnect(tile, &QObject::destroyed, this, &HotkeyManager::onTileDestroyed);
        }
    }
    m_registeredTiles.clear();
    m_keyMap.clear();
    m_cycleCursor.clear();
    m_lastRandomIndex.clear();
    m_customTabKeyMap.clear();
    m_defaultTabKeyMap.clear();
    m_stopAllSeq = QKeySequence();
    m_duckingSeq = QKeySequence();
    m_muteHotkeysSeq = QKeySequence();
    emit keyMapChanged();
}

void HotkeyManager::rescanProject()
{
    clear();
    if (!m_monitoredProject || !m_monitoredProject->tabModel())
        return;

    SoundboardTabModel *tabModel = m_monitoredProject->tabModel();
    int scope = m_monitoredProject->hotkeyScope();

    // Connect to all grids so row additions/removals trigger rescan
    for (int i = 0; i < tabModel->count(); ++i) {
        SoundboardGridModel *grid = tabModel->gridModelAt(i);
        if (grid) {
            connect(grid, &QAbstractItemModel::rowsInserted, this, &HotkeyManager::rescanProject, Qt::UniqueConnection);
            connect(grid, &QAbstractItemModel::rowsRemoved, this, &HotkeyManager::rescanProject, Qt::UniqueConnection);
            connect(grid, &QAbstractItemModel::modelReset, this, &HotkeyManager::rescanProject, Qt::UniqueConnection);
        }
    }

    if (scope == SoundboardProjectController::TabScoped) {
        // Mode B: Bank Mode — only register tiles on currently active tab
        SoundboardGridModel *activeGrid = tabModel->currentGridModel();
        if (activeGrid) {
            for (SoundTileController *tile : activeGrid->tiles()) {
                registerTile(tile);
            }
        }
    } else {
        // Mode A: Global Mode — register tiles across all tabs
        for (int i = 0; i < tabModel->count(); ++i) {
            SoundboardGridModel *grid = tabModel->gridModelAt(i);
            if (grid) {
                for (SoundTileController *tile : grid->tiles()) {
                    registerTile(tile);
                }
            }
        }
    }

    rebuildMap();
}

void HotkeyManager::monitorProject(SoundboardProjectController *project)
{
    if (m_monitoredProject == project)
        return;

    if (m_monitoredProject) {
        disconnect(m_monitoredProject, nullptr, this, nullptr);
        if (m_monitoredProject->tabModel()) {
            disconnect(m_monitoredProject->tabModel(), nullptr, this, nullptr);
        }
    }

    m_monitoredProject = project;
    if (!m_monitoredProject) {
        clear();
        return;
    }

    connect(m_monitoredProject, &SoundboardProjectController::projectLoaded, this, &HotkeyManager::rescanProject);
    connect(m_monitoredProject, &SoundboardProjectController::hotkeyScopeChanged, this, &HotkeyManager::rescanProject);
    connect(m_monitoredProject, &SoundboardProjectController::sharedHotkeyModeChanged, this, [this]() {
        m_cycleCursor.clear();
        m_lastRandomIndex.clear();
        emit sharedHotkeyModeChanged();
    });
    connect(m_monitoredProject, &SoundboardProjectController::stopAllHotkeyChanged, this, &HotkeyManager::rebuildMap);
    connect(m_monitoredProject, &SoundboardProjectController::duckingHotkeyChanged, this, &HotkeyManager::rebuildMap);
    connect(m_monitoredProject, &SoundboardProjectController::muteHotkeysHotkeyChanged, this, &HotkeyManager::rebuildMap);

    if (auto *tabModel = m_monitoredProject->tabModel()) {
        connect(tabModel, &QAbstractItemModel::rowsInserted, this, &HotkeyManager::rescanProject);
        connect(tabModel, &QAbstractItemModel::rowsRemoved, this, &HotkeyManager::rescanProject);
        connect(tabModel, &QAbstractItemModel::modelReset, this, &HotkeyManager::rescanProject);
        connect(tabModel, &QAbstractItemModel::dataChanged, this, &HotkeyManager::onTabModelDataChanged);
        connect(tabModel, &SoundboardTabModel::currentIndexChanged, this, &HotkeyManager::rescanProject);
    }

    rescanProject();
}

void HotkeyManager::onTileHotkeyChanged()
{
    rebuildMap();
}

void HotkeyManager::onTileDestroyed(QObject *obj)
{
    SoundTileController *tile = static_cast<SoundTileController*>(obj);
    m_registeredTiles.removeAll(tile);
    rebuildMap();
}

void HotkeyManager::onTabModelDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight, const QList<int> &roles)
{
    Q_UNUSED(topLeft)
    Q_UNUSED(bottomRight)
    if (roles.isEmpty() || roles.contains(SoundboardTabModel::HotkeyRole)) {
        rebuildMap();
    }
}

void HotkeyManager::rebuildMap()
{
    m_keyMap.clear();
    for (SoundTileController *tile : m_registeredTiles) {
        if (tile && !tile->keySequence().isEmpty()) {
            m_keyMap[tile->keySequence()].append(tile);
        }
    }

    const QList<QKeySequence> trackedCycleKeys = m_cycleCursor.keys();
    for (const QKeySequence &k : trackedCycleKeys) {
        if (!m_keyMap.contains(k)) {
            m_cycleCursor.remove(k);
            m_lastRandomIndex.remove(k);
        }
    }

    m_customTabKeyMap.clear();
    m_defaultTabKeyMap.clear();
    m_stopAllSeq = QKeySequence();
    m_duckingSeq = QKeySequence();
    m_muteHotkeysSeq = QKeySequence();

    if (m_monitoredProject) {
        if (!m_monitoredProject->stopAllHotkey().trimmed().isEmpty()) {
            m_stopAllSeq = SoundTileController::parseHotkeyString(m_monitoredProject->stopAllHotkey());
        }
        if (!m_monitoredProject->duckingHotkey().trimmed().isEmpty()) {
            m_duckingSeq = SoundTileController::parseHotkeyString(m_monitoredProject->duckingHotkey());
        }
        if (!m_monitoredProject->muteHotkeysHotkey().trimmed().isEmpty()) {
            m_muteHotkeysSeq = SoundTileController::parseHotkeyString(m_monitoredProject->muteHotkeysHotkey());
        }
    }

    if (m_monitoredProject && m_monitoredProject->tabModel()) {
        SoundboardTabModel *tabModel = m_monitoredProject->tabModel();
        for (int i = 0; i < tabModel->count(); ++i) {
            QString customKey = tabModel->tabHotkeyAt(i).trimmed();
            if (!customKey.isEmpty()) {
                QKeySequence seq = SoundTileController::parseHotkeyString(customKey);
                if (!seq.isEmpty()) {
                    m_customTabKeyMap.insert(seq, i);
                }
            }

            if (i < 9) {
                QKeySequence defaultSeq = SoundTileController::parseHotkeyString(QString("Alt+%1").arg(i + 1));
                if (!m_customTabKeyMap.contains(defaultSeq)) {
                    m_defaultTabKeyMap.insert(defaultSeq, i);
                }
            }
        }
    }

    emit keyMapChanged();
}

QList<QKeySequence> HotkeyManager::activeGlobalKeySequences() const
{
    QList<QKeySequence> list;
    auto addUnique = [&list](const QKeySequence &seq) {
        if (!seq.isEmpty() && !list.contains(seq)) {
            list.append(seq);
        }
    };

    for (auto it = m_customTabKeyMap.constBegin(); it != m_customTabKeyMap.constEnd(); ++it) {
        addUnique(it.key());
    }
    addUnique(m_stopAllSeq);
    addUnique(m_duckingSeq);
    addUnique(m_muteHotkeysSeq);
    for (auto it = m_keyMap.constBegin(); it != m_keyMap.constEnd(); ++it) {
        addUnique(it.key());
    }
    for (auto it = m_defaultTabKeyMap.constBegin(); it != m_defaultTabKeyMap.constEnd(); ++it) {
        addUnique(it.key());
    }
    return list;
}

bool HotkeyManager::dispatchKeySequence(const QKeySequence &seq, bool allowPortalDedup)
{
    if (seq.isEmpty() || isCapturingKey())
        return false;

    // Allow toggling mute globally even while hotkeys are muted
    if (!allowPortalDedup && !m_muteHotkeysSeq.isEmpty() && seq == m_muteHotkeysSeq) {
        toggleMute();
        return true;
    }

    if (m_isMuted)
        return false;

    // 1. Custom tab hotkey (highest priority for tab navigation)
    if (m_customTabKeyMap.contains(seq)) {
        int tabIdx = m_customTabKeyMap.value(seq);
        if (allowPortalDedup && wasRecentlyTriggeredByPortal(QStringLiteral("switch_tab_%1").arg(tabIdx + 1))) {
            return true;
        }
        if (m_monitoredProject && m_monitoredProject->tabModel()) {
            m_monitoredProject->tabModel()->setCurrentIndex(tabIdx);
            emit tabHotkeyTriggered(tabIdx);
            return true;
        }
    }

    // 2. Global production actions: Stop All Sounds (Panic) & Audio Ducking
    if (!m_stopAllSeq.isEmpty() && seq == m_stopAllSeq) {
        if (allowPortalDedup && wasRecentlyTriggeredByPortal(QStringLiteral("stop_all"))) {
            return true;
        }
        if (m_monitoredProject) {
            m_monitoredProject->stopAllSounds();
        }
        emit stopAllTriggered();
        return true;
    }

    if (!m_duckingSeq.isEmpty() && seq == m_duckingSeq) {
        if (allowPortalDedup && wasRecentlyTriggeredByPortal(QStringLiteral("toggle_ducking"))) {
            return true;
        }
        if (m_monitoredProject) {
            m_monitoredProject->toggleAudioDucking();
        }
        emit duckingTriggered();
        return true;
    }

    // 3. Sound tile hotkey
    if (m_keyMap.contains(seq)) {
        const QList<SoundTileController*> &rawList = m_keyMap.value(seq);
        QList<SoundTileController*> candidates;
        candidates.reserve(rawList.size());
        for (SoundTileController *t : rawList) {
            if (t) {
                candidates.append(t);
            }
        }
        if (!candidates.isEmpty()) {
            const int mode = sharedHotkeyMode();
            if (mode == SoundboardProjectController::PlayAll) {
                for (SoundTileController *tile : candidates) {
                    if (allowPortalDedup && wasRecentlyTriggeredByPortal(QStringLiteral("tile_") + tile->id())) {
                        continue;
                    }
                    tile->trigger();
                    emit hotkeyTriggered(tile);
                }
                return true;
            }

            SoundTileController *chosen = candidates.first();
            if (candidates.size() > 1) {
                if (mode == SoundboardProjectController::CycleNext) {
                    int cursor = m_cycleCursor.value(seq, 0) % candidates.size();
                    chosen = candidates.at(cursor);
                    m_cycleCursor.insert(seq, (cursor + 1) % candidates.size());
                } else if (mode == SoundboardProjectController::PlayRandom) {
                    int prev = m_lastRandomIndex.value(seq, -1);
                    int pick = QRandomGenerator::global()->bounded(candidates.size());
                    if (pick == prev) {
                        pick = (pick + 1 + QRandomGenerator::global()->bounded(candidates.size() - 1)) % candidates.size();
                    }
                    m_lastRandomIndex.insert(seq, pick);
                    chosen = candidates.at(pick);
                }
            }

            if (allowPortalDedup && wasRecentlyTriggeredByPortal(QStringLiteral("tile_") + chosen->id())) {
                return true;
            }
            chosen->trigger();
            emit hotkeyTriggered(chosen);
            return true;
        }
    }

    // 4. Default tab hotkey (Alt+1..Alt+9)
    if (m_defaultTabKeyMap.contains(seq)) {
        int tabIdx = m_defaultTabKeyMap.value(seq);
        if (allowPortalDedup && wasRecentlyTriggeredByPortal(QStringLiteral("switch_tab_%1").arg(tabIdx + 1))) {
            return true;
        }
        if (m_monitoredProject && m_monitoredProject->tabModel()) {
            m_monitoredProject->tabModel()->setCurrentIndex(tabIdx);
            emit tabHotkeyTriggered(tabIdx);
            return true;
        }
    }

    return false;
}

bool HotkeyManager::handleGlobalKeySequence(const QKeySequence &seq)
{
    return dispatchKeySequence(seq, false);
}

bool HotkeyManager::handleKeyEvent(QKeyEvent *event)
{
    if (m_isMuted || !event || isCapturingKey())
        return false;

    // 0. Ignore synthetic keystrokes originating from Caster's own virtual keyboard device
    if (const auto *dev = event->device()) {
        if (dev->name().contains("Caster Soundboard")) {
            return false;
        }
    }

    // Build the QKeySequence from the key event
    int key = event->key();
    if (key == Qt::Key_Control || key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_Meta) {
        return false; // Modifier keys alone don't trigger sounds or switch tabs
    }

    // 0b. Ignore incoming keystroke if it matches an actively transmitting PTT/Mute action
    if (m_monitoredProject && m_monitoredProject->pttController()) {
        PttController *ptt = m_monitoredProject->pttController();
        if (ptt->isTransmitting()) {
            QString keyName = ptt->keyNameFromEvent(key, event->nativeScanCode());
            if (!keyName.isEmpty() && ptt->isTransmittingKey(keyName)) {
                return false;
            }
        }
    }

    Qt::KeyboardModifiers modifiers = event->modifiers();
    QKeySequence seq(key | modifiers);

    if (dispatchKeySequence(seq, true)) {
        event->accept();
        return true;
    }

    return false;
}

void HotkeyManager::recordPortalTrigger(const QString &actionKey)
{
    if (!m_portalTimer.isValid()) {
        m_portalTimer.start();
    }
    m_recentPortalTriggersMs.insert(actionKey, m_portalTimer.elapsed());
}

bool HotkeyManager::wasRecentlyTriggeredByPortal(const QString &actionKey) const
{
    if (!m_portalTimer.isValid() || !m_recentPortalTriggersMs.contains(actionKey)) {
        return false;
    }
    const qint64 elapsed = m_portalTimer.elapsed() - m_recentPortalTriggersMs.value(actionKey);
    return elapsed >= 0 && elapsed < 80;
}

bool HotkeyManager::handlePortalShortcut(const QString &shortcutId, const QString &triggerDescription)
{
    if (shortcutId.isEmpty() || isCapturingKey()) {
        return false;
    }

    // Suppress self-trigger feedback loops when /dev/uinput PTT transmits a key that is
    // also actively bound in the desktop compositor's Wayland Global Shortcuts.
    if (!triggerDescription.isEmpty() && m_monitoredProject && m_monitoredProject->pttController()) {
        PttController *ptt = m_monitoredProject->pttController();
        if (ptt->isTransmitting()) {
            const QStringList activeKeys = ptt->activeTransmittingKeys();
            for (const QString &txKey : activeKeys) {
                if (WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey(triggerDescription, txKey)) {
                    qInfo() << "[HotkeyManager] Suppressed Wayland portal shortcut" << shortcutId
                            << "(" << triggerDescription << ") matching actively transmitting PTT key" << txKey;
                    return false;
                }
            }
        }
    }

    // Allow toggling mute globally even while hotkeys are currently muted
    if (shortcutId == QLatin1String("toggle_mute_hotkeys")) {
        recordPortalTrigger(shortcutId);
        toggleMute();
        return true;
    }

    if (m_isMuted) {
        return false;
    }

    if (shortcutId == QLatin1String("stop_all")) {
        recordPortalTrigger(shortcutId);
        if (m_monitoredProject) {
            m_monitoredProject->stopAllSounds();
        }
        emit stopAllTriggered();
        return true;
    }

    if (shortcutId == QLatin1String("toggle_ducking")) {
        recordPortalTrigger(shortcutId);
        if (m_monitoredProject) {
            m_monitoredProject->toggleAudioDucking();
        }
        emit duckingTriggered();
        return true;
    }

    if (shortcutId.startsWith(QLatin1String("switch_tab_"))) {
        bool ok = false;
        const int tabOneBased = shortcutId.mid(11).toInt(&ok);
        if (ok && tabOneBased >= 1 && m_monitoredProject && m_monitoredProject->tabModel()) {
            const int tabIdx = tabOneBased - 1;
            if (tabIdx < m_monitoredProject->tabModel()->count()) {
                recordPortalTrigger(shortcutId);
                m_monitoredProject->tabModel()->setCurrentIndex(tabIdx);
                emit tabHotkeyTriggered(tabIdx);
                return true;
            }
        }
        return false;
    }

    if (shortcutId.startsWith(QLatin1String("bank_slot_"))) {
        bool ok = false;
        const int slotOneBased = shortcutId.mid(10).toInt(&ok);
        if (ok && slotOneBased >= 1 && m_monitoredProject && m_monitoredProject->tabModel()) {
            SoundboardGridModel *activeGrid = m_monitoredProject->tabModel()->currentGridModel();
            const int tileIdx = slotOneBased - 1;
            if (activeGrid && tileIdx < activeGrid->count()) {
                SoundTileController *tile = activeGrid->tileAt(tileIdx);
                if (tile) {
                    recordPortalTrigger(QStringLiteral("tile_") + tile->id());
                    tile->trigger();
                    emit hotkeyTriggered(tile);
                    return true;
                }
            }
        }
        return false;
    }

    if (shortcutId.startsWith(QLatin1String("tile_"))) {
        const QString tileId = shortcutId.mid(5);
        if (tileId.isEmpty()) {
            return false;
        }

        // Search all tabs in monitored project first (tile UUID is globally unique)
        if (m_monitoredProject && m_monitoredProject->tabModel()) {
            SoundboardTabModel *tabModel = m_monitoredProject->tabModel();
            for (int t = 0; t < tabModel->count(); ++t) {
                SoundboardGridModel *grid = tabModel->gridModelAt(t);
                if (!grid) {
                    continue;
                }
                for (SoundTileController *tile : grid->tiles()) {
                    if (tile && tile->id() == tileId) {
                        recordPortalTrigger(shortcutId);
                        tile->trigger();
                        emit hotkeyTriggered(tile);
                        return true;
                    }
                }
            }
        }

        // Fallback to directly registered tiles (e.g. unit tests without project controller)
        for (SoundTileController *tile : m_registeredTiles) {
            if (tile && tile->id() == tileId) {
                recordPortalTrigger(shortcutId);
                tile->trigger();
                emit hotkeyTriggered(tile);
                return true;
            }
        }
        return false;
    }

    return false;
}

QString HotkeyManager::keySequenceToString(int key, int modifiers) const
{
    if (key == 0 || key == Qt::Key_Control || key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_Meta) {
        return QString();
    }

    int cleanModifiers = 0;
    if (modifiers & Qt::ControlModifier) cleanModifiers |= Qt::ControlModifier;
    if (modifiers & Qt::AltModifier) cleanModifiers |= Qt::AltModifier;
    if (modifiers & Qt::ShiftModifier) cleanModifiers |= Qt::ShiftModifier;
    if (modifiers & Qt::MetaModifier) cleanModifiers |= Qt::MetaModifier;

    QKeySequence seq(key | cleanModifiers);
    return seq.toString(QKeySequence::NativeText);
}

QString HotkeyManager::modifiersToString(int modifiers) const
{
    QStringList parts;
    if (modifiers & Qt::ControlModifier) parts << "Ctrl";
    if (modifiers & Qt::AltModifier) parts << "Alt";
    if (modifiers & Qt::ShiftModifier) parts << "Shift";
    if (modifiers & Qt::MetaModifier) parts << "Meta";
    if (parts.isEmpty()) return QString();
    return parts.join("+") + "+...";
}
