#include "WaylandGlobalShortcuts.h"
#include "SoundboardProjectController.h"
#include "SoundboardTabModel.h"
#include "SoundboardGridModel.h"
#include "SoundTileController.h"
#include "PttController.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QFile>
#include <QSettings>
#include <QSet>
#include <QTime>
#include <QTimer>
#include <QDebug>
#include <algorithm>

#ifdef CASTER_HAS_QTDBUS
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDBusVariant>

QDBusArgument &operator<<(QDBusArgument &argument, const PortalShortcutEntry &entry)
{
    argument.beginStructure();
    argument << entry.id << entry.options;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalShortcutEntry &entry)
{
    argument.beginStructure();
    argument >> entry.id >> entry.options;
    argument.endStructure();
    return argument;
}
#endif

namespace {
constexpr const char *kAppId = "io.github.covarianttensor.CasterSoundboard";
constexpr const char *kPortalService = "org.freedesktop.portal.Desktop";
constexpr const char *kPortalPath = "/org/freedesktop/portal/desktop";
constexpr const char *kGlobalShortcutsIface = "org.freedesktop.portal.GlobalShortcuts";
constexpr const char *kHostRegistryIface = "org.freedesktop.host.portal.Registry";
constexpr const char *kRequestIface = "org.freedesktop.portal.Request";
constexpr const char *kSessionIface = "org.freedesktop.portal.Session";

QString qtKeyToXkbKeysym(int key)
{
    // Letters (XDG Shortcuts spec expects lowercase XKB keysym names for ASCII letters)
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        return QString(QChar('a' + (key - Qt::Key_A)));
    }
    // Digits
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        return QString(QChar('0' + (key - Qt::Key_0)));
    }
    // Function keys F1..F35 (covers F13..F24 for macro pads / broadcast keyboards)
    if (key >= Qt::Key_F1 && key <= Qt::Key_F35) {
        return QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    }

    switch (key) {
    case Qt::Key_Space:          return QStringLiteral("space");
    case Qt::Key_Return:         return QStringLiteral("Return");
    case Qt::Key_Enter:          return QStringLiteral("KP_Enter");
    case Qt::Key_Escape:         return QStringLiteral("Escape");
    case Qt::Key_Tab:            return QStringLiteral("Tab");
    case Qt::Key_Backtab:        return QStringLiteral("ISO_Left_Tab");
    case Qt::Key_Backspace:      return QStringLiteral("BackSpace");
    case Qt::Key_Delete:         return QStringLiteral("Delete");
    case Qt::Key_Insert:         return QStringLiteral("Insert");
    case Qt::Key_Home:           return QStringLiteral("Home");
    case Qt::Key_End:            return QStringLiteral("End");
    case Qt::Key_PageUp:         return QStringLiteral("Page_Up");
    case Qt::Key_PageDown:       return QStringLiteral("Page_Down");
    case Qt::Key_Up:             return QStringLiteral("Up");
    case Qt::Key_Down:           return QStringLiteral("Down");
    case Qt::Key_Left:           return QStringLiteral("Left");
    case Qt::Key_Right:          return QStringLiteral("Right");
    case Qt::Key_Pause:          return QStringLiteral("Pause");
    case Qt::Key_Print:          return QStringLiteral("Print");
    case Qt::Key_ScrollLock:     return QStringLiteral("Scroll_Lock");
    case Qt::Key_Minus:          return QStringLiteral("minus");
    case Qt::Key_Equal:          return QStringLiteral("equal");
    case Qt::Key_Plus:           return QStringLiteral("plus");
    case Qt::Key_BracketLeft:    return QStringLiteral("bracketleft");
    case Qt::Key_BracketRight:   return QStringLiteral("bracketright");
    case Qt::Key_Backslash:      return QStringLiteral("backslash");
    case Qt::Key_Semicolon:      return QStringLiteral("semicolon");
    case Qt::Key_Apostrophe:     return QStringLiteral("apostrophe");
    case Qt::Key_QuoteLeft:      return QStringLiteral("grave");
    case Qt::Key_Comma:          return QStringLiteral("comma");
    case Qt::Key_Period:         return QStringLiteral("period");
    case Qt::Key_Slash:          return QStringLiteral("slash");
    case Qt::Key_Asterisk:       return QStringLiteral("asterisk");
    case Qt::Key_MediaPlay:      return QStringLiteral("XF86AudioPlay");
    case Qt::Key_MediaPause:     return QStringLiteral("XF86AudioPause");
    case Qt::Key_MediaTogglePlayPause: return QStringLiteral("XF86AudioPlay");
    case Qt::Key_MediaStop:      return QStringLiteral("XF86AudioStop");
    case Qt::Key_MediaNext:      return QStringLiteral("XF86AudioNext");
    case Qt::Key_MediaPrevious:  return QStringLiteral("XF86AudioPrev");
    case Qt::Key_VolumeMute:     return QStringLiteral("XF86AudioMute");
    case Qt::Key_VolumeUp:       return QStringLiteral("XF86AudioRaiseVolume");
    case Qt::Key_VolumeDown:     return QStringLiteral("XF86AudioLowerVolume");
    default:
        return QString();
    }
}

