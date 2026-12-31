#include "SystemTrayController.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QSettings>
#include <QDebug>
#include <QMetaObject>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <cwchar>
#endif

#ifdef CASTER_HAS_QTDBUS
#include <QDBusAbstractAdaptor>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#endif

#ifdef CASTER_HAS_QTDBUS
struct SniIconPixmap
{
    int width = 0;
    int height = 0;
    QByteArray data;
};
using SniIconPixmapList = QList<SniIconPixmap>;

struct SniToolTip
{
    QString iconName;
    SniIconPixmapList iconData;
    QString title;
    QString description;
};

struct DbusMenuLayoutItem
{
    int id = 0;
    QVariantMap properties;
    QList<QDBusVariant> children;
};

struct DbusMenuPropertyEntry
{
    int id = 0;
    QVariantMap properties;
};
using DbusMenuPropertyEntryList = QList<DbusMenuPropertyEntry>;

Q_DECLARE_METATYPE(SniIconPixmap)
Q_DECLARE_METATYPE(SniIconPixmapList)
Q_DECLARE_METATYPE(SniToolTip)
Q_DECLARE_METATYPE(DbusMenuLayoutItem)
Q_DECLARE_METATYPE(DbusMenuPropertyEntry)
Q_DECLARE_METATYPE(DbusMenuPropertyEntryList)

static QDBusArgument &operator<<(QDBusArgument &arg, const SniIconPixmap &pixmap)
{
    arg.beginStructure();
    arg << pixmap.width << pixmap.height << pixmap.data;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, SniIconPixmap &pixmap)
{
    arg.beginStructure();
    arg >> pixmap.width >> pixmap.height >> pixmap.data;
    arg.endStructure();
    return arg;
}

static QDBusArgument &operator<<(QDBusArgument &arg, const SniToolTip &tip)
{
    arg.beginStructure();
    arg << tip.iconName << tip.iconData << tip.title << tip.description;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, SniToolTip &tip)
{
    arg.beginStructure();
    arg >> tip.iconName >> tip.iconData >> tip.title >> tip.description;
    arg.endStructure();
    return arg;
}

static QDBusArgument &operator<<(QDBusArgument &arg, const DbusMenuLayoutItem &item)
{
    arg.beginStructure();
    arg << item.id << item.properties << item.children;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, DbusMenuLayoutItem &item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties >> item.children;
    arg.endStructure();
    return arg;
}

static QDBusArgument &operator<<(QDBusArgument &arg, const DbusMenuPropertyEntry &entry)
{
    arg.beginStructure();
    arg << entry.id << entry.properties;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, DbusMenuPropertyEntry &entry)
{
    arg.beginStructure();
    arg >> entry.id >> entry.properties;
    arg.endStructure();
    return arg;
}

namespace {

constexpr const char *kSniPath = "/StatusNotifierItem";
constexpr const char *kMenuPath = "/MenuBar";
constexpr const char *kWatcherService = "org.kde.StatusNotifierWatcher";
constexpr const char *kWatcherPath = "/StatusNotifierWatcher";
constexpr const char *kWatcherIface = "org.kde.StatusNotifierWatcher";

SniIconPixmapList buildAppIconPixmaps()
{
    SniIconPixmapList list;
    QImage base(QStringLiteral(":/qt/qml/CasterSoundboard/src/qml/icons/app.png"));
    if (base.isNull()) {
        return list;
    }

    for (const int sz : {24, 48}) {
        const QImage scaled = base.scaled(sz, sz, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const QByteArray bytes = SystemTrayController::imageToArgb32BigEndian(scaled);
        if (!bytes.isEmpty()) {
            list.append(SniIconPixmap{scaled.width(), scaled.height(), bytes});
        }
    }
    return list;
}

void registerSniDbusTypes()
{
    static bool registered = false;
    if (registered) {
        return;
    }
    registered = true;
    qDBusRegisterMetaType<SniIconPixmap>();
    qDBusRegisterMetaType<SniIconPixmapList>();
    qDBusRegisterMetaType<SniToolTip>();
    qDBusRegisterMetaType<DbusMenuLayoutItem>();
    qDBusRegisterMetaType<DbusMenuPropertyEntry>();
    qDBusRegisterMetaType<DbusMenuPropertyEntryList>();
}

} // namespace

class StatusNotifierItemAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")

