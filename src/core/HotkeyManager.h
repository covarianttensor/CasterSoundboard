#ifndef HOTKEYMANAGER_H
#define HOTKEYMANAGER_H

#include <QObject>
#include <QKeySequence>
#include <QMap>
#include <QKeyEvent>
#include <QElapsedTimer>

#include "SoundTileController.h"
#include "SoundboardProjectController.h"

class HotkeyManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool isMuted READ isMuted WRITE setIsMuted NOTIFY isMutedChanged)
    Q_PROPERTY(bool isCapturingKey READ isCapturingKey WRITE setIsCapturingKey NOTIFY isCapturingKeyChanged)
    Q_PROPERTY(int sharedHotkeyMode READ sharedHotkeyMode WRITE setSharedHotkeyMode NOTIFY sharedHotkeyModeChanged)

public:
    explicit HotkeyManager(QObject *parent = nullptr);
    ~HotkeyManager() override;

    bool isMuted() const { return m_isMuted; }
    void setIsMuted(bool mute);

    bool isCapturingKey() const;
    Q_INVOKABLE void setIsCapturingKey(bool capturing);

    int sharedHotkeyMode() const;
    void setSharedHotkeyMode(int mode);

    Q_INVOKABLE void registerTile(SoundTileController *tile);
    Q_INVOKABLE void unregisterTile(SoundTileController *tile);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void monitorProject(SoundboardProjectController *project);

    // In-app key dispatch (returns true if an assigned hotkey matched and triggered)
    Q_INVOKABLE bool handleKeyEvent(QKeyEvent *event);

    // System-wide key sequence dispatch (e.g. Win32 global hotkeys hook)
    Q_INVOKABLE bool handleGlobalKeySequence(const QKeySequence &seq);

    // Returns all currently active tile, tab, and action key sequences
    QList<QKeySequence> activeGlobalKeySequences() const;

    // XDG GlobalShortcuts portal dispatch (Wayland system-wide hotkeys)
    Q_INVOKABLE bool handlePortalShortcut(const QString &shortcutId, const QString &triggerDescription = QString());

    // Helpers to format keyboard shortcuts for UI prompts
    Q_INVOKABLE QString keySequenceToString(int key, int modifiers) const;
    Q_INVOKABLE QString modifiersToString(int modifiers) const;

public slots:
    void toggleMute();
    void rescanProject();

signals:
    void isMutedChanged();
    void isCapturingKeyChanged(bool capturing);
    void sharedHotkeyModeChanged();
    void hotkeyTriggered(SoundTileController *tile);
    void tabHotkeyTriggered(int tabIndex);
    void stopAllTriggered();
    void duckingTriggered();
    void keyMapChanged();

private slots:
    void onTileHotkeyChanged();
    void onTileDestroyed(QObject *obj);
    void onTabModelDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight, const QList<int> &roles);

private:
    void rebuildMap();
    bool dispatchKeySequence(const QKeySequence &seq, bool allowPortalDedup);
    void recordPortalTrigger(const QString &actionKey);
    bool wasRecentlyTriggeredByPortal(const QString &actionKey) const;

    bool m_isMuted{false};
    bool m_isCapturingKey{false};
    int m_sharedHotkeyMode{SoundboardProjectController::FirstMatch};
    SoundboardProjectController *m_monitoredProject{nullptr};
    QList<SoundTileController*> m_registeredTiles;
    QMap<QKeySequence, QList<SoundTileController*>> m_keyMap;
    QMap<QKeySequence, int> m_cycleCursor;
    QMap<QKeySequence, int> m_lastRandomIndex;
    QMap<QKeySequence, int> m_customTabKeyMap;
    QMap<QKeySequence, int> m_defaultTabKeyMap;
    QKeySequence m_stopAllSeq;
    QKeySequence m_duckingSeq;
    QKeySequence m_muteHotkeysSeq;
    QElapsedTimer m_portalTimer;
    QMap<QString, qint64> m_recentPortalTriggersMs;
};

#endif // HOTKEYMANAGER_H