QString qtKeyToUInputNameStrict(int key)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        return QStringLiteral("KEY_%1").arg(QChar('A' + (key - Qt::Key_A)));
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        return QStringLiteral("KEY_%1").arg(QChar('0' + (key - Qt::Key_0)));
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        return QStringLiteral("KEY_F%1").arg(key - Qt::Key_F1 + 1);
    }

    switch (key) {
    case Qt::Key_Space:        return QStringLiteral("KEY_SPACE");
    case Qt::Key_Return:       return QStringLiteral("KEY_ENTER");
    case Qt::Key_Enter:        return QStringLiteral("KEY_KPENTER");
    case Qt::Key_Escape:       return QStringLiteral("KEY_ESC");
    case Qt::Key_Tab:          return QStringLiteral("KEY_TAB");
    case Qt::Key_Backspace:    return QStringLiteral("KEY_BACKSPACE");
    case Qt::Key_Delete:       return QStringLiteral("KEY_DELETE");
    case Qt::Key_Insert:       return QStringLiteral("KEY_INSERT");
    case Qt::Key_Home:         return QStringLiteral("KEY_HOME");
    case Qt::Key_End:          return QStringLiteral("KEY_END");
    case Qt::Key_PageUp:       return QStringLiteral("KEY_PAGEUP");
    case Qt::Key_PageDown:     return QStringLiteral("KEY_PAGEDOWN");
    case Qt::Key_Up:           return QStringLiteral("KEY_UP");
    case Qt::Key_Down:         return QStringLiteral("KEY_DOWN");
    case Qt::Key_Left:         return QStringLiteral("KEY_LEFT");
    case Qt::Key_Right:        return QStringLiteral("KEY_RIGHT");
    case Qt::Key_Pause:        return QStringLiteral("KEY_PAUSE");
    case Qt::Key_ScrollLock:   return QStringLiteral("KEY_SCROLLLOCK");
    case Qt::Key_CapsLock:     return QStringLiteral("KEY_CAPSLOCK");
    case Qt::Key_NumLock:      return QStringLiteral("KEY_NUMLOCK");
    case Qt::Key_Minus:        return QStringLiteral("KEY_MINUS");
    case Qt::Key_Equal:        return QStringLiteral("KEY_EQUAL");
    case Qt::Key_BracketLeft:  return QStringLiteral("KEY_LEFTBRACE");
    case Qt::Key_BracketRight: return QStringLiteral("KEY_RIGHTBRACE");
    case Qt::Key_Backslash:    return QStringLiteral("KEY_BACKSLASH");
    case Qt::Key_Semicolon:    return QStringLiteral("KEY_SEMICOLON");
    case Qt::Key_Apostrophe:   return QStringLiteral("KEY_APOSTROPHE");
    case Qt::Key_QuoteLeft:    return QStringLiteral("KEY_GRAVE");
    case Qt::Key_Comma:        return QStringLiteral("KEY_COMMA");
    case Qt::Key_Period:       return QStringLiteral("KEY_DOT");
    case Qt::Key_Slash:        return QStringLiteral("KEY_SLASH");
    case Qt::Key_Control:      return QStringLiteral("KEY_LEFTCTRL");
    case Qt::Key_Shift:        return QStringLiteral("KEY_LEFTSHIFT");
    case Qt::Key_Alt:          return QStringLiteral("KEY_LEFTALT");
    case Qt::Key_Meta:         return QStringLiteral("KEY_LEFTMETA");
    default:
        return QString();
    }
}
} // namespace

WaylandGlobalShortcuts::WaylandGlobalShortcuts(QObject *parent)
    : QObject(parent)
{
    loadSettings();
#ifdef CASTER_HAS_QTDBUS
    qDBusRegisterMetaType<PortalShortcutEntry>();
    qDBusRegisterMetaType<PortalShortcutList>();
    m_statusText = tr("Not initialized");
#else
    m_statusText = tr("Unavailable (Built without Qt D-Bus)");
#endif
}

WaylandGlobalShortcuts::~WaylandGlobalShortcuts()
{
    closeSession();
}

void WaylandGlobalShortcuts::setProjectController(SoundboardProjectController *project)
{
    if (m_project == project) {
        return;
    }
    if (m_project) {
        disconnect(m_project, nullptr, this, nullptr);
        if (m_project->pttController()) {
            disconnect(m_project->pttController(), nullptr, this, nullptr);
        }
    }

    m_project = project;
    if (m_project) {
        connect(m_project, &SoundboardProjectController::projectLoaded,
                this, [this]() {
                    recomputePttConflicts();
                    if (m_autoSyncOnLoad && m_initialized && m_isAvailable) {
                        qInfo() << "[WaylandGlobalShortcuts] Project loaded; auto-syncing shortcuts with desktop portal";
                        QTimer::singleShot(0, this, &WaylandGlobalShortcuts::syncShortcuts);
                    }
                });
        if (m_project->pttController()) {
            connect(m_project->pttController(), &PttController::profilesChanged,
                    this, &WaylandGlobalShortcuts::recomputePttConflicts);
        }
    }
    recomputePttConflicts();
}

bool WaylandGlobalShortcuts::isWaylandSession() const
{
    if (QGuiApplication::platformName().contains(QStringLiteral("wayland"), Qt::CaseInsensitive)) {
        return true;
    }
    return !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY");
}

bool WaylandGlobalShortcuts::shouldAutoSyncForEnvironment(const QString &xdgCurrentDesktop,
                                                            const QString &hyprlandSignature)
{
    if (!hyprlandSignature.trimmed().isEmpty()) {
        return true;
    }
    return xdgCurrentDesktop.contains(QStringLiteral("hyprland"), Qt::CaseInsensitive);
}