    Q_PROPERTY(QString Category READ category CONSTANT)
    Q_PROPERTY(QString Id READ id CONSTANT)
    Q_PROPERTY(QString Title READ title CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
    Q_PROPERTY(uint WindowId READ windowId CONSTANT)
    Q_PROPERTY(QString IconName READ iconName CONSTANT)
    Q_PROPERTY(SniIconPixmapList IconPixmap READ iconPixmap CONSTANT)
    Q_PROPERTY(QString OverlayIconName READ overlayIconName CONSTANT)
    Q_PROPERTY(QString AttentionIconName READ attentionIconName CONSTANT)
    Q_PROPERTY(bool ItemIsMenu READ itemIsMenu CONSTANT)
    Q_PROPERTY(QDBusObjectPath Menu READ menu CONSTANT)
    Q_PROPERTY(SniToolTip ToolTip READ toolTip CONSTANT)

public:
    explicit StatusNotifierItemAdaptor(SystemTrayController *controller)
        : QDBusAbstractAdaptor(controller)
        , m_controller(controller)
        , m_pixmaps(buildAppIconPixmaps())
    {
        connect(m_controller, &SystemTrayController::stateChanged, this, &StatusNotifierItemAdaptor::NewToolTip);
    }

    QString category() const { return QStringLiteral("ApplicationStatus"); }
    QString id() const { return QStringLiteral("castersoundboard"); }
    QString title() const { return QStringLiteral("Caster Soundboard"); }
    QString status() const { return QStringLiteral("Active"); }
    uint windowId() const { return 0; }
    QString iconName() const { return m_pixmaps.isEmpty() ? QStringLiteral("audio-card") : QString(); }
    SniIconPixmapList iconPixmap() const { return m_pixmaps; }
    QString overlayIconName() const { return QString(); }
    QString attentionIconName() const { return QString(); }
    bool itemIsMenu() const { return false; }
    QDBusObjectPath menu() const { return QDBusObjectPath(QString::fromLatin1(kMenuPath)); }

    SniToolTip toolTip() const
    {
        QStringList parts;
        parts << (m_controller->isDuckingActive() ? tr("Ducking: ON") : tr("Ducking: OFF"));
        parts << (m_controller->isHotkeysMuted() ? tr("Hotkeys: Muted") : tr("Hotkeys: Active"));
        return SniToolTip{QString(), SniIconPixmapList(), QStringLiteral("Caster Soundboard"), parts.join(QStringLiteral(" · "))};
    }

public slots:
    Q_NOREPLY void Activate(int, int)
    {
        emit m_controller->activateRequested();
    }

    Q_NOREPLY void SecondaryActivate(int, int)
    {
        emit m_controller->toggleMuteHotkeysRequested();
    }

    Q_NOREPLY void ContextMenu(int, int)
    {
    }

    Q_NOREPLY void Scroll(int, const QString &)
    {
    }

signals:
    void NewTitle();
    void NewIcon();
    void NewToolTip();
    void NewStatus(const QString &status);

private:
    SystemTrayController *m_controller{nullptr};
    SniIconPixmapList m_pixmaps;
};

class DbusMenuAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")

