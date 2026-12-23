#ifndef WAYLANDGLOBALSHORTCUTS_H
#define WAYLANDGLOBALSHORTCUTS_H

#include <QObject>
#include <QString>
#include <QKeySequence>
#include <QVariantList>
#include <QVariantMap>
#include <QList>
#include <QMap>

#ifdef CASTER_HAS_QTDBUS
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusObjectPath>
#endif

class SoundboardProjectController;

/**
 * @brief XDG Desktop Portal GlobalShortcuts integration for Wayland (and portal-capable desktops).
 *
 * Implements the org.freedesktop.portal.GlobalShortcuts (v1/v2) D-Bus protocol and
 * org.freedesktop.host.portal.Registry for unsandboxed native Linux builds so Caster Soundboard
 * appears natively in desktop shortcut managers (e.g. KDE Plasma System Settings -> Shortcuts,
 * GNOME 48+, Hyprland) and receives global hotkey triggers while unfocused or minimized.
 */
class WaylandGlobalShortcuts : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool isAvailable READ isAvailable NOTIFY availabilityChanged)
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectionChanged)
    Q_PROPERTY(bool isWaylandSession READ isWaylandSession CONSTANT)
    Q_PROPERTY(int portalVersion READ portalVersion NOTIFY availabilityChanged)
    Q_PROPERTY(bool canConfigure READ canConfigure NOTIFY connectionChanged)
    Q_PROPERTY(bool exposeBankSlots READ exposeBankSlots WRITE setExposeBankSlots NOTIFY exposeBankSlotsChanged)
    Q_PROPERTY(bool autoSyncOnLoad READ autoSyncOnLoad WRITE setAutoSyncOnLoad NOTIFY autoSyncOnLoadChanged)
    Q_PROPERTY(int boundShortcutCount READ boundShortcutCount NOTIFY shortcutsChanged)
    Q_PROPERTY(QVariantList boundShortcuts READ boundShortcuts NOTIFY shortcutsChanged)
    Q_PROPERTY(QStringList pttConflicts READ pttConflicts NOTIFY pttConflictsChanged)
    Q_PROPERTY(QString lastRefreshedText READ lastRefreshedText NOTIFY shortcutsChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY statusChanged)

public:
    struct ShortcutSpec {
        QString id;
        QString description;
        QString preferredTrigger;
    };

    static constexpr int kBankSlotCount = 12;
    static constexpr int kMaxTileShortcuts = 64;

    explicit WaylandGlobalShortcuts(QObject *parent = nullptr);
    ~WaylandGlobalShortcuts() override;

    void setProjectController(SoundboardProjectController *project);

    bool isAvailable() const { return m_isAvailable; }
    bool isConnected() const { return m_isConnected; }
    bool isWaylandSession() const;
    int portalVersion() const { return m_portalVersion; }
    bool canConfigure() const { return m_isConnected && m_portalVersion >= 2; }

    bool exposeBankSlots() const { return m_exposeBankSlots; }
    void setExposeBankSlots(bool expose);

    bool autoSyncOnLoad() const { return m_autoSyncOnLoad; }
    void setAutoSyncOnLoad(bool enabled);

    int boundShortcutCount() const { return m_boundShortcuts.size(); }
    QVariantList boundShortcuts() const { return m_boundShortcuts; }
    QStringList pttConflicts() const { return m_pttConflicts; }
    QString lastRefreshedText() const { return m_lastRefreshedText; }
    QString statusText() const { return m_statusText; }
    QString lastError() const { return m_lastError; }

    /**
     * @brief Probes the session D-Bus for org.freedesktop.portal.GlobalShortcuts, registers the
     * host application ID if unsandboxed, creates a portal session, and silently lists any
     * already-bound shortcuts without showing a confirmation popup.
     */
    Q_INVOKABLE void initialize();

    /**
     * @brief Cleanly closes the active portal session (if any).
     */
    Q_INVOKABLE void closeSession();

    /**
     * @brief Registers/updates Caster Soundboard's shortcut definitions with the desktop portal
     * via BindShortcuts. On KDE/GNOME this presents the compositor's shortcut approval/binding UI
     * if new shortcuts are added.
     */
    Q_INVOKABLE void syncShortcuts();

    /**
     * @brief Opens the compositor's native global shortcut configuration dialog.
     * Uses ConfigureShortcuts on portal v2+, falling back to syncShortcuts() (BindShortcuts) on v1.
     */
    Q_INVOKABLE void openSystemConfiguration();

    /**
     * @brief Silently refreshes the list of compositor-bound shortcuts via ListShortcuts.
     */
    Q_INVOKABLE void refreshShortcuts();

    /**
     * @brief Returns the compositor-assigned trigger description for a given shortcut ID (if bound).
     */
    Q_INVOKABLE QString triggerDescriptionForId(const QString &shortcutId) const;

    // --- Pure static helpers (directly unit-testable without a live D-Bus session) ---

    /**
     * @brief Translates a QKeySequence into the XDG Shortcuts Specification trigger format
     * (e.g., "Ctrl+Shift+A" -> "CTRL+SHIFT+a", "Space" -> "space", "F13" -> "F13").
     */
    static QString keySequenceToXdgTrigger(const QKeySequence &seq);

    /**
     * @brief Convenience wrapper converting a Qt hotkey string into XDG Shortcuts format.
     */
    static QString keyStringToXdgTrigger(const QString &hotkeyString);

    /**
     * @brief Builds the deterministic list of global shortcut specifications from a project.
     */
    static QList<ShortcutSpec> buildShortcutSpecs(SoundboardProjectController *project, bool exposeBankSlots);

    static QString tileShortcutId(const QString &tileId);
    static QString tabShortcutId(int tabIndex);
    static QString bankSlotShortcutId(int slotIndex);

    /**
     * @brief Returns true if a portal trigger description (e.g. "V", "Space", "F13", or "V, F13")
     * contains an unmodified single key matching a Linux /dev/uinput KEY_* name (e.g. "KEY_V").
     */
    static bool triggerDescriptionMatchesUInputKey(const QString &triggerDescription, const QString &uinputKeyName);

    /**
     * @brief Returns human-readable warnings for any active PTT profile keys that overlap with
     * active Wayland Global Shortcut triggers.
     */
    static QStringList detectPttConflicts(SoundboardProjectController *project, const QVariantList &boundShortcuts);
    static bool shouldAutoSyncForEnvironment(const QString &xdgCurrentDesktop, const QString &hyprlandSignature);
    static bool isHyprlandSession();