bool WaylandGlobalShortcuts::isHyprlandSession()
{
    return shouldAutoSyncForEnvironment(qEnvironmentVariable("XDG_CURRENT_DESKTOP"),
                                        qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE"));
}

void WaylandGlobalShortcuts::setExposeBankSlots(bool expose)
{
    if (m_exposeBankSlots == expose) {
        return;
    }
    m_exposeBankSlots = expose;
    saveSettings();
    emit exposeBankSlotsChanged();
}

void WaylandGlobalShortcuts::setAutoSyncOnLoad(bool enabled)
{
    if (m_autoSyncOnLoad == enabled) {
        return;
    }
    m_autoSyncOnLoad = enabled;
    saveSettings();
    emit autoSyncOnLoadChanged();
}

void WaylandGlobalShortcuts::loadSettings()
{
    QSettings settings(QStringLiteral("CasterSoundboard"), QStringLiteral("CasterSoundboard"));
    m_exposeBankSlots = settings.value(QStringLiteral("waylandShortcuts/exposeBankSlots"), false).toBool();
    if (settings.contains(QStringLiteral("waylandShortcuts/autoSyncOnLoad"))) {
        m_autoSyncOnLoad = settings.value(QStringLiteral("waylandShortcuts/autoSyncOnLoad")).toBool();
    } else {
        m_autoSyncOnLoad = isHyprlandSession();
    }
}

void WaylandGlobalShortcuts::saveSettings()
{
    QSettings settings(QStringLiteral("CasterSoundboard"), QStringLiteral("CasterSoundboard"));
    settings.setValue(QStringLiteral("waylandShortcuts/exposeBankSlots"), m_exposeBankSlots);
    settings.setValue(QStringLiteral("waylandShortcuts/autoSyncOnLoad"), m_autoSyncOnLoad);
}

void WaylandGlobalShortcuts::updateStatus(const QString &status, const QString &error)
{
    if (m_statusText == status && m_lastError == error) {
        return;
    }
    m_statusText = status;
    m_lastError = error;
    emit statusChanged();
}

QString WaylandGlobalShortcuts::tileShortcutId(const QString &tileId)
{
    return QStringLiteral("tile_") + tileId;
}

QString WaylandGlobalShortcuts::tabShortcutId(int tabIndex)
{
    return QStringLiteral("switch_tab_%1").arg(tabIndex + 1);
}

QString WaylandGlobalShortcuts::bankSlotShortcutId(int slotIndex)
{
    return QStringLiteral("bank_slot_%1").arg(slotIndex + 1);
}

bool WaylandGlobalShortcuts::triggerDescriptionMatchesUInputKey(const QString &triggerDescription, const QString &uinputKeyName)
{
    const QString targetKey = uinputKeyName.trimmed().toUpper();
    if (triggerDescription.trimmed().isEmpty() || targetKey.isEmpty()) {
        return false;
    }

    // KDE / portals may return multiple triggers separated by commas (e.g. "V, F13")
    const QStringList candidates = triggerDescription.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &rawCandidate : candidates) {
        const QString candidate = rawCandidate.trimmed();
        if (candidate.isEmpty()) {
            continue;
        }
        const QKeySequence seq = QKeySequence::fromString(candidate, QKeySequence::NativeText);
        if (seq.count() != 1) {
            continue;
        }
        const QKeyCombination combo = seq[0];
        // A single-key /dev/uinput PTT emission only collides with unmodified single-key shortcuts
        if (combo.keyboardModifiers() != Qt::NoModifier) {
            continue;
        }
        const QString mapped = qtKeyToUInputNameStrict(static_cast<int>(combo.key()));
        if (!mapped.isEmpty() && mapped.compare(targetKey, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

QStringList WaylandGlobalShortcuts::detectPttConflicts(SoundboardProjectController *project, const QVariantList &boundShortcuts)
{
    QStringList conflicts;
    if (!project || !project->pttController() || boundShortcuts.isEmpty()) {
        return conflicts;
    }

    const QVariantList profiles = project->pttController()->profilesList();
    for (const QVariant &profVar : profiles) {
        const QVariantMap prof = profVar.toMap();
        const int mode = prof.value(QStringLiteral("mode")).toInt();
        if (mode == static_cast<int>(Ptt::ModeNone)) {
            continue;
        }

        const QString pttKey = (mode == static_cast<int>(Ptt::ModePushToTalk))
            ? prof.value(QStringLiteral("pttKey")).toString().trimmed()
            : prof.value(QStringLiteral("muteKey")).toString().trimmed();
        if (pttKey.isEmpty()) {
            continue;
        }

        const QString profName = prof.value(QStringLiteral("name")).toString().trimmed();
        const QString displayProf = profName.isEmpty() ? QObject::tr("PTT Profile") : profName;

        for (const QVariant &scVar : boundShortcuts) {
            const QVariantMap sc = scVar.toMap();
            const QString trigger = sc.value(QStringLiteral("trigger")).toString().trimmed();
            if (trigger.isEmpty()) {
                continue;
            }
            if (triggerDescriptionMatchesUInputKey(trigger, pttKey)) {
                const QString scDesc = sc.value(QStringLiteral("description")).toString().trimmed();
                const QString scLabel = scDesc.isEmpty() ? sc.value(QStringLiteral("id")).toString() : scDesc;
                conflicts.append(
                    QObject::tr("Key \"%1\" is assigned to both PTT profile \"%2\" and Wayland Global Shortcut \"%3\". "
                                "Your desktop compositor will intercept this key before Discord/OBS receives it — please use different keys.")
                        .arg(trigger, displayProf, scLabel));
            }
        }
    }

    return conflicts;
}

void WaylandGlobalShortcuts::recomputePttConflicts()
{
    const QStringList next = detectPttConflicts(m_project, m_boundShortcuts);
    if (m_pttConflicts == next) {
        return;
    }
    m_pttConflicts = next;
    emit pttConflictsChanged();
}

QString WaylandGlobalShortcuts::keySequenceToXdgTrigger(const QKeySequence &seq)
{
    if (seq.isEmpty()) {
        return QString();
    }

    const QKeyCombination combo = seq[0];
    const Qt::KeyboardModifiers mods = combo.keyboardModifiers();
    const int key = static_cast<int>(combo.key());

    if (key == 0 || key == Qt::Key_Control || key == Qt::Key_Shift ||
        key == Qt::Key_Alt || key == Qt::Key_Meta) {
        return QString();
    }

    const QString keysym = qtKeyToXkbKeysym(key);
    if (keysym.isEmpty()) {
        return QString();
    }

    QStringList parts;
    if (mods & Qt::ControlModifier) parts << QStringLiteral("CTRL");
    if (mods & Qt::AltModifier)     parts << QStringLiteral("ALT");
    if (mods & Qt::ShiftModifier)   parts << QStringLiteral("SHIFT");
    if (mods & Qt::MetaModifier)    parts << QStringLiteral("LOGO");
    parts << keysym;

    return parts.join(QLatin1Char('+'));
}

QString WaylandGlobalShortcuts::keyStringToXdgTrigger(const QString &hotkeyString)
{
    const QString trimmed = hotkeyString.trimmed();
    if (trimmed.isEmpty()) {
        return QString();
    }
    const QKeySequence seq = SoundTileController::parseHotkeyString(trimmed);
    return keySequenceToXdgTrigger(seq);
}

QList<WaylandGlobalShortcuts::ShortcutSpec> WaylandGlobalShortcuts::buildShortcutSpecs(
    SoundboardProjectController *project,
    bool exposeBankSlots)
{
    QList<ShortcutSpec> specs;
    QSet<QString> usedPreferredTriggers;

    // Prevent proposing duplicate preferred_trigger keys across tabs (e.g., when keys are reused in Bank Mode)
    const auto claimPreferredTrigger = [&](const QString &hotkeyStr) -> QString {
        const QString trig = keyStringToXdgTrigger(hotkeyStr);
        if (trig.isEmpty() || usedPreferredTriggers.contains(trig)) {
            return QString();
        }
        usedPreferredTriggers.insert(trig);
        return trig;
    };

    // 1. Core global production actions (always registered with stable IDs)
    specs.append({
        QStringLiteral("stop_all"),
        QObject::tr("Stop All Sounds (Panic)"),
        project ? claimPreferredTrigger(project->stopAllHotkey()) : QString()
    });
    specs.append({
        QStringLiteral("toggle_ducking"),
        QObject::tr("Toggle Audio Ducking"),
        project ? claimPreferredTrigger(project->duckingHotkey()) : QString()
    });
    specs.append({
        QStringLiteral("toggle_mute_hotkeys"),
        QObject::tr("Mute / Unmute Hotkeys"),
        project ? claimPreferredTrigger(project->muteHotkeysHotkey()) : QString()
    });

    // 2. Optional Active-Tab Bank Slots (for Bank Mode / F13-F24 macro pads)
    if (exposeBankSlots) {
        for (int i = 0; i < kBankSlotCount; ++i) {
            specs.append({
                bankSlotShortcutId(i),
                QObject::tr("Active Tab: Trigger Tile %1").arg(i + 1),
                QString()
            });
        }
    }

    if (!project || !project->tabModel()) {
        return specs;
    }

    SoundboardTabModel *tabModel = project->tabModel();

    // 3. Soundboard tab switching shortcuts (tabs with custom hotkeys, or first 9 when Bank Slots enabled)
    for (int i = 0; i < tabModel->count(); ++i) {
        const QString tabName = tabModel->tabNameAt(i).trimmed();
        const QString customHotkey = tabModel->tabHotkeyAt(i).trimmed();
        if (!customHotkey.isEmpty() || (exposeBankSlots && i < 9)) {
            const QString displayTab = tabName.isEmpty()
                ? QObject::tr("Tab %1").arg(i + 1)
                : tabName;
            specs.append({
                tabShortcutId(i),
                QObject::tr("Switch to Tab: %1").arg(displayTab),
                claimPreferredTrigger(customHotkey)
            });
        }
    }

    // 4. Sound tiles (prioritize tiles with assigned hotkeys, then populated tiles up to cap)
    struct TileEntry {
        QString id;
        QString tabName;
        QString tileName;
        QString hotkey;
        bool hasHotkey;
    };

    QList<TileEntry> hotkeyedTiles;
    QList<TileEntry> populatedTiles;
    QSet<QString> seenIds;

    for (int t = 0; t < tabModel->count(); ++t) {
        SoundboardGridModel *grid = tabModel->gridModelAt(t);
        if (!grid) {
            continue;
        }
        const QString tabName = tabModel->tabNameAt(t).trimmed();
        const QString displayTab = tabName.isEmpty() ? QObject::tr("Tab %1").arg(t + 1) : tabName;

        const auto tiles = grid->tiles();
        for (int idx = 0; idx < tiles.size(); ++idx) {
            SoundTileController *tile = tiles.at(idx);
            if (!tile || tile->id().isEmpty() || seenIds.contains(tile->id())) {
                continue;
            }
            const bool hasHotkey = !tile->keySequence().isEmpty();
            const bool hasMedia = !tile->filePath().trimmed().isEmpty();
            if (!hasHotkey && !hasMedia) {
                continue; // Skip blank placeholder slots
            }

            seenIds.insert(tile->id());
            QString tileLabel = tile->displayName().trimmed();
            if (tileLabel.isEmpty()) {
                tileLabel = QObject::tr("Tile %1").arg(idx + 1);
            }

            TileEntry entry{tile->id(), displayTab, tileLabel, tile->hotkey(), hasHotkey};
            if (hasHotkey) {
                hotkeyedTiles.append(entry);
            } else {
                populatedTiles.append(entry);
            }
        }
    }

    int addedTiles = 0;
    const auto appendTileEntries = [&](const QList<TileEntry> &entries, bool enforceCap) {
        for (const TileEntry &entry : entries) {
            if (enforceCap && addedTiles >= kMaxTileShortcuts) {
                break;
            }
            const QString desc = (tabModel->count() > 1)
                ? QObject::tr("Play: %1 — %2").arg(entry.tabName, entry.tileName)
                : QObject::tr("Play: %1").arg(entry.tileName);
            specs.append({
                tileShortcutId(entry.id),
                desc,
                claimPreferredTrigger(entry.hotkey)
            });
            ++addedTiles;
        }
    };

    // Always include every tile with an explicit hotkey; only cap un-hotkeyed populated tiles.
    appendTileEntries(hotkeyedTiles, false);
    appendTileEntries(populatedTiles, true);

    return specs;
}

void WaylandGlobalShortcuts::initialize()
{
    if (m_initialized) {
        return;
    }
    m_initialized = true;

#ifndef CASTER_HAS_QTDBUS
    updateStatus(tr("Unavailable (Built without Qt D-Bus)"));
    return;
#else
    // Stay cleanly inert in headless/offscreen runs (e.g. unit tests, CLI screenshot capture, --headless)
    const QString platform = QGuiApplication::platformName();
    if (platform.isEmpty() || platform == QStringLiteral("offscreen") || platform == QStringLiteral("minimal")) {
        updateStatus(tr("Inactive (Headless / Offscreen Mode)"));
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        updateStatus(tr("Unavailable (No Session D-Bus)"), bus.lastError().message());
        return;
    }

    if (!bus.interface() || !bus.interface()->isServiceRegistered(QLatin1String(kPortalService))) {
        updateStatus(tr("Unavailable (xdg-desktop-portal not running)"));
        return;
    }

    // Check GlobalShortcuts interface & version property
    QDBusInterface portalProps(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        bus);
    QDBusReply<QDBusVariant> verReply = portalProps.call(
        QStringLiteral("Get"),
        QLatin1String(kGlobalShortcutsIface),
        QStringLiteral("version"));

    if (!verReply.isValid()) {
        updateStatus(tr("Unavailable (Desktop portal does not support GlobalShortcuts)"));
        return;
    }

    m_portalVersion = verReply.value().variant().toInt();
    m_isAvailable = (m_portalVersion >= 1);
    emit availabilityChanged();

    if (!m_isAvailable) {
        updateStatus(tr("Unavailable (Unsupported GlobalShortcuts portal version)"));
        return;
    }

    // Subscribe to portal signals before creating a session
    bus.connect(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QLatin1String(kGlobalShortcutsIface),
        QStringLiteral("Activated"),
        this,
        SLOT(onPortalActivated(QDBusObjectPath,QString,qulonglong,QVariantMap)));

    bus.connect(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QLatin1String(kGlobalShortcutsIface),
        QStringLiteral("Deactivated"),
        this,
        SLOT(onPortalDeactivated(QDBusObjectPath,QString,qulonglong,QVariantMap)));

    bus.connect(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QLatin1String(kGlobalShortcutsIface),
        QStringLiteral("ShortcutsChanged"),
        this,
        SLOT(onPortalShortcutsChanged(QDBusMessage)));

    registerHostApplication();
    if (m_autoSyncOnLoad) {
        qInfo() << "[WaylandGlobalShortcuts] Auto-syncing shortcuts on startup (autoSyncOnLoad=true)";
        m_bindAfterCreateSession = true;
    }
    createPortalSession();
#endif
}

void WaylandGlobalShortcuts::closeSession()
{
#ifdef CASTER_HAS_QTDBUS
    if (!m_sessionHandle.isEmpty()) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.isConnected()) {
            QDBusMessage closeMsg = QDBusMessage::createMethodCall(
                QLatin1String(kPortalService),
                m_sessionHandle,
                QLatin1String(kSessionIface),
                QStringLiteral("Close"));
            // Synchronous close ensures the portal tears down the old session and its
            // stale QActions before a fresh CreateSession + BindShortcuts cycle begins.
            bus.call(closeMsg, QDBus::Block, 2000);
        }
        m_sessionHandle.clear();
    }
    if (m_isConnected) {
        m_isConnected = false;
        emit connectionChanged();
    }
#endif
}

void WaylandGlobalShortcuts::syncShortcuts()
{
#ifdef CASTER_HAS_QTDBUS
    if (!m_isAvailable) {
        m_bindAfterCreateSession = true;
        initialize();
        if (!m_isAvailable) {
            m_bindAfterCreateSession = false;
        }
        return;
    }

    // Per the XDG GlobalShortcuts specification, BindShortcuts may only be called once
    // per session. Always close the prior session and create a fresh one so:
    //  1) repeated syncs (e.g. toggling Bank Slots or adding/removing tiles) are accepted,
    //  2) KDE reloads fresh state from kglobalaccel after edits/deletions in System Settings,
    //  3) removed shortcuts (such as unchecked bank_slot_1..12) are cleanly pruned.
    closeSession();
    m_bindAfterCreateSession = true;
    createPortalSession();
#endif
}

#ifdef CASTER_HAS_QTDBUS
void WaylandGlobalShortcuts::performBindShortcuts()
{
    if (!m_isConnected || m_sessionHandle.isEmpty()) {
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString token = nextToken(QStringLiteral("bind"));
    const QString reqPath = predictedRequestPath(token);

    if (!m_pendingBindRequestPath.isEmpty()) {
        bus.disconnect(QLatin1String(kPortalService), m_pendingBindRequestPath,
                       QLatin1String(kRequestIface), QStringLiteral("Response"),
                       this, SLOT(onBindShortcutsResponse(uint,QVariantMap)));
    }
    m_pendingBindRequestPath = reqPath;

    bus.connect(
        QLatin1String(kPortalService),
        reqPath,
        QLatin1String(kRequestIface),
        QStringLiteral("Response"),
        this,
        SLOT(onBindShortcutsResponse(uint,QVariantMap)));

    const QList<ShortcutSpec> specs = buildShortcutSpecs(m_project, m_exposeBankSlots);
    PortalShortcutList payload;
    payload.reserve(specs.size());
    QStringList specIds;
    specIds.reserve(specs.size());
    for (const ShortcutSpec &spec : specs) {
        QVariantMap opts;
        opts.insert(QStringLiteral("description"), spec.description);
        if (!spec.preferredTrigger.isEmpty()) {
            opts.insert(QStringLiteral("preferred_trigger"), spec.preferredTrigger);
        }
        payload.append(PortalShortcutEntry{spec.id, opts});
        specIds << spec.id;
    }

    qInfo() << "[WaylandGlobalShortcuts] Syncing" << specs.size()
            << "shortcut(s) (exposeBankSlots =" << m_exposeBankSlots << "):" << specIds;

    QVariantMap callOpts;
    callOpts.insert(QStringLiteral("handle_token"), token);

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QLatin1String(kGlobalShortcutsIface),
        QStringLiteral("BindShortcuts"));
    msg << QVariant::fromValue(QDBusObjectPath(m_sessionHandle))
        << QVariant::fromValue(payload)
        << QString() // parent_window (empty string is valid per spec across Wayland/X11)
        << callOpts;

    QDBusReply<QDBusObjectPath> reply = bus.call(msg);
    if (!reply.isValid()) {
        qWarning() << "[WaylandGlobalShortcuts] BindShortcuts failed:" << reply.error().message();
        updateStatus(tr("Connected (XDG Portal v%1)").arg(m_portalVersion), reply.error().message());
        return;
    }

    const QString actualPath = reply.value().path();
    if (!actualPath.isEmpty() && actualPath != reqPath) {
        bus.disconnect(QLatin1String(kPortalService), reqPath,
                       QLatin1String(kRequestIface), QStringLiteral("Response"),
                       this, SLOT(onBindShortcutsResponse(uint,QVariantMap)));
        m_pendingBindRequestPath = actualPath;
        bus.connect(QLatin1String(kPortalService), actualPath,
                    QLatin1String(kRequestIface), QStringLiteral("Response"),
                    this, SLOT(onBindShortcutsResponse(uint,QVariantMap)));
    }
}
#endif

void WaylandGlobalShortcuts::openSystemConfiguration()
{
#ifdef CASTER_HAS_QTDBUS
    if (!m_isConnected || m_sessionHandle.isEmpty()) {
        syncShortcuts();
        return;
    }

    // If no shortcuts are bound yet, bind them first so the app and its actions appear in the UI
    if (m_boundShortcuts.isEmpty()) {
        m_openConfigureAfterBind = (m_portalVersion >= 2);
        syncShortcuts();
        return;
    }

    if (m_portalVersion >= 2) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        QVariantMap options;
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QLatin1String(kPortalService),
            QLatin1String(kPortalPath),
            QLatin1String(kGlobalShortcutsIface),
            QStringLiteral("ConfigureShortcuts"));
        msg << QVariant::fromValue(QDBusObjectPath(m_sessionHandle))
            << QString()
            << options;

        QDBusMessage reply = bus.call(msg);
        if (reply.type() == QDBusMessage::ErrorMessage) {
            qWarning() << "[WaylandGlobalShortcuts] ConfigureShortcuts failed:" << reply.errorMessage();
            updateStatus(tr("Connected (XDG Portal v%1)").arg(m_portalVersion), reply.errorMessage());
        }
    } else {
        syncShortcuts();
    }
#endif
}