    Q_PROPERTY(uint Version READ version CONSTANT)
    Q_PROPERTY(QString TextDirection READ textDirection CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
    Q_PROPERTY(QStringList IconThemePath READ iconThemePath CONSTANT)

public:
    explicit DbusMenuAdaptor(SystemTrayController *controller)
        : QDBusAbstractAdaptor(controller)
        , m_controller(controller)
    {
        connect(m_controller, &SystemTrayController::menuLayoutChanged, this, [this](uint rev) {
            emit LayoutUpdated(rev, 0);
        });
    }

    uint version() const { return 3; }
    QString textDirection() const { return QStringLiteral("ltr"); }
    QString status() const { return QStringLiteral("normal"); }
    QStringList iconThemePath() const { return {}; }

public slots:
    uint GetLayout(int parentId, int recursionDepth, const QStringList &propertyNames, DbusMenuLayoutItem &layout)
    {
        Q_UNUSED(propertyNames)
        layout = buildLayoutForId(parentId, recursionDepth);
        return m_controller->menuRevision();
    }

    DbusMenuPropertyEntryList GetGroupProperties(const QList<int> &ids, const QStringList &propertyNames)
    {
        Q_UNUSED(propertyNames)
        DbusMenuPropertyEntryList out;
        for (const int id : ids) {
            out.append(DbusMenuPropertyEntry{id, propertiesForId(id)});
        }
        return out;
    }

    QDBusVariant GetProperty(int id, const QString &name)
    {
        const QVariantMap props = propertiesForId(id);
        return QDBusVariant(props.value(name));
    }

    Q_NOREPLY void Event(int id, const QString &eventId, const QDBusVariant &data, uint timestamp)
    {
        Q_UNUSED(data)
        Q_UNUSED(timestamp)
        if (eventId == QStringLiteral("clicked")) {
            m_controller->handleMenuEvent(id);
        }
    }

    bool AboutToShow(int id)
    {
        Q_UNUSED(id)
        return true;
    }

signals:
    void LayoutUpdated(uint revision, int parentId);

private:
    QVariantMap propertiesForId(int id) const
    {
        QVariantMap p;
        switch (id) {
        case SystemTrayController::MenuRoot:
            p.insert(QStringLiteral("children-display"), QStringLiteral("submenu"));
            break;
        case SystemTrayController::MenuShowHide:
            p.insert(QStringLiteral("label"), m_controller->isWindowVisible()
                ? tr("Hide Window")
                : tr("Show Window"));
            p.insert(QStringLiteral("enabled"), true);
            p.insert(QStringLiteral("visible"), true);
            break;
        case SystemTrayController::MenuStopAll:
            p.insert(QStringLiteral("label"), tr("Stop All Sounds (Panic)"));
            p.insert(QStringLiteral("enabled"), true);
            p.insert(QStringLiteral("visible"), true);
            break;
        case SystemTrayController::MenuToggleDucking:
            p.insert(QStringLiteral("label"), tr("Audio Ducking"));
            p.insert(QStringLiteral("toggle-type"), QStringLiteral("checkmark"));
            p.insert(QStringLiteral("toggle-state"), m_controller->isDuckingActive() ? 1 : 0);
            p.insert(QStringLiteral("enabled"), true);
            p.insert(QStringLiteral("visible"), true);
            break;
        case SystemTrayController::MenuMuteHotkeys:
            p.insert(QStringLiteral("label"), tr("Mute Hotkeys"));
            p.insert(QStringLiteral("toggle-type"), QStringLiteral("checkmark"));
            p.insert(QStringLiteral("toggle-state"), m_controller->isHotkeysMuted() ? 1 : 0);
            p.insert(QStringLiteral("enabled"), true);
            p.insert(QStringLiteral("visible"), true);
            break;
        case SystemTrayController::MenuSeparator:
            p.insert(QStringLiteral("type"), QStringLiteral("separator"));
            p.insert(QStringLiteral("visible"), true);
            break;
        case SystemTrayController::MenuQuit:
            p.insert(QStringLiteral("label"), tr("Quit Caster Soundboard"));
            p.insert(QStringLiteral("enabled"), true);
            p.insert(QStringLiteral("visible"), true);
            break;
        default:
            break;
        }
        return p;
    }

    DbusMenuLayoutItem buildLayoutForId(int id, int recursionDepth) const
    {
        DbusMenuLayoutItem item;
        item.id = id;
        item.properties = propertiesForId(id);
        if (id == SystemTrayController::MenuRoot && (recursionDepth != 0)) {
            const QList<int> childIds = {
                SystemTrayController::MenuShowHide,
                SystemTrayController::MenuStopAll,
                SystemTrayController::MenuToggleDucking,
                SystemTrayController::MenuMuteHotkeys,
                SystemTrayController::MenuSeparator,
                SystemTrayController::MenuQuit
            };
            const int nextDepth = (recursionDepth > 0) ? (recursionDepth - 1) : -1;
            for (const int childId : childIds) {
                item.children.append(QDBusVariant(QVariant::fromValue(buildLayoutForId(childId, nextDepth))));
            }
        }
        return item;
    }

    SystemTrayController *m_controller{nullptr};
};
#endif // CASTER_HAS_QTDBUS

#ifdef Q_OS_WIN
namespace {

constexpr UINT kWinTrayCallbackMsg = WM_APP + 101;
constexpr UINT kWinTrayIconId = 1;
constexpr const wchar_t *kWinTrayWindowClass = L"CasterSoundboardTrayWnd";

QString formatWinTrayTooltip(const SystemTrayController *controller)
{
    if (!controller) {
        return QStringLiteral("Caster Soundboard");
    }
    const QString ducking = controller->isDuckingActive()
        ? QStringLiteral("Ducking: ON")
        : QStringLiteral("Ducking: OFF");
    const QString hotkeys = controller->isHotkeysMuted()
        ? QStringLiteral("Hotkeys: Muted")
        : QStringLiteral("Hotkeys: Active");
    return QStringLiteral("Caster Soundboard | %1 | %2").arg(ducking, hotkeys);
}

void fillWinNotifyData(NOTIFYICONDATAW &nid, HWND hwnd, HICON icon, const QString &tooltip)
{
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = hwnd;
    nid.uID = kWinTrayIconId;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = kWinTrayCallbackMsg;
    nid.hIcon = icon;
    const std::wstring wtip = tooltip.left(127).toStdWString();
    wcsncpy_s(nid.szTip, wtip.c_str(), _TRUNCATE);
}

LRESULT CALLBACK winTrayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    auto *controller = reinterpret_cast<SystemTrayController *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    if (controller) {
        static const UINT s_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
        if (msg == s_taskbarCreatedMsg && controller->trayEnabled() && controller->isAvailable()) {
            HANDLE loaded = LoadImageW(GetModuleHandleW(nullptr),
                                       L"IDI_ICON1",
                                       IMAGE_ICON,
                                       GetSystemMetrics(SM_CXSMICON),
                                       GetSystemMetrics(SM_CYSMICON),
                                       LR_DEFAULTCOLOR | LR_SHARED);
            HICON icon = loaded
                ? static_cast<HICON>(loaded)
                : LoadIconW(nullptr, IDI_APPLICATION);
            NOTIFYICONDATAW nid{};
            fillWinNotifyData(nid, hwnd, icon, formatWinTrayTooltip(controller));
            Shell_NotifyIconW(NIM_ADD, &nid);
            return 0;
        }

        if (msg == kWinTrayCallbackMsg) {
            switch (lParam) {
            case WM_LBUTTONUP:
            case WM_LBUTTONDBLCLK:
                QMetaObject::invokeMethod(controller, "activateRequested", Qt::QueuedConnection);
                return 0;
            case WM_MBUTTONUP:
                QMetaObject::invokeMethod(controller, "toggleMuteHotkeysRequested", Qt::QueuedConnection);
                return 0;
            case WM_RBUTTONUP:
            case WM_CONTEXTMENU: {
                HMENU menu = CreatePopupMenu();
                if (!menu) {
                    return 0;
                }
                const wchar_t *showHideLabel = controller->isWindowVisible()
                    ? L"Hide Window"
                    : L"Show Window";
                AppendMenuW(menu, MF_STRING, SystemTrayController::MenuShowHide, showHideLabel);
                AppendMenuW(menu, MF_STRING, SystemTrayController::MenuStopAll, L"Stop All Sounds (Panic)");
                AppendMenuW(menu,
                            MF_STRING | (controller->isDuckingActive() ? MF_CHECKED : MF_UNCHECKED),
                            SystemTrayController::MenuToggleDucking,
                            L"Audio Ducking");
                AppendMenuW(menu,
                            MF_STRING | (controller->isHotkeysMuted() ? MF_CHECKED : MF_UNCHECKED),
                            SystemTrayController::MenuMuteHotkeys,
                            L"Mute Hotkeys");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING, SystemTrayController::MenuQuit, L"Quit Caster Soundboard");

                POINT pt{};
                GetCursorPos(&pt);
                SetForegroundWindow(hwnd);
                const UINT cmd = TrackPopupMenu(menu,
                                                TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                                pt.x,
                                                pt.y,
                                                0,
                                                hwnd,
                                                nullptr);
                PostMessageW(hwnd, WM_NULL, 0, 0);
                DestroyMenu(menu);

                if (cmd > 0) {
                    controller->handleMenuEvent(static_cast<int>(cmd));
                }
                return 0;
            }
            default:
                break;
            }
        }
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool ensureWinTrayWindowClassRegistered()
{
    static bool s_registered = false;
    if (s_registered) {
        return true;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = &winTrayWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kWinTrayWindowClass;

    if (RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        s_registered = true;
        return true;
    }
    return false;
}

} // namespace
#endif // Q_OS_WIN

SystemTrayController::SystemTrayController(QObject *parent)
    : QObject(parent)
{
    loadSettings();
}

SystemTrayController::~SystemTrayController()
{
    shutdown();
}

void SystemTrayController::loadSettings()
{
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("Desktop"));
    m_trayEnabled = s.value(QStringLiteral("trayEnabled"), true).toBool();
    m_closeToTray = s.value(QStringLiteral("closeToTray"), false).toBool();
}

void SystemTrayController::saveSettings() const
{
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("Desktop"));
    s.setValue(QStringLiteral("trayEnabled"), m_trayEnabled);
    s.setValue(QStringLiteral("closeToTray"), m_closeToTray);
    s.sync();
}