signals:
    void shortcutActivated(const QString &shortcutId);
    void shortcutDeactivated(const QString &shortcutId);
    void availabilityChanged();
    void connectionChanged();
    void shortcutsChanged();
    void pttConflictsChanged();
    void exposeBankSlotsChanged();
    void autoSyncOnLoadChanged();
    void statusChanged();

#ifdef CASTER_HAS_QTDBUS
private slots:
    void onCreateSessionResponse(uint response, const QVariantMap &results);
    void onListShortcutsResponse(uint response, const QVariantMap &results);
    void onBindShortcutsResponse(uint response, const QVariantMap &results);
    void onPortalActivated(const QDBusObjectPath &sessionHandle,
                           const QString &shortcutId,
                           qulonglong timestamp,
                           const QVariantMap &options);
    void onPortalDeactivated(const QDBusObjectPath &sessionHandle,
                             const QString &shortcutId,
                             qulonglong timestamp,
                             const QVariantMap &options);
    void onPortalShortcutsChanged(const QDBusMessage &message);
#endif

private:
    void loadSettings();
    void saveSettings();
    void updateStatus(const QString &status, const QString &error = QString());
    void recomputePttConflicts();

#ifdef CASTER_HAS_QTDBUS
    void registerHostApplication();
    void createPortalSession();
    void performBindShortcuts();
    void queryListShortcuts();
    QString nextToken(const QString &prefix);
    QString predictedRequestPath(const QString &token) const;
    void applyBoundShortcuts(const QVariant &shortcutsVariant);
#endif

    SoundboardProjectController *m_project{nullptr};
    bool m_initialized{false};
    bool m_isAvailable{false};
    bool m_isConnected{false};
    int m_portalVersion{0};
    bool m_exposeBankSlots{false};
    bool m_autoSyncOnLoad{false};
    QString m_statusText;
    QString m_lastError;
    QString m_lastRefreshedText;
    QVariantList m_boundShortcuts;
    QStringList m_pttConflicts;
    QMap<QString, QString> m_triggerById;

#ifdef CASTER_HAS_QTDBUS
    QString m_sessionHandle;
    QString m_pendingCreateRequestPath;
    QString m_pendingListRequestPath;
    QString m_pendingBindRequestPath;
    bool m_bindAfterCreateSession{false};
    bool m_openConfigureAfterBind{false};
    int m_tokenCounter{0};
#endif
};

#ifdef CASTER_HAS_QTDBUS
struct PortalShortcutEntry {
    QString id;
    QVariantMap options;
};
using PortalShortcutList = QList<PortalShortcutEntry>;

Q_DECLARE_METATYPE(PortalShortcutEntry)
Q_DECLARE_METATYPE(PortalShortcutList)

QDBusArgument &operator<<(QDBusArgument &argument, const PortalShortcutEntry &entry);
const QDBusArgument &operator>>(const QDBusArgument &argument, PortalShortcutEntry &entry);
#endif

#endif // WAYLANDGLOBALSHORTCUTS_H