void WaylandGlobalShortcuts::refreshShortcuts()
{
#ifdef CASTER_HAS_QTDBUS
    if (!m_isAvailable) {
        m_initialized = false;
        initialize();
        return;
    }

    // Re-creating the portal session forces backends like xdg-desktop-portal-kde to reload
    // fresh actions from kglobalaccel (so external edits/deletions in System Settings are
    // reflected immediately), without showing any confirmation dialog.
    closeSession();
    m_bindAfterCreateSession = false;
    createPortalSession();
#endif
}

#ifdef CASTER_HAS_QTDBUS
void WaylandGlobalShortcuts::queryListShortcuts()
{
    if (!m_isConnected || m_sessionHandle.isEmpty()) {
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString token = nextToken(QStringLiteral("list"));
    const QString reqPath = predictedRequestPath(token);

    if (!m_pendingListRequestPath.isEmpty()) {
        bus.disconnect(QLatin1String(kPortalService), m_pendingListRequestPath,
                       QLatin1String(kRequestIface), QStringLiteral("Response"),
                       this, SLOT(onListShortcutsResponse(uint,QVariantMap)));
    }
    m_pendingListRequestPath = reqPath;

    bus.connect(
        QLatin1String(kPortalService),
        reqPath,
        QLatin1String(kRequestIface),
        QStringLiteral("Response"),
        this,
        SLOT(onListShortcutsResponse(uint,QVariantMap)));

    QVariantMap options;
    options.insert(QStringLiteral("handle_token"), token);

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QLatin1String(kGlobalShortcutsIface),
        QStringLiteral("ListShortcuts"));
    msg << QVariant::fromValue(QDBusObjectPath(m_sessionHandle)) << options;

    QDBusReply<QDBusObjectPath> reply = bus.call(msg);
    if (!reply.isValid()) {
        qWarning() << "[WaylandGlobalShortcuts] ListShortcuts failed:" << reply.error().message();
        return;
    }

    const QString actualPath = reply.value().path();
    if (!actualPath.isEmpty() && actualPath != reqPath) {
        bus.disconnect(QLatin1String(kPortalService), reqPath,
                       QLatin1String(kRequestIface), QStringLiteral("Response"),
                       this, SLOT(onListShortcutsResponse(uint,QVariantMap)));
        m_pendingListRequestPath = actualPath;
        bus.connect(QLatin1String(kPortalService), actualPath,
                    QLatin1String(kRequestIface), QStringLiteral("Response"),
                    this, SLOT(onListShortcutsResponse(uint,QVariantMap)));
    }
}
#endif

