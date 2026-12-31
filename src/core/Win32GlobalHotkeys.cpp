#include "Win32GlobalHotkeys.h"
#include "HotkeyManager.h"
#include "UInputChannel.h"

#include <QDebug>
#include <QKeyCombination>
#include <QMetaObject>
#include <QSettings>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

#ifdef Q_OS_WIN
Win32GlobalHotkeys *g_activeWin32Hotkeys = nullptr;

bool isModifierVk(DWORD vk)
{
    switch (vk) {
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT:
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL:
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU:
    case VK_LWIN:
    case VK_RWIN:
        return true;
    default:
        return false;
    }
}

quint32 currentWin32ModMask()
{
    quint32 mask = 0;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) mask |= Win32GlobalHotkeys::kModCtrl;
    if (GetAsyncKeyState(VK_MENU) & 0x8000)    mask |= Win32GlobalHotkeys::kModAlt;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000)   mask |= Win32GlobalHotkeys::kModShift;
    if ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000)) {
        mask |= Win32GlobalHotkeys::kModMeta;
    }
    return mask;
}
#endif

} // namespace

#ifdef Q_OS_WIN
class Win32GlobalHotkeysHookHelper
{
public:
    static LRESULT CALLBACK lowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
    {
        if (nCode == HC_ACTION && g_activeWin32Hotkeys) {
            auto *kb = reinterpret_cast<KBDLLHOOKSTRUCT *>(lParam);
            Win32GlobalHotkeys *self = g_activeWin32Hotkeys;
            const quint32 vk = static_cast<quint32>(kb->vkCode);

            if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                self->m_heldVks.remove(vk);
            } else if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                // Ignore synthetic keystrokes emitted by Caster's own SendInput PTT channel
                if (kb->dwExtraInfo == static_cast<ULONG_PTR>(UInputChannel::kSyntheticInputExtraInfo)) {
                    return CallNextHookEx(nullptr, nCode, wParam, lParam);
                }

                if (isModifierVk(kb->vkCode)) {
                    return CallNextHookEx(nullptr, nCode, wParam, lParam);
                }

                // Ignore auto-repeat while key is already held
                if (self->m_heldVks.contains(vk)) {
                    return CallNextHookEx(nullptr, nCode, wParam, lParam);
                }
                self->m_heldVks.insert(vk);

                // Let Qt's focused in-app GlobalHotkeyFilter handle events when our own window is active
                DWORD fgPid = 0;
                const HWND fgHwnd = GetForegroundWindow();
                if (fgHwnd) {
                    GetWindowThreadProcessId(fgHwnd, &fgPid);
                    if (fgPid == GetCurrentProcessId()) {
                        return CallNextHookEx(nullptr, nCode, wParam, lParam);
                    }
                }

                const quint32 modMask = currentWin32ModMask();
                const quint64 combo = Win32GlobalHotkeys::packCombo(vk, modMask);
                if (self->m_watchedCombos.contains(combo)) {
                    const QKeySequence seq = Win32GlobalHotkeys::win32ComboToKeySequence(vk, modMask);
                    if (!seq.isEmpty()) {
                        QMetaObject::invokeMethod(self, [self, seq]() {
                            if (self->m_hotkeyManager) {
                                self->m_hotkeyManager->handleGlobalKeySequence(seq);
                            }
                        }, Qt::QueuedConnection);
                    }
                }
            }
        }
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }
};
#endif

Win32GlobalHotkeys::Win32GlobalHotkeys(QObject *parent)
    : QObject(parent)
{
    loadSettings();
    updateStatusText();
}

Win32GlobalHotkeys::~Win32GlobalHotkeys()
{
    shutdown();
}

bool Win32GlobalHotkeys::isSupported() const
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

void Win32GlobalHotkeys::setHotkeyManager(HotkeyManager *manager)
{
    if (m_hotkeyManager == manager) {
        return;
    }
    if (m_hotkeyManager) {
        disconnect(m_hotkeyManager, nullptr, this, nullptr);
    }
    m_hotkeyManager = manager;
    if (m_hotkeyManager) {
        connect(m_hotkeyManager, &HotkeyManager::keyMapChanged,
                this, &Win32GlobalHotkeys::rebuildWatchedCombos);
    }
    rebuildWatchedCombos();
}

