#ifndef WIN32GLOBALHOTKEYS_H
#define WIN32GLOBALHOTKEYS_H

#include <QKeySequence>
#include <QObject>
#include <QSet>
#include <QString>

class HotkeyManager;

/**
 * @brief Windows system-wide global hotkey monitor using a non-consuming WH_KEYBOARD_LL hook.
 *
 * Allows sound tiles, tab switches, Panic Stop, Ducking, and Mute Hotkeys to trigger while
 * Caster Soundboard is unfocused or minimized (including during games/streams). Always passes
 * keystrokes through to the active application and ignores synthetic PTT keys stamped with
 * UInputChannel::kSyntheticInputExtraInfo.
 */
class Win32GlobalHotkeys : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool isSupported READ isSupported CONSTANT)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(bool isActive READ isActive NOTIFY statusChanged)
    Q_PROPERTY(int registeredCount READ registeredCount NOTIFY statusChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)

public:
    static constexpr quint32 kModCtrl  = 1u << 0;
    static constexpr quint32 kModAlt   = 1u << 1;
    static constexpr quint32 kModShift = 1u << 2;
    static constexpr quint32 kModMeta  = 1u << 3;

    explicit Win32GlobalHotkeys(QObject *parent = nullptr);
    ~Win32GlobalHotkeys() override;

    void setHotkeyManager(HotkeyManager *manager);

    bool isSupported() const;
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);
    bool isActive() const { return m_isActive; }
    int registeredCount() const { return m_watchedCombos.size(); }
    QString statusText() const { return m_statusText; }

    Q_INVOKABLE void initialize(bool headless = false);
    Q_INVOKABLE void shutdown();
    Q_INVOKABLE void rebuildWatchedCombos();

    // --- Pure static cross-platform helpers (unit-testable on Linux & Windows) ---
    static int vkToQtKey(quint32 vk);
    static quint32 qtKeyToVk(int qtKey);
    static quint64 packCombo(quint32 vk, quint32 modMask);
    static quint64 keySequenceToWin32Combo(const QKeySequence &seq);
    static QKeySequence win32ComboToKeySequence(quint32 vk, quint32 modMask);

signals:
    void enabledChanged();
    void statusChanged();

private:
    void loadSettings();
    void saveSettings() const;
    void installHook();
    void uninstallHook();
    void updateStatusText();

    HotkeyManager *m_hotkeyManager{nullptr};
    bool m_enabled{true};
    bool m_isActive{false};
    bool m_initialized{false};
    bool m_headless{false};
    QString m_statusText;
    QSet<quint64> m_watchedCombos;
    QSet<quint32> m_heldVks;
    void *m_hookHandle{nullptr};

    friend class Win32GlobalHotkeysHookHelper;
};

#endif // WIN32GLOBALHOTKEYS_H
