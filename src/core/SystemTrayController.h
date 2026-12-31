#ifndef SYSTEMTRAYCONTROLLER_H
#define SYSTEMTRAYCONTROLLER_H

#include <QByteArray>
#include <QImage>
#include <QObject>
#include <QString>

#ifdef CASTER_HAS_QTDBUS
class QDBusServiceWatcher;
#endif

/**
 * @brief Native Linux D-Bus StatusNotifierItem (SNI) system tray integration.
 *
 * Exports org.kde.StatusNotifierItem (/StatusNotifierItem) and com.canonical.dbusmenu
 * (/MenuBar) directly over Qt6::DBus without any QtWidgets dependency, supporting KDE Plasma,
 * GNOME (AppIndicator), Waybar/Sway, Hyprland, and X11 system trays as well as Close-to-Tray.
 */
class SystemTrayController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool trayEnabled READ trayEnabled WRITE setTrayEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY settingsChanged)
    Q_PROPERTY(bool isAvailable READ isAvailable NOTIFY availabilityChanged)
    Q_PROPERTY(bool isWindowVisible READ isWindowVisible WRITE setIsWindowVisible NOTIFY stateChanged)
    Q_PROPERTY(bool isDuckingActive READ isDuckingActive WRITE setIsDuckingActive NOTIFY stateChanged)
    Q_PROPERTY(bool isHotkeysMuted READ isHotkeysMuted WRITE setIsHotkeysMuted NOTIFY stateChanged)

public:
    enum MenuItemId {
        MenuRoot = 0,
        MenuShowHide = 1,
        MenuStopAll = 2,
        MenuToggleDucking = 3,
        MenuMuteHotkeys = 4,
        MenuSeparator = 5,
        MenuQuit = 6
    };
    Q_ENUM(MenuItemId)

    explicit SystemTrayController(QObject *parent = nullptr);
    ~SystemTrayController() override;

    bool trayEnabled() const { return m_trayEnabled; }
    void setTrayEnabled(bool enabled);

    bool closeToTray() const { return m_closeToTray; }
    void setCloseToTray(bool closeToTray);

    bool isAvailable() const { return m_isAvailable; }

    bool isWindowVisible() const { return m_isWindowVisible; }
    void setIsWindowVisible(bool visible);

    bool isDuckingActive() const { return m_isDuckingActive; }
    void setIsDuckingActive(bool active);

    bool isHotkeysMuted() const { return m_isHotkeysMuted; }
    void setIsHotkeysMuted(bool muted);

    uint menuRevision() const { return m_menuRevision; }

    Q_INVOKABLE bool shouldMinimizeToTray() const;
    Q_INVOKABLE void handleMenuEvent(int itemId);

    void initialize(bool headless = false);
    void shutdown();

    void setAvailableForTesting(bool available);
    static QByteArray imageToArgb32BigEndian(const QImage &image);

signals:
    void activateRequested();
    void stopAllRequested();
    void toggleDuckingRequested();
    void toggleMuteHotkeysRequested();
    void quitRequested();
    void settingsChanged();
    void availabilityChanged();
    void stateChanged();
    void menuLayoutChanged(uint revision);

private:
    void loadSettings();
    void saveSettings() const;
    void registerTray();
    void unregisterTray();
    void bumpMenuRevision();
#ifdef Q_OS_WIN
    void updateWin32Tooltip();
#endif

    bool m_trayEnabled{true};
    bool m_closeToTray{false};
    bool m_isAvailable{false};
    bool m_isWindowVisible{true};
    bool m_isDuckingActive{false};
    bool m_isHotkeysMuted{false};
    bool m_initialized{false};
    bool m_headless{false};
    uint m_menuRevision{1};

#ifdef CASTER_HAS_QTDBUS
    QString m_serviceName;
    bool m_objectsRegistered{false};
    QDBusServiceWatcher *m_watcher{nullptr};
    QObject *m_sniAdaptor{nullptr};
    QObject *m_menuAdaptor{nullptr};
#endif

#ifdef Q_OS_WIN
    void *m_winHwnd{nullptr};
    void *m_winIcon{nullptr};
    quint32 m_taskbarCreatedMsg{0};
    bool m_winIconAdded{false};
#endif
};

#endif // SYSTEMTRAYCONTROLLER_H