void SystemTrayController::setTrayEnabled(bool enabled)
{
    if (m_trayEnabled == enabled) {
        return;
    }
    m_trayEnabled = enabled;
    saveSettings();
    emit settingsChanged();

    if (m_initialized && !m_headless) {
        if (m_trayEnabled) {
            registerTray();
        } else {
            unregisterTray();
        }
    }
}

void SystemTrayController::setCloseToTray(bool closeToTray)
{
    if (m_closeToTray == closeToTray) {
        return;
    }
    m_closeToTray = closeToTray;
    saveSettings();
    emit settingsChanged();
}

void SystemTrayController::setIsWindowVisible(bool visible)
{
    if (m_isWindowVisible == visible) {
        return;
    }
    m_isWindowVisible = visible;
    emit stateChanged();
    bumpMenuRevision();
#ifdef Q_OS_WIN
    updateWin32Tooltip();
#endif
}

void SystemTrayController::setIsDuckingActive(bool active)
{
    if (m_isDuckingActive == active) {
        return;
    }
    m_isDuckingActive = active;
    emit stateChanged();
    bumpMenuRevision();
#ifdef Q_OS_WIN
    updateWin32Tooltip();
#endif
}

void SystemTrayController::setIsHotkeysMuted(bool muted)
{
    if (m_isHotkeysMuted == muted) {
        return;
    }
    m_isHotkeysMuted = muted;
    emit stateChanged();
    bumpMenuRevision();
#ifdef Q_OS_WIN
    updateWin32Tooltip();
#endif
}

