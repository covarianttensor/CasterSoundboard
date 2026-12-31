#include "UInputChannel.h"

#include <QDebug>
#include <QFile>
#include <QTimer>
#include <QGuiApplication>
#include <cstring>
#include <cerrno>

#ifdef __linux__
#include <fcntl.h>
#include <unistd.h>
#include <linux/uinput.h>
#include <linux/input-event-codes.h>
#elif defined(Q_OS_WIN)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
static QMap<QString, int> s_nameToCode;
static QMap<int, QString> s_codeToName;
static bool s_mapsInitialized = false;
}

UInputChannel::UInputChannel(QObject *parent)
    : QObject(parent)
{
    initKeyMaps();
    openDevice();
}

UInputChannel::~UInputChannel()
{
    closeDevice();
}

void UInputChannel::initKeyMaps()
{
    if (s_mapsInitialized)
        return;

#ifdef __linux__
    auto addKey = [](const QString &name, int code) {
        s_nameToCode.insert(name, code);
        s_codeToName.insert(code, name);
    };

    addKey("KEY_ESC", KEY_ESC);
    addKey("KEY_1", KEY_1);
    addKey("KEY_2", KEY_2);
    addKey("KEY_3", KEY_3);
    addKey("KEY_4", KEY_4);
    addKey("KEY_5", KEY_5);
    addKey("KEY_6", KEY_6);
    addKey("KEY_7", KEY_7);
    addKey("KEY_8", KEY_8);
    addKey("KEY_9", KEY_9);
    addKey("KEY_0", KEY_0);
    addKey("KEY_MINUS", KEY_MINUS);
    addKey("KEY_EQUAL", KEY_EQUAL);
    addKey("KEY_BACKSPACE", KEY_BACKSPACE);
    addKey("KEY_TAB", KEY_TAB);
    addKey("KEY_Q", KEY_Q);
    addKey("KEY_W", KEY_W);
    addKey("KEY_E", KEY_E);
    addKey("KEY_R", KEY_R);
    addKey("KEY_T", KEY_T);
    addKey("KEY_Y", KEY_Y);
    addKey("KEY_U", KEY_U);
    addKey("KEY_I", KEY_I);
    addKey("KEY_O", KEY_O);
    addKey("KEY_P", KEY_P);
    addKey("KEY_LEFTBRACE", KEY_LEFTBRACE);
    addKey("KEY_RIGHTBRACE", KEY_RIGHTBRACE);
    addKey("KEY_ENTER", KEY_ENTER);
    addKey("KEY_LEFTCTRL", KEY_LEFTCTRL);
    addKey("KEY_A", KEY_A);
    addKey("KEY_S", KEY_S);
    addKey("KEY_D", KEY_D);
    addKey("KEY_F", KEY_F);
    addKey("KEY_G", KEY_G);
    addKey("KEY_H", KEY_H);
    addKey("KEY_J", KEY_J);
    addKey("KEY_K", KEY_K);
    addKey("KEY_L", KEY_L);
    addKey("KEY_SEMICOLON", KEY_SEMICOLON);
    addKey("KEY_APOSTROPHE", KEY_APOSTROPHE);
    addKey("KEY_GRAVE", KEY_GRAVE);
    addKey("KEY_LEFTSHIFT", KEY_LEFTSHIFT);
    addKey("KEY_BACKSLASH", KEY_BACKSLASH);
    addKey("KEY_Z", KEY_Z);
    addKey("KEY_X", KEY_X);
    addKey("KEY_C", KEY_C);
    addKey("KEY_V", KEY_V);
    addKey("KEY_B", KEY_B);
    addKey("KEY_N", KEY_N);
    addKey("KEY_M", KEY_M);
    addKey("KEY_COMMA", KEY_COMMA);
    addKey("KEY_DOT", KEY_DOT);
    addKey("KEY_SLASH", KEY_SLASH);
    addKey("KEY_RIGHTSHIFT", KEY_RIGHTSHIFT);
    addKey("KEY_LEFTALT", KEY_LEFTALT);
    addKey("KEY_SPACE", KEY_SPACE);
    addKey("KEY_CAPSLOCK", KEY_CAPSLOCK);

    addKey("KEY_F1", KEY_F1);
    addKey("KEY_F2", KEY_F2);
    addKey("KEY_F3", KEY_F3);
    addKey("KEY_F4", KEY_F4);
    addKey("KEY_F5", KEY_F5);
    addKey("KEY_F6", KEY_F6);
    addKey("KEY_F7", KEY_F7);
    addKey("KEY_F8", KEY_F8);
    addKey("KEY_F9", KEY_F9);
    addKey("KEY_F10", KEY_F10);
    addKey("KEY_F11", KEY_F11);
    addKey("KEY_F12", KEY_F12);

    addKey("KEY_RIGHTCTRL", KEY_RIGHTCTRL);
    addKey("KEY_RIGHTALT", KEY_RIGHTALT);
    addKey("KEY_HOME", KEY_HOME);
    addKey("KEY_UP", KEY_UP);
    addKey("KEY_PAGEUP", KEY_PAGEUP);
    addKey("KEY_LEFT", KEY_LEFT);
    addKey("KEY_RIGHT", KEY_RIGHT);
    addKey("KEY_END", KEY_END);
    addKey("KEY_DOWN", KEY_DOWN);
    addKey("KEY_PAGEDOWN", KEY_PAGEDOWN);
    addKey("KEY_INSERT", KEY_INSERT);
    addKey("KEY_DELETE", KEY_DELETE);
    addKey("KEY_MUTE", KEY_MUTE);
    addKey("KEY_NUMLOCK", KEY_NUMLOCK);
    addKey("KEY_SCROLLLOCK", KEY_SCROLLLOCK);
    addKey("KEY_PAUSE", KEY_PAUSE);
    addKey("KEY_LEFTMETA", KEY_LEFTMETA);
    addKey("KEY_RIGHTMETA", KEY_RIGHTMETA);

    addKey("KEY_KP0", KEY_KP0);
    addKey("KEY_KP1", KEY_KP1);
    addKey("KEY_KP2", KEY_KP2);
    addKey("KEY_KP3", KEY_KP3);
    addKey("KEY_KP4", KEY_KP4);
    addKey("KEY_KP5", KEY_KP5);
    addKey("KEY_KP6", KEY_KP6);
    addKey("KEY_KP7", KEY_KP7);
    addKey("KEY_KP8", KEY_KP8);
    addKey("KEY_KP9", KEY_KP9);
    addKey("KEY_KPDOT", KEY_KPDOT);
    addKey("KEY_KPENTER", KEY_KPENTER);
    addKey("KEY_KPPLUS", KEY_KPPLUS);
    addKey("KEY_KPMINUS", KEY_KPMINUS);
    addKey("KEY_KPASTERISK", KEY_KPASTERISK);
    addKey("KEY_KPSLASH", KEY_KPSLASH);
    addKey("KEY_KPEQUAL", KEY_KPEQUAL);

    addKey("KEY_F13", KEY_F13);
    addKey("KEY_F14", KEY_F14);
    addKey("KEY_F15", KEY_F15);
    addKey("KEY_F16", KEY_F16);
    addKey("KEY_F17", KEY_F17);
    addKey("KEY_F18", KEY_F18);
    addKey("KEY_F19", KEY_F19);
    addKey("KEY_F20", KEY_F20);
    addKey("KEY_F21", KEY_F21);
    addKey("KEY_F22", KEY_F22);
    addKey("KEY_F23", KEY_F23);
    addKey("KEY_F24", KEY_F24);
#elif defined(Q_OS_WIN)
    auto addKey = [](const QString &name, int vkCode) {
        s_nameToCode.insert(name, vkCode);
        if (!s_codeToName.contains(vkCode)) {
            s_codeToName.insert(vkCode, name);
        }
    };

    addKey("KEY_ESC", VK_ESCAPE);
    addKey("KEY_1", '1');
    addKey("KEY_2", '2');
    addKey("KEY_3", '3');
    addKey("KEY_4", '4');
    addKey("KEY_5", '5');
    addKey("KEY_6", '6');
    addKey("KEY_7", '7');
    addKey("KEY_8", '8');
    addKey("KEY_9", '9');
    addKey("KEY_0", '0');
    addKey("KEY_MINUS", VK_OEM_MINUS);
    addKey("KEY_EQUAL", VK_OEM_PLUS);
    addKey("KEY_BACKSPACE", VK_BACK);
    addKey("KEY_TAB", VK_TAB);
    addKey("KEY_Q", 'Q');
    addKey("KEY_W", 'W');
    addKey("KEY_E", 'E');
    addKey("KEY_R", 'R');
    addKey("KEY_T", 'T');
    addKey("KEY_Y", 'Y');
    addKey("KEY_U", 'U');
    addKey("KEY_I", 'I');
    addKey("KEY_O", 'O');
    addKey("KEY_P", 'P');
    addKey("KEY_LEFTBRACE", VK_OEM_4);
    addKey("KEY_RIGHTBRACE", VK_OEM_6);
    addKey("KEY_ENTER", VK_RETURN);
    addKey("KEY_LEFTCTRL", VK_LCONTROL);
    addKey("KEY_A", 'A');
    addKey("KEY_S", 'S');
    addKey("KEY_D", 'D');
    addKey("KEY_F", 'F');
    addKey("KEY_G", 'G');
    addKey("KEY_H", 'H');
    addKey("KEY_J", 'J');
    addKey("KEY_K", 'K');
    addKey("KEY_L", 'L');
    addKey("KEY_SEMICOLON", VK_OEM_1);
    addKey("KEY_APOSTROPHE", VK_OEM_7);
    addKey("KEY_GRAVE", VK_OEM_3);
    addKey("KEY_LEFTSHIFT", VK_LSHIFT);
    addKey("KEY_BACKSLASH", VK_OEM_5);
    addKey("KEY_Z", 'Z');
    addKey("KEY_X", 'X');
    addKey("KEY_C", 'C');
    addKey("KEY_V", 'V');
    addKey("KEY_B", 'B');
    addKey("KEY_N", 'N');
    addKey("KEY_M", 'M');
    addKey("KEY_COMMA", VK_OEM_COMMA);
    addKey("KEY_DOT", VK_OEM_PERIOD);
    addKey("KEY_SLASH", VK_OEM_2);
    addKey("KEY_RIGHTSHIFT", VK_RSHIFT);
    addKey("KEY_LEFTALT", VK_LMENU);
    addKey("KEY_SPACE", VK_SPACE);
    addKey("KEY_CAPSLOCK", VK_CAPITAL);

    addKey("KEY_F1", VK_F1);
    addKey("KEY_F2", VK_F2);
    addKey("KEY_F3", VK_F3);
    addKey("KEY_F4", VK_F4);
    addKey("KEY_F5", VK_F5);
    addKey("KEY_F6", VK_F6);
    addKey("KEY_F7", VK_F7);
    addKey("KEY_F8", VK_F8);
    addKey("KEY_F9", VK_F9);
    addKey("KEY_F10", VK_F10);
    addKey("KEY_F11", VK_F11);
    addKey("KEY_F12", VK_F12);

    addKey("KEY_RIGHTCTRL", VK_RCONTROL);
    addKey("KEY_RIGHTALT", VK_RMENU);
    addKey("KEY_HOME", VK_HOME);
    addKey("KEY_UP", VK_UP);
    addKey("KEY_PAGEUP", VK_PRIOR);
    addKey("KEY_LEFT", VK_LEFT);
    addKey("KEY_RIGHT", VK_RIGHT);
    addKey("KEY_END", VK_END);
    addKey("KEY_DOWN", VK_DOWN);
    addKey("KEY_PAGEDOWN", VK_NEXT);
    addKey("KEY_INSERT", VK_INSERT);
    addKey("KEY_DELETE", VK_DELETE);
    addKey("KEY_MUTE", VK_VOLUME_MUTE);
    addKey("KEY_NUMLOCK", VK_NUMLOCK);
    addKey("KEY_SCROLLLOCK", VK_SCROLL);
    addKey("KEY_PAUSE", VK_PAUSE);
    addKey("KEY_LEFTMETA", VK_LWIN);
    addKey("KEY_RIGHTMETA", VK_RWIN);

    addKey("KEY_KP0", VK_NUMPAD0);
    addKey("KEY_KP1", VK_NUMPAD1);
    addKey("KEY_KP2", VK_NUMPAD2);
    addKey("KEY_KP3", VK_NUMPAD3);
    addKey("KEY_KP4", VK_NUMPAD4);
    addKey("KEY_KP5", VK_NUMPAD5);
    addKey("KEY_KP6", VK_NUMPAD6);
    addKey("KEY_KP7", VK_NUMPAD7);
    addKey("KEY_KP8", VK_NUMPAD8);
    addKey("KEY_KP9", VK_NUMPAD9);
    addKey("KEY_KPDOT", VK_DECIMAL);
    addKey("KEY_KPENTER", VK_RETURN);
    addKey("KEY_KPPLUS", VK_ADD);
    addKey("KEY_KPMINUS", VK_SUBTRACT);
    addKey("KEY_KPASTERISK", VK_MULTIPLY);
    addKey("KEY_KPSLASH", VK_DIVIDE);

    addKey("KEY_F13", VK_F13);
    addKey("KEY_F14", VK_F14);
    addKey("KEY_F15", VK_F15);
    addKey("KEY_F16", VK_F16);
    addKey("KEY_F17", VK_F17);
    addKey("KEY_F18", VK_F18);
    addKey("KEY_F19", VK_F19);
    addKey("KEY_F20", VK_F20);
    addKey("KEY_F21", VK_F21);
    addKey("KEY_F22", VK_F22);
    addKey("KEY_F23", VK_F23);
    addKey("KEY_F24", VK_F24);
#endif

    s_mapsInitialized = true;
}