void Win32GlobalHotkeys::loadSettings()
{
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("Desktop"));
    m_enabled = s.value(QStringLiteral("win32GlobalHotkeysEnabled"), true).toBool();
}

void Win32GlobalHotkeys::saveSettings() const
{
    QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("Desktop"));
    s.setValue(QStringLiteral("win32GlobalHotkeysEnabled"), m_enabled);
    s.sync();
}

void Win32GlobalHotkeys::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    saveSettings();
    emit enabledChanged();

    if (m_initialized && !m_headless) {
        if (m_enabled) {
            installHook();
        } else {
            uninstallHook();
        }
    }
    updateStatusText();
}

void Win32GlobalHotkeys::initialize(bool headless)
{
    if (m_initialized) {
        return;
    }
    m_initialized = true;
    m_headless = headless;
    rebuildWatchedCombos();

    if (!m_headless && m_enabled) {
        installHook();
    }
    updateStatusText();
}

void Win32GlobalHotkeys::shutdown()
{
    uninstallHook();
    m_initialized = false;
    updateStatusText();
}

void Win32GlobalHotkeys::installHook()
{
#ifdef Q_OS_WIN
    if (m_hookHandle) {
        return;
    }
    m_heldVks.clear();
    g_activeWin32Hotkeys = this;
    HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL,
                                   &Win32GlobalHotkeysHookHelper::lowLevelKeyboardProc,
                                   GetModuleHandleW(nullptr),
                                   0);
    if (!hook) {
        g_activeWin32Hotkeys = nullptr;
        qWarning() << "[Win32GlobalHotkeys] SetWindowsHookExW failed (err=" << GetLastError() << ")";
        m_isActive = false;
        return;
    }
    m_hookHandle = hook;
    m_isActive = true;
    qInfo() << "[Win32GlobalHotkeys] Low-level global hotkey hook active (" << m_watchedCombos.size() << "shortcut(s))";
#endif
}

void Win32GlobalHotkeys::uninstallHook()
{
#ifdef Q_OS_WIN
    if (m_hookHandle) {
        UnhookWindowsHookEx(static_cast<HHOOK>(m_hookHandle));
        m_hookHandle = nullptr;
    }
    if (g_activeWin32Hotkeys == this) {
        g_activeWin32Hotkeys = nullptr;
    }
    m_heldVks.clear();
#endif
    m_isActive = false;
}

void Win32GlobalHotkeys::rebuildWatchedCombos()
{
    QSet<quint64> updated;
    if (m_hotkeyManager) {
        const QList<QKeySequence> sequences = m_hotkeyManager->activeGlobalKeySequences();
        for (const QKeySequence &seq : sequences) {
            const quint64 packed = keySequenceToWin32Combo(seq);
            if (packed != 0) {
                updated.insert(packed);
            }
        }
    }
    m_watchedCombos = updated;
    updateStatusText();
}

void Win32GlobalHotkeys::updateStatusText()
{
    QString next;
    if (!isSupported()) {
        next = QStringLiteral("Windows Only");
    } else if (m_headless) {
        next = QStringLiteral("Headless / Off");
    } else if (!m_enabled) {
        next = QStringLiteral("Disabled");
    } else if (m_isActive) {
        next = QStringLiteral("Active (%1 shortcut%2)")
                   .arg(m_watchedCombos.size())
                   .arg(m_watchedCombos.size() == 1 ? QString() : QStringLiteral("s"));
    } else {
        next = QStringLiteral("Inactive");
    }

    if (m_statusText != next) {
        m_statusText = next;
    }
    emit statusChanged();
}