QString WaylandGlobalShortcuts::triggerDescriptionForId(const QString &shortcutId) const
{
    return m_triggerById.value(shortcutId);
}

#ifdef CASTER_HAS_QTDBUS
void WaylandGlobalShortcuts::registerHostApplication()
{
    // Flatpak and Snap sandboxes already supply a verified app_id to xdg-desktop-portal.
    // Unsandboxed native builds (.pkg.tar.zst, .deb, .rpm, .xbps, AppImage) must register via
    // org.freedesktop.host.portal.Registry on xdg-desktop-portal >= 1.20 so the portal accepts
    // GlobalShortcuts sessions and displays the app name & icon in desktop Settings.
    if (QFile::exists(QStringLiteral("/.flatpak-info")) || !qEnvironmentVariableIsEmpty("SNAP")) {
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QLatin1String(kHostRegistryIface),
        QStringLiteral("Register"));
    msg << QString::fromLatin1(kAppId) << QVariantMap();

    QDBusMessage reply = bus.call(msg);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        const QString errMsg = reply.errorMessage();
        // Qt 6.12+ QPA may have already registered desktopFileName on this connection,
        // and older xdg-desktop-portal (< 1.20) may not expose Registry.
        if (!errMsg.contains(QStringLiteral("already associated"), Qt::CaseInsensitive)) {
            qInfo() << "[WaylandGlobalShortcuts] Host portal Registry.Register note:" << errMsg;
        }
    } else {
        qInfo() << "[WaylandGlobalShortcuts] Registered host app ID with xdg-desktop-portal:" << kAppId;
    }
}