int UInputChannel::keyCodeFromName(const QString &name)
{
    initKeyMaps();
    return s_nameToCode.value(name, 0);
}

QString UInputChannel::nameFromKeyCode(int code)
{
    initKeyMaps();
    return s_codeToName.value(code, QString("KEY_%1").arg(code));
}

int UInputChannel::evdevCodeFromScanCode(quint32 nativeScanCode, ScanCodeConvention convention)
{
    if (nativeScanCode == 0)
        return 0;

    ScanCodeConvention effective = convention;
    if (effective == ScanCodeConvention::Auto) {
        if (qApp) {
            const QString platform = QGuiApplication::platformName().toLower();
            if (platform == "xcb" || platform.startsWith("wayland")) {
                effective = ScanCodeConvention::XkbOffset8;
            } else {
                effective = ScanCodeConvention::XkbOffset8;
            }
        } else {
            effective = ScanCodeConvention::XkbOffset8;
        }
    }

    if (effective == ScanCodeConvention::XkbOffset8) {
        if (nativeScanCode >= 8) {
            return static_cast<int>(nativeScanCode - 8);
        }
        return static_cast<int>(nativeScanCode);
    }

    return static_cast<int>(nativeScanCode);
}

QString UInputChannel::nameFromQtKey(int qtKey, quint32 nativeScanCode, ScanCodeConvention convention)
{
    initKeyMaps();

    if (nativeScanCode > 0) {
#ifdef Q_OS_WIN
        if (convention == ScanCodeConvention::Auto) {
            const UINT vkEx = MapVirtualKeyW(static_cast<UINT>(nativeScanCode), MAPVK_VSC_TO_VK_EX);
            if (vkEx > 0 && s_codeToName.contains(static_cast<int>(vkEx))) {
                // Only rely on scan code mapping directly for modifier/numpad disambiguation
                // and keys that map unambiguously to a known KEY_* entry.
                if (vkEx == VK_LSHIFT || vkEx == VK_RSHIFT ||
                    vkEx == VK_LCONTROL || vkEx == VK_RCONTROL ||
                    vkEx == VK_LMENU || vkEx == VK_RMENU ||
                    (vkEx >= VK_NUMPAD0 && vkEx <= VK_DIVIDE)) {
                    return s_codeToName.value(static_cast<int>(vkEx));
                }
            }
        } else {
            int evdevCode = evdevCodeFromScanCode(nativeScanCode, convention);
            if (s_codeToName.contains(evdevCode)) {
                return s_codeToName.value(evdevCode);
            }
        }
#else
        int evdevCode = evdevCodeFromScanCode(nativeScanCode, convention);
        if (s_codeToName.contains(evdevCode)) {
            return s_codeToName.value(evdevCode);
        }
#endif
    }

    switch (qtKey) {
    case Qt::Key_A: return "KEY_A";
    case Qt::Key_B: return "KEY_B";
    case Qt::Key_C: return "KEY_C";
    case Qt::Key_D: return "KEY_D";
    case Qt::Key_E: return "KEY_E";
    case Qt::Key_F: return "KEY_F";
    case Qt::Key_G: return "KEY_G";
    case Qt::Key_H: return "KEY_H";
    case Qt::Key_I: return "KEY_I";
    case Qt::Key_J: return "KEY_J";
    case Qt::Key_K: return "KEY_K";
    case Qt::Key_L: return "KEY_L";
    case Qt::Key_M: return "KEY_M";
    case Qt::Key_N: return "KEY_N";
    case Qt::Key_O: return "KEY_O";
    case Qt::Key_P: return "KEY_P";
    case Qt::Key_Q: return "KEY_Q";
    case Qt::Key_R: return "KEY_R";
    case Qt::Key_S: return "KEY_S";
    case Qt::Key_T: return "KEY_T";
    case Qt::Key_U: return "KEY_U";
    case Qt::Key_V: return "KEY_V";
    case Qt::Key_W: return "KEY_W";
    case Qt::Key_X: return "KEY_X";
    case Qt::Key_Y: return "KEY_Y";
    case Qt::Key_Z: return "KEY_Z";

    case Qt::Key_0: return "KEY_0";
    case Qt::Key_1: return "KEY_1";
    case Qt::Key_2: return "KEY_2";
    case Qt::Key_3: return "KEY_3";
    case Qt::Key_4: return "KEY_4";
    case Qt::Key_5: return "KEY_5";
    case Qt::Key_6: return "KEY_6";
    case Qt::Key_7: return "KEY_7";
    case Qt::Key_8: return "KEY_8";
    case Qt::Key_9: return "KEY_9";

    case Qt::Key_Space: return "KEY_SPACE";
    case Qt::Key_Period: return "KEY_DOT";
    case Qt::Key_Comma: return "KEY_COMMA";
    case Qt::Key_Slash: return "KEY_SLASH";
    case Qt::Key_Minus: return "KEY_MINUS";
    case Qt::Key_Equal: return "KEY_EQUAL";
    case Qt::Key_Semicolon: return "KEY_SEMICOLON";
    case Qt::Key_Apostrophe: return "KEY_APOSTROPHE";
    case Qt::Key_BracketLeft: return "KEY_LEFTBRACE";
    case Qt::Key_BracketRight: return "KEY_RIGHTBRACE";
    case Qt::Key_Backslash: return "KEY_BACKSLASH";
    case Qt::Key_QuoteLeft:
    case Qt::Key_AsciiTilde: return "KEY_GRAVE";
    case Qt::Key_Tab: return "KEY_TAB";
    case Qt::Key_Return:
    case Qt::Key_Enter: return "KEY_ENTER";
    case Qt::Key_Backspace: return "KEY_BACKSPACE";
    case Qt::Key_Escape: return "KEY_ESC";
    case Qt::Key_CapsLock: return "KEY_CAPSLOCK";

    case Qt::Key_Insert: return "KEY_INSERT";
    case Qt::Key_Delete: return "KEY_DELETE";
    case Qt::Key_Home: return "KEY_HOME";
    case Qt::Key_End: return "KEY_END";
    case Qt::Key_PageUp: return "KEY_PAGEUP";
    case Qt::Key_PageDown: return "KEY_PAGEDOWN";
    case Qt::Key_Left: return "KEY_LEFT";
    case Qt::Key_Right: return "KEY_RIGHT";
    case Qt::Key_Up: return "KEY_UP";
    case Qt::Key_Down: return "KEY_DOWN";
    case Qt::Key_VolumeMute: return "KEY_MUTE";

    case Qt::Key_F1: return "KEY_F1";
    case Qt::Key_F2: return "KEY_F2";
    case Qt::Key_F3: return "KEY_F3";
    case Qt::Key_F4: return "KEY_F4";
    case Qt::Key_F5: return "KEY_F5";
    case Qt::Key_F6: return "KEY_F6";
    case Qt::Key_F7: return "KEY_F7";
    case Qt::Key_F8: return "KEY_F8";
    case Qt::Key_F9: return "KEY_F9";
    case Qt::Key_F10: return "KEY_F10";
    case Qt::Key_F11: return "KEY_F11";
    case Qt::Key_F12: return "KEY_F12";
    case Qt::Key_F13: return "KEY_F13";
    case Qt::Key_F14: return "KEY_F14";
    case Qt::Key_F15: return "KEY_F15";
    case Qt::Key_F16: return "KEY_F16";
    case Qt::Key_F17: return "KEY_F17";
    case Qt::Key_F18: return "KEY_F18";
    case Qt::Key_F19: return "KEY_F19";
    case Qt::Key_F20: return "KEY_F20";
    case Qt::Key_F21: return "KEY_F21";
    case Qt::Key_F22: return "KEY_F22";
    case Qt::Key_F23: return "KEY_F23";
    case Qt::Key_F24: return "KEY_F24";

    case Qt::Key_Control: return "KEY_LEFTCTRL";
    case Qt::Key_Shift: return "KEY_LEFTSHIFT";
    case Qt::Key_Alt: return "KEY_LEFTALT";
    case Qt::Key_Meta: return "KEY_LEFTMETA";
    default:
        break;
    }

    return "KEY_V";
}