int Win32GlobalHotkeys::vkToQtKey(quint32 vk)
{
    // A..Z
    if (vk >= 0x41 && vk <= 0x5A) {
        return Qt::Key_A + static_cast<int>(vk - 0x41);
    }
    // 0..9
    if (vk >= 0x30 && vk <= 0x39) {
        return Qt::Key_0 + static_cast<int>(vk - 0x30);
    }
    // F1..F24
    if (vk >= 0x70 && vk <= 0x87) {
        return Qt::Key_F1 + static_cast<int>(vk - 0x70);
    }
    // Numpad 0..9
    if (vk >= 0x60 && vk <= 0x69) {
        return Qt::Key_0 + static_cast<int>(vk - 0x60);
    }

    switch (vk) {
    case 0x20: return Qt::Key_Space;      // VK_SPACE
    case 0x0D: return Qt::Key_Return;     // VK_RETURN
    case 0x09: return Qt::Key_Tab;        // VK_TAB
    case 0x1B: return Qt::Key_Escape;     // VK_ESCAPE
    case 0x08: return Qt::Key_Backspace;  // VK_BACK
    case 0x2E: return Qt::Key_Delete;     // VK_DELETE
    case 0x2D: return Qt::Key_Insert;     // VK_INSERT
    case 0x24: return Qt::Key_Home;       // VK_HOME
    case 0x23: return Qt::Key_End;        // VK_END
    case 0x21: return Qt::Key_PageUp;     // VK_PRIOR
    case 0x22: return Qt::Key_PageDown;   // VK_NEXT
    case 0x25: return Qt::Key_Left;       // VK_LEFT
    case 0x26: return Qt::Key_Up;         // VK_UP
    case 0x27: return Qt::Key_Right;      // VK_RIGHT
    case 0x28: return Qt::Key_Down;       // VK_DOWN
    case 0x13: return Qt::Key_Pause;      // VK_PAUSE
    case 0x14: return Qt::Key_CapsLock;   // VK_CAPITAL
    case 0x90: return Qt::Key_NumLock;    // VK_NUMLOCK
    case 0x91: return Qt::Key_ScrollLock; // VK_SCROLL
    case 0x6A: return Qt::Key_Asterisk;   // VK_MULTIPLY
    case 0x6B: return Qt::Key_Plus;       // VK_ADD
    case 0x6D: return Qt::Key_Minus;      // VK_SUBTRACT
    case 0x6E: return Qt::Key_Period;     // VK_DECIMAL
    case 0x6F: return Qt::Key_Slash;      // VK_DIVIDE
    case 0xBA: return Qt::Key_Semicolon;  // VK_OEM_1
    case 0xBB: return Qt::Key_Equal;      // VK_OEM_PLUS
    case 0xBC: return Qt::Key_Comma;      // VK_OEM_COMMA
    case 0xBD: return Qt::Key_Minus;      // VK_OEM_MINUS
    case 0xBE: return Qt::Key_Period;     // VK_OEM_PERIOD
    case 0xBF: return Qt::Key_Slash;      // VK_OEM_2
    case 0xC0: return Qt::Key_QuoteLeft;  // VK_OEM_3
    case 0xDB: return Qt::Key_BracketLeft;  // VK_OEM_4
    case 0xDC: return Qt::Key_Backslash;    // VK_OEM_5
    case 0xDD: return Qt::Key_BracketRight; // VK_OEM_6
    case 0xDE: return Qt::Key_Apostrophe;   // VK_OEM_7
    case 0xAD: return Qt::Key_VolumeMute;   // VK_VOLUME_MUTE
    case 0xAE: return Qt::Key_VolumeDown;   // VK_VOLUME_DOWN
    case 0xAF: return Qt::Key_VolumeUp;     // VK_VOLUME_UP
    case 0xB0: return Qt::Key_MediaNext;    // VK_MEDIA_NEXT_TRACK
    case 0xB1: return Qt::Key_MediaPrevious;// VK_MEDIA_PREV_TRACK
    case 0xB2: return Qt::Key_MediaStop;    // VK_MEDIA_STOP
    case 0xB3: return Qt::Key_MediaTogglePlayPause; // VK_MEDIA_PLAY_PAUSE
    default:
        return 0;
    }
}