void WaylandGlobalShortcuts::createPortalSession()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString handleToken = nextToken(QStringLiteral("create"));
    const QString sessionToken = nextToken(QStringLiteral("session"));
    const QString reqPath = predictedRequestPath(handleToken);

    if (!m_pendingCreateRequestPath.isEmpty()) {
        bus.disconnect(QLatin1String(kPortalService), m_pendingCreateRequestPath,
                       QLatin1String(kRequestIface), QStringLiteral("Response"),
                       this, SLOT(onCreateSessionResponse(uint,QVariantMap)));
    }
    m_pendingCreateRequestPath = reqPath;

    bus.connect(
        QLatin1String(kPortalService),
        reqPath,
        QLatin1String(kRequestIface),
        QStringLiteral("Response"),
        this,
        SLOT(onCreateSessionResponse(uint,QVariantMap)));

    QVariantMap options;
    options.insert(QStringLiteral("handle_token"), handleToken);
    options.insert(QStringLiteral("session_handle_token"), sessionToken);

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QLatin1String(kPortalService),
        QLatin1String(kPortalPath),
        QLatin1String(kGlobalShortcutsIface),
        QStringLiteral("CreateSession"));
    msg << options;

    updateStatus(tr("Connecting to XDG GlobalShortcuts Portal..."));

    QDBusReply<QDBusObjectPath> reply = bus.call(msg);
    if (!reply.isValid()) {
        qWarning() << "[WaylandGlobalShortcuts] CreateSession call failed:" << reply.error().message();
        updateStatus(tr("Portal Session Failed"), reply.error().message());
        return;
    }

    const QString actualPath = reply.value().path();
    if (!actualPath.isEmpty() && actualPath != reqPath) {
        bus.disconnect(QLatin1String(kPortalService), reqPath,
                       QLatin1String(kRequestIface), QStringLiteral("Response"),
                       this, SLOT(onCreateSessionResponse(uint,QVariantMap)));
        m_pendingCreateRequestPath = actualPath;
        bus.connect(QLatin1String(kPortalService), actualPath,
                    QLatin1String(kRequestIface), QStringLiteral("Response"),
                    this, SLOT(onCreateSessionResponse(uint,QVariantMap)));
    }
}