bool UInputChannel::openDevice()
{
#ifdef __linux__
    if (m_fd >= 0)
        return true;

    m_fd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (m_fd < 0) {
        m_isAvailable = false;
        if (errno == EACCES || errno == EPERM) {
            m_statusMessage = tr("/dev/uinput permission denied. Add user to 'input' group or check uaccess permissions.");
        } else if (errno == ENOENT) {
            m_statusMessage = tr("/dev/uinput device not found.");
        } else {
            m_statusMessage = tr("Cannot open /dev/uinput (%1)").arg(QString::fromLocal8Bit(strerror(errno)));
        }
        return false;
    }

    // Configure virtual keyboard capabilities
    if (::ioctl(m_fd, UI_SET_EVBIT, EV_KEY) < 0 ||
        ::ioctl(m_fd, UI_SET_EVBIT, EV_SYN) < 0 ||
        ::ioctl(m_fd, UI_SET_EVBIT, EV_REP) < 0) {
        m_statusMessage = tr("Failed to set uinput event bits.");
        closeDevice();
        return false;
    }

    // Enable standard keyboard keys 1..248
    for (int k = 1; k < 250; ++k) {
        ::ioctl(m_fd, UI_SET_KEYBIT, k);
    }

    struct uinput_setup usetup;
    std::memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_USB;
    usetup.id.vendor = 0x1A2B;
    usetup.id.product = 0x3C4D;
    std::strncpy(usetup.name, "Caster Soundboard Virtual Keyboard", UINPUT_MAX_NAME_SIZE - 1);

    if (::ioctl(m_fd, UI_DEV_SETUP, &usetup) < 0 ||
        ::ioctl(m_fd, UI_DEV_CREATE) < 0) {
        m_statusMessage = tr("Failed to create uinput device.");
        closeDevice();
        return false;
    }

    m_isAvailable = true;
    m_statusMessage = tr("Linux uinput virtual keyboard active.");
    return true;
#elif defined(Q_OS_WIN)
    m_isAvailable = true;
    m_statusMessage = tr("Windows SendInput virtual keyboard active.");
    return true;
#else
    m_isAvailable = false;
    m_statusMessage = tr("uinput is only supported on Linux.");
    return false;
#endif
}