quint32 Win32GlobalHotkeys::qtKeyToVk(int qtKey)
{
    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) {
        return 0x41u + static_cast<quint32>(qtKey - Qt::Key_A);
    }
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9) {
        return 0x30u + static_cast<quint32>(qtKey - Qt::Key_0);
    }
    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F24) {
        return 0x70u + static_cast<quint32>(qtKey - Qt::Key_F1);
    }

    switch (qtKey) {
    case Qt::Key_Space:        return 0x20u;
    case Qt::Key_Return:
    case Qt::Key_Enter:        return 0x0Du;
    case Qt::Key_Tab:          return 0x09u;
    case Qt::Key_Escape:       return 0x1Bu;
    case Qt::Key_Backspace:    return 0x08u;
    case Qt::Key_Delete:       return 0x2Eu;
    case Qt::Key_Insert:       return 0x2Du;
    case Qt::Key_Home:         return 0x24u;
    case Qt::Key_End:          return 0x23u;
    case Qt::Key_PageUp:       return 0x21u;
    case Qt::Key_PageDown:     return 0x22u;
    case Qt::Key_Left:         return 0x25u;
    case Qt::Key_Up:           return 0x26u;
    case Qt::Key_Right:        return 0x27u;
    case Qt::Key_Down:         return 0x28u;
    case Qt::Key_Pause:        return 0x13u;
    case Qt::Key_CapsLock:     return 0x14u;
    case Qt::Key_NumLock:      return 0x90u;
    case Qt::Key_ScrollLock:   return 0x91u;
    case Qt::Key_Asterisk:     return 0x6Au;
    case Qt::Key_Plus:         return 0x6Bu;
    case Qt::Key_Semicolon:    return 0xBAu;
    case Qt::Key_Equal:        return 0xBBu;
    case Qt::Key_Comma:        return 0xBCu;
    case Qt::Key_Minus:        return 0xBDu;
    case Qt::Key_Period:       return 0xBEu;
    case Qt::Key_Slash:        return 0xBFu;
    case Qt::Key_QuoteLeft:
    case Qt::Key_AsciiTilde:   return 0xC0u;
    case Qt::Key_BracketLeft:  return 0xDBu;
    case Qt::Key_Backslash:    return 0xDCu;
    case Qt::Key_BracketRight: return 0xDDu;
    case Qt::Key_Apostrophe:   return 0xDEu;
    case Qt::Key_VolumeMute:   return 0xADu;
    case Qt::Key_VolumeDown:   return 0xAEu;
    case Qt::Key_VolumeUp:     return 0xAFu;
    case Qt::Key_MediaNext:    return 0xB0u;
    case Qt::Key_MediaPrevious:return 0xB1u;
    case Qt::Key_MediaStop:    return 0xB2u;
    case Qt::Key_MediaPlay:
    case Qt::Key_MediaPause:
    case Qt::Key_MediaTogglePlayPause: return 0xB3u;
    default:
        return 0u;
    }
}

quint64 Win32GlobalHotkeys::packCombo(quint32 vk, quint32 modMask)
{
    if (vk == 0) {
        return 0;
    }
    return (static_cast<quint64>(modMask) << 32) | static_cast<quint64>(vk);
}

quint64 Win32GlobalHotkeys::keySequenceToWin32Combo(const QKeySequence &seq)
{
    if (seq.isEmpty()) {
        return 0;
    }
    const QKeyCombination combo = seq[0];
    const quint32 vk = qtKeyToVk(static_cast<int>(combo.key()));
    if (vk == 0) {
        return 0;
    }
    const Qt::KeyboardModifiers mods = combo.keyboardModifiers();
    quint32 modMask = 0;
    if (mods.testFlag(Qt::ControlModifier)) modMask |= kModCtrl;
    if (mods.testFlag(Qt::AltModifier))     modMask |= kModAlt;
    if (mods.testFlag(Qt::ShiftModifier))   modMask |= kModShift;
    if (mods.testFlag(Qt::MetaModifier))    modMask |= kModMeta;
    return packCombo(vk, modMask);
}

QKeySequence Win32GlobalHotkeys::win32ComboToKeySequence(quint32 vk, quint32 modMask)
{
    const int qtKey = vkToQtKey(vk);
    if (qtKey == 0) {
        return QKeySequence();
    }
    Qt::KeyboardModifiers mods = Qt::NoModifier;
    if (modMask & kModCtrl)  mods |= Qt::ControlModifier;
    if (modMask & kModAlt)   mods |= Qt::AltModifier;
    if (modMask & kModShift) mods |= Qt::ShiftModifier;
    if (modMask & kModMeta)  mods |= Qt::MetaModifier;
    return QKeySequence(QKeyCombination(mods, static_cast<Qt::Key>(qtKey)));
}