void SystemTrayController::bumpMenuRevision()
{
    ++m_menuRevision;
    emit menuLayoutChanged(m_menuRevision);
}

bool SystemTrayController::shouldMinimizeToTray() const
{
    return m_trayEnabled && m_closeToTray && m_isAvailable;
}

void SystemTrayController::setAvailableForTesting(bool available)
{
    if (m_isAvailable == available) {
        return;
    }
    m_isAvailable = available;
    emit availabilityChanged();
}

void SystemTrayController::handleMenuEvent(int itemId)
{
    switch (itemId) {
    case MenuShowHide:
        emit activateRequested();
        break;
    case MenuStopAll:
        emit stopAllRequested();
        break;
    case MenuToggleDucking:
        emit toggleDuckingRequested();
        break;
    case MenuMuteHotkeys:
        emit toggleMuteHotkeysRequested();
        break;
    case MenuQuit:
        emit quitRequested();
        break;
    default:
        break;
    }
}

QByteArray SystemTrayController::imageToArgb32BigEndian(const QImage &image)
{
    if (image.isNull()) {
        return {};
    }
    const QImage argb = (image.format() == QImage::Format_ARGB32)
        ? image
        : image.convertToFormat(QImage::Format_ARGB32);

    QByteArray out;
    out.resize(argb.width() * argb.height() * 4);
    char *dst = out.data();
    int offset = 0;

    for (int y = 0; y < argb.height(); ++y) {
        const auto *row = reinterpret_cast<const quint32 *>(argb.constScanLine(y));
        for (int x = 0; x < argb.width(); ++x) {
            const quint32 px = row[x];
            dst[offset++] = static_cast<char>((px >> 24) & 0xFF);
            dst[offset++] = static_cast<char>((px >> 16) & 0xFF);
            dst[offset++] = static_cast<char>((px >> 8) & 0xFF);
            dst[offset++] = static_cast<char>(px & 0xFF);
        }
    }
    return out;
}