void UInputChannel::closeDevice()
{
#ifdef __linux__
    if (m_fd >= 0) {
        ::ioctl(m_fd, UI_DEV_DESTROY);
        ::close(m_fd);
        m_fd = -1;
    }
#endif
    m_isAvailable = false;
}

void UInputChannel::emitRawEvent(int type, int code, int value)
{
#ifdef __linux__
    if (m_fd < 0 || code < 0)
        return;

    struct input_event ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.type = static_cast<__u16>(type);
    ev.code = static_cast<__u16>(code);
    ev.value = static_cast<__s32>(value);

    ssize_t n = ::write(m_fd, &ev, sizeof(ev));
    if (n < 0) {
        qWarning().noquote() << QString("[PTT] uinput write failed: %1").arg(strerror(errno));
    }
#else
    Q_UNUSED(type);
    Q_UNUSED(code);
    Q_UNUSED(value);
#endif
}

void UInputChannel::syncEvent()
{
#ifdef __linux__
    emitRawEvent(EV_SYN, SYN_REPORT, 0);
#endif
}

void UInputChannel::sendKeyDown(const QString &keyName)
{
#ifdef __linux__
    int code = keyCodeFromName(keyName);
    if (code > 0) {
        qInfo().noquote() << QString("[PTT] Virtual key DOWN: %1 (Linux code %2)").arg(keyName).arg(code);
        emitRawEvent(EV_KEY, code, 1);
        syncEvent();
    } else {
        qWarning().noquote() << QString("[PTT] Virtual key DOWN failed: unknown key '%1'").arg(keyName);
    }
#elif defined(Q_OS_WIN)
    const int vk = keyCodeFromName(keyName);
    if (vk <= 0) {
        qWarning().noquote() << QString("[PTT] Virtual key DOWN failed: unknown key '%1'").arg(keyName);
        return;
    }
    if (qEnvironmentVariableIsSet("CASTER_DISABLE_SYNTHETIC_INPUT") ||
        (QCoreApplication::instance() && QGuiApplication::platformName() == QLatin1String("offscreen"))) {
        qInfo().noquote() << QString("[PTT] Virtual key DOWN (suppressed): %1 (VK 0x%2)").arg(keyName).arg(vk, 0, 16);
        return;
    }
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = static_cast<WORD>(vk);
    input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
    input.ki.dwFlags = 0;
    if (vk == VK_RCONTROL || vk == VK_RMENU || vk == VK_INSERT || vk == VK_DELETE ||
        vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT ||
        vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN ||
        vk == VK_DIVIDE || vk == VK_LWIN || vk == VK_RWIN || vk == VK_NUMLOCK) {
        input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    }
    input.ki.dwExtraInfo = static_cast<ULONG_PTR>(kSyntheticInputExtraInfo);
    const UINT sent = SendInput(1, &input, sizeof(INPUT));
    if (sent == 1) {
        qInfo().noquote() << QString("[PTT] Virtual key DOWN: %1 (VK 0x%2)").arg(keyName).arg(vk, 0, 16);
    } else {
        qWarning().noquote() << QString("[PTT] SendInput DOWN failed for %1 (err=%2)").arg(keyName).arg(GetLastError());
    }
#else
    Q_UNUSED(keyName);
#endif
}