QString WaylandGlobalShortcuts::nextToken(const QString &prefix)
{
    ++m_tokenCounter;
    return QStringLiteral("caster_%1_%2_%3")
        .arg(prefix)
        .arg(QCoreApplication::applicationPid())
        .arg(m_tokenCounter);
}

QString WaylandGlobalShortcuts::predictedRequestPath(const QString &token) const
{
    QString sender = QDBusConnection::sessionBus().baseService();
    if (sender.startsWith(QLatin1Char(':'))) {
        sender.remove(0, 1);
    }
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    return QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);
}

void WaylandGlobalShortcuts::applyBoundShortcuts(const QVariant &shortcutsVariant)
{
    PortalShortcutList entries;
    if (shortcutsVariant.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = shortcutsVariant.value<QDBusArgument>();
        arg >> entries;
    } else if (shortcutsVariant.canConvert<PortalShortcutList>()) {
        entries = shortcutsVariant.value<PortalShortcutList>();
    }

    // Sort entries cleanly: Core actions -> Bank slots (1..12) -> Tabs (1..N) -> Named tiles
    const auto sortKey = [](const PortalShortcutEntry &e) -> QPair<int, QPair<int, QString>> {
        if (e.id == QLatin1String("stop_all"))            return {0, {0, e.id}};
        if (e.id == QLatin1String("toggle_ducking"))      return {0, {1, e.id}};
        if (e.id == QLatin1String("toggle_mute_hotkeys")) return {0, {2, e.id}};
        if (e.id.startsWith(QLatin1String("bank_slot_"))) return {1, {e.id.mid(10).toInt(), e.id}};
        if (e.id.startsWith(QLatin1String("switch_tab_")))return {2, {e.id.mid(11).toInt(), e.id}};
        const QString desc = e.options.value(QStringLiteral("description")).toString().toLower();
        return {3, {0, desc}};
    };
    std::sort(entries.begin(), entries.end(), [&](const PortalShortcutEntry &a, const PortalShortcutEntry &b) {
        return sortKey(a) < sortKey(b);
    });

    QVariantList list;
    QMap<QString, QString> triggerMap;
    for (const PortalShortcutEntry &entry : entries) {
        const QString desc = entry.options.value(QStringLiteral("description")).toString();
        const QString trigger = entry.options.value(QStringLiteral("trigger_description")).toString();
        QVariantMap item;
        item.insert(QStringLiteral("id"), entry.id);
        item.insert(QStringLiteral("description"), desc);
        item.insert(QStringLiteral("trigger"), trigger);
        list.append(item);
        if (!trigger.isEmpty()) {
            triggerMap.insert(entry.id, trigger);
        }
    }

    m_boundShortcuts = list;
    m_triggerById = triggerMap;
    m_lastRefreshedText = tr("Updated %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")));
    recomputePttConflicts();
    emit shortcutsChanged();
}