void SystemTrayController::initialize(bool headless)
{
    if (m_initialized) {
        return;
    }
    m_initialized = true;
    m_headless = headless || QGuiApplication::platformName() == QStringLiteral("offscreen");
    if (m_headless) {
        return;
    }

#ifdef CASTER_HAS_QTDBUS
    registerSniDbusTypes();
    if (m_trayEnabled) {
        registerTray();
    }
#elif defined(Q_OS_WIN)
    if (m_trayEnabled) {
        registerTray();
    }
#endif
}

void SystemTrayController::shutdown()
{
#ifdef CASTER_HAS_QTDBUS
    unregisterTray();
#elif defined(Q_OS_WIN)
    unregisterTray();
#endif
}

void SystemTrayController::registerTray()
{
#ifdef CASTER_HAS_QTDBUS
    if (m_headless || !m_trayEnabled) {
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }

    if (!m_sniAdaptor) {
        m_sniAdaptor = new StatusNotifierItemAdaptor(this);
    }
    if (!m_menuAdaptor) {
        m_menuAdaptor = new DbusMenuAdaptor(this);
    }

    if (!m_objectsRegistered) {
        const bool sniOk = bus.registerObject(QString::fromLatin1(kSniPath), this);
        const bool menuOk = bus.registerObject(QString::fromLatin1(kMenuPath), this);
        if (!sniOk || !menuOk) {
            qWarning() << "[SystemTray] Failed to register SNI/Menu D-Bus objects";
            return;
        }
        m_objectsRegistered = true;
    }

    if (m_serviceName.isEmpty()) {
        m_serviceName = QStringLiteral("io.github.covarianttensor.CasterSoundboard.Tray-%1")
                            .arg(QCoreApplication::applicationPid());
        if (!bus.registerService(m_serviceName)) {
            qWarning() << "[SystemTray] Failed to register D-Bus service" << m_serviceName;
            m_serviceName.clear();
            return;
        }
    }

    if (!m_watcher) {
        m_watcher = new QDBusServiceWatcher(
            QString::fromLatin1(kWatcherService),
            bus,
            QDBusServiceWatcher::WatchForOwnerChange,
            this);
        connect(m_watcher, &QDBusServiceWatcher::serviceRegistered, this, [this](const QString &) {
            if (m_trayEnabled && !m_headless) {
                registerTray();
            }
        });
        connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &) {
            if (m_isAvailable) {
                m_isAvailable = false;
                emit availabilityChanged();
            }
        });
    }

    bool watcherAvailable = false;
    if (QDBusConnectionInterface *iface = bus.interface()) {
        watcherAvailable = iface->isServiceRegistered(QString::fromLatin1(kWatcherService));
    }
    if (!watcherAvailable) {
        if (m_isAvailable) {
            m_isAvailable = false;
            emit availabilityChanged();
        }
        return;
    }

    QDBusInterface watcher(
        QString::fromLatin1(kWatcherService),
        QString::fromLatin1(kWatcherPath),
        QString::fromLatin1(kWatcherIface),
        bus);
    QDBusReply<void> reply = watcher.call(QStringLiteral("RegisterStatusNotifierItem"), m_serviceName);
    const bool ok = reply.isValid();
    if (!ok) {
        qWarning() << "[SystemTray] StatusNotifierWatcher rejected item:" << reply.error().message();
    }
    if (m_isAvailable != ok) {
        m_isAvailable = ok;
        emit availabilityChanged();
    }