void UInputChannel::sendKeyUp(const QString &keyName)
{
#ifdef __linux__
    int code = keyCodeFromName(keyName);
    if (code > 0) {
        qInfo().noquote() << QString("[PTT] Virtual key UP: %1 (Linux code %2)").arg(keyName).arg(code);
        emitRawEvent(EV_KEY, code, 0);
        syncEvent();
    }
#elif defined(Q_OS_WIN)
    const int vk = keyCodeFromName(keyName);
    if (vk <= 0) {
        return;
    }
    if (qEnvironmentVariableIsSet("CASTER_DISABLE_SYNTHETIC_INPUT") ||
        (QCoreApplication::instance() && QGuiApplication::platformName() == QLatin1String("offscreen"))) {
        qInfo().noquote() << QString("[PTT] Virtual key UP (suppressed): %1 (VK 0x%2)").arg(keyName).arg(vk, 0, 16);
        return;
    }
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = static_cast<WORD>(vk);
    input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
    input.ki.dwFlags = KEYEVENTF_KEYUP;
    if (vk == VK_RCONTROL || vk == VK_RMENU || vk == VK_INSERT || vk == VK_DELETE ||
        vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT ||
        vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN ||
        vk == VK_DIVIDE || vk == VK_LWIN || vk == VK_RWIN || vk == VK_NUMLOCK) {
        input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    }
    input.ki.dwExtraInfo = static_cast<ULONG_PTR>(kSyntheticInputExtraInfo);
    const UINT sent = SendInput(1, &input, sizeof(INPUT));
    if (sent == 1) {
        qInfo().noquote() << QString("[PTT] Virtual key UP: %1 (VK 0x%2)").arg(keyName).arg(vk, 0, 16);
    } else {
        qWarning().noquote() << QString("[PTT] SendInput UP failed for %1 (err=%2)").arg(keyName).arg(GetLastError());
    }
#else
    Q_UNUSED(keyName);
#endif
}

void UInputChannel::sendKeyTap(const QString &keyName, int tapDurationMs)
{
    qInfo().noquote() << QString("[PTT] Virtual key TAP: %1 for %2 ms").arg(keyName).arg(tapDurationMs);
    sendKeyDown(keyName);
    QTimer::singleShot(tapDurationMs, this, [this, keyName]() {
        sendKeyUp(keyName);
    });
}