void WaylandGlobalShortcuts::onCreateSessionResponse(uint response, const QVariantMap &results)
{
    QDBusConnection::sessionBus().disconnect(
        QLatin1String(kPortalService), m_pendingCreateRequestPath,
        QLatin1String(kRequestIface), QStringLiteral("Response"),
        this, SLOT(onCreateSessionResponse(uint,QVariantMap)));
    m_pendingCreateRequestPath.clear();

    if (response != 0) {
        m_bindAfterCreateSession = false;
        m_openConfigureAfterBind = false;
        qWarning() << "[WaylandGlobalShortcuts] CreateSession rejected with code:" << response;
        updateStatus(tr("Portal Session Rejected (code %1)").arg(response));
        return;
    }

    QString handle;
    const QVariant rawHandle = results.value(QStringLiteral("session_handle"));
    if (rawHandle.canConvert<QDBusObjectPath>()) {
        handle = rawHandle.value<QDBusObjectPath>().path();
    }
    if (handle.isEmpty()) {
        handle = rawHandle.toString();
    }

    if (handle.isEmpty()) {
        updateStatus(tr("Portal Session Failed (empty handle)"));
        return;
    }

    m_sessionHandle = handle;
    m_isConnected = true;
    emit connectionChanged();

    qInfo() << "[WaylandGlobalShortcuts] Connected to XDG GlobalShortcuts portal v"
            << m_portalVersion << "session:" << m_sessionHandle;
    updateStatus(tr("Connected (XDG Portal v%1)").arg(m_portalVersion));

    if (m_bindAfterCreateSession) {
        m_bindAfterCreateSession = false;
        performBindShortcuts();
    } else {
        // Silently query any existing compositor-persisted bindings without showing a dialog
        queryListShortcuts();
    }
}

void WaylandGlobalShortcuts::onListShortcutsResponse(uint response, const QVariantMap &results)
{
    QDBusConnection::sessionBus().disconnect(
        QLatin1String(kPortalService), m_pendingListRequestPath,
        QLatin1String(kRequestIface), QStringLiteral("Response"),
        this, SLOT(onListShortcutsResponse(uint,QVariantMap)));
    m_pendingListRequestPath.clear();

    if (response != 0) {
        return;
    }

    applyBoundShortcuts(results.value(QStringLiteral("shortcuts")));
    qInfo() << "[WaylandGlobalShortcuts] Loaded" << m_boundShortcuts.size() << "shortcut(s) from desktop portal";
}

void WaylandGlobalShortcuts::onBindShortcutsResponse(uint response, const QVariantMap &results)
{
    QDBusConnection::sessionBus().disconnect(
        QLatin1String(kPortalService), m_pendingBindRequestPath,
        QLatin1String(kRequestIface), QStringLiteral("Response"),
        this, SLOT(onBindShortcutsResponse(uint,QVariantMap)));
    m_pendingBindRequestPath.clear();

    const bool shouldConfigure = m_openConfigureAfterBind;
    m_openConfigureAfterBind = false;

    if (response != 0) {
        qInfo() << "[WaylandGlobalShortcuts] BindShortcuts cancelled or declined (code:" << response << ")";
        return;
    }

    applyBoundShortcuts(results.value(QStringLiteral("shortcuts")));
    updateStatus(tr("Connected (XDG Portal v%1)").arg(m_portalVersion));

    if (shouldConfigure && m_portalVersion >= 2) {
        openSystemConfiguration();
    }
}

void WaylandGlobalShortcuts::onPortalActivated(const QDBusObjectPath &sessionHandle,
                                               const QString &shortcutId,
                                               qulonglong timestamp,
                                               const QVariantMap &options)
{
    Q_UNUSED(timestamp)
    Q_UNUSED(options)
    if (sessionHandle.path() != m_sessionHandle) {
        return;
    }
    emit shortcutActivated(shortcutId);
}

void WaylandGlobalShortcuts::onPortalDeactivated(const QDBusObjectPath &sessionHandle,
                                                 const QString &shortcutId,
                                                 qulonglong timestamp,
                                                 const QVariantMap &options)
{
    Q_UNUSED(timestamp)
    Q_UNUSED(options)
    if (sessionHandle.path() != m_sessionHandle) {
        return;
    }
    emit shortcutDeactivated(shortcutId);
}

void WaylandGlobalShortcuts::onPortalShortcutsChanged(const QDBusMessage &message)
{
    const QList<QVariant> args = message.arguments();
    if (args.size() < 2) {
        return;
    }
    const QDBusObjectPath sessionHandle = args.at(0).value<QDBusObjectPath>();
    if (sessionHandle.path() != m_sessionHandle) {
        return;
    }
    applyBoundShortcuts(args.at(1));
}
#endif