#elif defined(Q_OS_WIN)
    if (m_headless || !m_trayEnabled) {
        return;
    }
    if (!ensureWinTrayWindowClassRegistered()) {
        qWarning() << "[SystemTray] Failed to register Win32 tray window class (err=" << GetLastError() << ")";
        return;
    }
    if (m_taskbarCreatedMsg == 0) {
        m_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    }
    if (!m_winHwnd) {
        // Use a hidden top-level window (nullptr parent, NOT HWND_MESSAGE) so we receive TaskbarCreated.
        HWND hwnd = CreateWindowExW(
            0,
            kWinTrayWindowClass,
            L"CasterSoundboardTray",
            WS_OVERLAPPED,
            0, 0, 0, 0,
            nullptr,
            nullptr,
            GetModuleHandleW(nullptr),
            this);
        if (!hwnd) {
            qWarning() << "[SystemTray] Failed to create Win32 tray helper window (err=" << GetLastError() << ")";
            return;
        }
        m_winHwnd = hwnd;
    }
    if (!m_winIcon) {
        HANDLE loaded = LoadImageW(GetModuleHandleW(nullptr),
                                   L"IDI_ICON1",
                                   IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON),
                                   GetSystemMetrics(SM_CYSMICON),
                                   LR_DEFAULTCOLOR);
        if (loaded) {
            m_winIcon = loaded;
        } else {
            m_winIcon = LoadIconW(nullptr, IDI_APPLICATION);
        }
    }
    if (!m_winIconAdded) {
        NOTIFYICONDATAW nid{};
        fillWinNotifyData(nid,
                          static_cast<HWND>(m_winHwnd),
                          static_cast<HICON>(m_winIcon),
                          formatWinTrayTooltip(this));
        const BOOL ok = Shell_NotifyIconW(NIM_ADD, &nid);
        if (!ok) {
            qWarning() << "[SystemTray] Shell_NotifyIconW(NIM_ADD) failed (err=" << GetLastError() << ")";
        }
        m_winIconAdded = (ok != FALSE);
        if (m_isAvailable != m_winIconAdded) {
            m_isAvailable = m_winIconAdded;
            emit availabilityChanged();
        }
    }
#endif
}

#ifdef Q_OS_WIN
void SystemTrayController::updateWin32Tooltip()
{
    if (!m_winIconAdded || !m_winHwnd) {
        return;
    }
    NOTIFYICONDATAW nid{};
    fillWinNotifyData(nid,
                      static_cast<HWND>(m_winHwnd),
                      static_cast<HICON>(m_winIcon),
                      formatWinTrayTooltip(this));
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}
#endif

void SystemTrayController::unregisterTray()
{
#ifdef CASTER_HAS_QTDBUS
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        if (m_objectsRegistered) {
            bus.unregisterObject(QString::fromLatin1(kSniPath));
            bus.unregisterObject(QString::fromLatin1(kMenuPath));
            m_objectsRegistered = false;
        }
        if (!m_serviceName.isEmpty()) {
            bus.unregisterService(m_serviceName);
            m_serviceName.clear();
        }
    }
    if (m_isAvailable) {
        m_isAvailable = false;
        emit availabilityChanged();
    }
#elif defined(Q_OS_WIN)
    if (m_winIconAdded && m_winHwnd) {
        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(NOTIFYICONDATAW);
        nid.hWnd = static_cast<HWND>(m_winHwnd);
        nid.uID = kWinTrayIconId;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        m_winIconAdded = false;
    }
    if (m_winIcon) {
        DestroyIcon(static_cast<HICON>(m_winIcon));
        m_winIcon = nullptr;
    }
    if (m_winHwnd) {
        DestroyWindow(static_cast<HWND>(m_winHwnd));
        m_winHwnd = nullptr;
    }
    if (m_isAvailable) {
        m_isAvailable = false;
        emit availabilityChanged();
    }
#endif
}

#ifdef CASTER_HAS_QTDBUS
#include "SystemTrayController.moc"
#endif
