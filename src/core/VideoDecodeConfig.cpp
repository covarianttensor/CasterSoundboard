#include "VideoDecodeConfig.h"

#include <QSettings>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dxgi.h>
#include <d3d11.h>
#include <cstring>
#endif

namespace {

VideoDecodeStartupState &cachedStartupState()
{
    static VideoDecodeStartupState s_state;
    return s_state;
}

#ifdef Q_OS_WIN
// Standard Microsoft D3D11 video decoder profile GUIDs defined locally to avoid dxguid.lib dependency.
static constexpr GUID kD3D11ProfileH264VldNoFgt =
    {0x1b81be68, 0xa0c7, 0x11d3, {0xb9, 0x84, 0x00, 0xc0, 0x4f, 0x2e, 0x73, 0xc5}};
static constexpr GUID kD3D11ProfileHevcVldMain =
    {0x5b11d51b, 0x2f4c, 0x4452, {0xbc, 0xc3, 0x09, 0xf2, 0xa1, 0x16, 0x0c, 0xc0}};
static constexpr GUID kD3D11ProfileVp9VldProfile0 =
    {0x463707f8, 0xa1d0, 0x4585, {0x87, 0x6d, 0x83, 0xaa, 0x6d, 0x60, 0xb8, 0x9e}};
static constexpr GUID kD3D11ProfileAv1VldProfile0 =
    {0xb8be4ccb, 0xcf53, 0x46ba, {0x8d, 0x59, 0xd6, 0xb8, 0xa6, 0xda, 0x5d, 0x2a}};

bool guidEquals(const GUID &a, const GUID &b)
{
    return std::memcmp(&a, &b, sizeof(GUID)) == 0;
}

void addUniqueCodec(QStringList &codecs, const QString &name)
{
    if (!codecs.contains(name)) {
        codecs.append(name);
    }
}
#endif

QString formatAdapterPrefix(const QString &adapterName)
{
    const QString trimmed = adapterName.trimmed();
    return trimmed.isEmpty() ? QString() : (trimmed + QStringLiteral(" — "));
}

} // namespace

VideoDecodeProbeResult VideoDecodeConfig::probeHostHardwareDecode()
{
    VideoDecodeProbeResult result;
    result.probed = true;

#ifdef Q_OS_WIN
    IDXGIFactory1 *factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory))) || !factory) {
        result.hardwareSupported = false;
        result.isSoftwareAdapter = false;
        result.reason = QStringLiteral("Failed to initialize DXGI factory — using CPU decoding");
        return result;
    }

    bool sawHardwareAdapter = false;
    QString firstHardwareAdapterName;
    QString firstSoftwareAdapterName;

    IDXGIAdapter1 *adapter = nullptr;
    for (UINT adapterIndex = 0; factory->EnumAdapters1(adapterIndex, &adapter) != DXGI_ERROR_NOT_FOUND; ++adapterIndex) {
        if (!adapter) {
            continue;
        }

        DXGI_ADAPTER_DESC1 desc{};
        const HRESULT descHr = adapter->GetDesc1(&desc);
        const QString name = SUCCEEDED(descHr) ? QString::fromWCharArray(desc.Description).trimmed() : QString();
        const bool isSoftware = SUCCEEDED(descHr)
                                && (((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0)
                                    || desc.VendorId == 0x1414);

        if (isSoftware) {
            if (firstSoftwareAdapterName.isEmpty()) {
                firstSoftwareAdapterName = name.isEmpty() ? QStringLiteral("Microsoft Basic Render Driver") : name;
            }
            adapter->Release();
            adapter = nullptr;
            continue;
        }

        sawHardwareAdapter = true;
        if (firstHardwareAdapterName.isEmpty() && !name.isEmpty()) {
            firstHardwareAdapterName = name;
        }

        ID3D11Device *device = nullptr;
        D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
        const HRESULT devHr = D3D11CreateDevice(
            adapter,
            D3D_DRIVER_TYPE_UNKNOWN,
            nullptr,
            D3D11_CREATE_DEVICE_VIDEO_SUPPORT,
            nullptr,
            0,
            D3D11_SDK_VERSION,
            &device,
            &featureLevel,
            nullptr);

        if (SUCCEEDED(devHr) && device) {
            ID3D11VideoDevice *videoDevice = nullptr;
            if (SUCCEEDED(device->QueryInterface(__uuidof(ID3D11VideoDevice), reinterpret_cast<void **>(&videoDevice)))
                && videoDevice) {
                const UINT profileCount = videoDevice->GetVideoDecoderProfileCount();
                if (profileCount > 0) {
                    QStringList codecs;
                    for (UINT p = 0; p < profileCount; ++p) {
                        GUID profileGuid{};
                        if (SUCCEEDED(videoDevice->GetVideoDecoderProfile(p, &profileGuid))) {
                            if (guidEquals(profileGuid, kD3D11ProfileH264VldNoFgt)) {
                                addUniqueCodec(codecs, QStringLiteral("H.264"));
                            } else if (guidEquals(profileGuid, kD3D11ProfileHevcVldMain)) {
                                addUniqueCodec(codecs, QStringLiteral("HEVC"));
                            } else if (guidEquals(profileGuid, kD3D11ProfileVp9VldProfile0)) {
                                addUniqueCodec(codecs, QStringLiteral("VP9"));
                            } else if (guidEquals(profileGuid, kD3D11ProfileAv1VldProfile0)) {
                                addUniqueCodec(codecs, QStringLiteral("AV1"));
                            }
                        }
                    }

                    result.hardwareSupported = true;
                    result.isSoftwareAdapter = false;
                    result.adapterName = name;
                    result.supportedCodecs = codecs;
                    if (!codecs.isEmpty()) {
                        result.reason = QStringLiteral("D3D11 hardware video decoding available (%1)")
                                            .arg(codecs.join(QStringLiteral(", ")));
                    } else {
                        result.reason = QStringLiteral("D3D11 hardware video decoding available (%1 profile(s))")
                                            .arg(profileCount);
                    }

                    videoDevice->Release();
                    device->Release();
                    adapter->Release();
                    factory->Release();
                    return result;
                }
                videoDevice->Release();
            }
            device->Release();
        }

        adapter->Release();
        adapter = nullptr;
    }

    factory->Release();

    if (sawHardwareAdapter) {
        result.hardwareSupported = false;
        result.isSoftwareAdapter = false;
        result.adapterName = firstHardwareAdapterName;
        result.reason = QStringLiteral("GPU driver reported no D3D11 hardware video decoder profiles");
    } else {
        result.hardwareSupported = false;
        result.isSoftwareAdapter = true;
        result.adapterName = firstSoftwareAdapterName.isEmpty()
                                 ? QStringLiteral("Software / VM Adapter")
                                 : firstSoftwareAdapterName;
        result.reason = QStringLiteral("Software/VM display adapter detected — using CPU decoding");
    }
    return result;
#else
    result.hardwareSupported = true;
    result.isSoftwareAdapter = false;
    result.adapterName = QStringLiteral("System GPU (VA-API / NVDEC)");
    result.reason = QStringLiteral("Managed by Qt FFmpeg / system GPU drivers");
    return result;
#endif
}

VideoDecodeStartupState VideoDecodeConfig::resolveStartupState(bool userPreferenceEnabled,
                                                               const VideoDecodeProbeResult &probe,
                                                               bool envOverridden,
                                                               const QString &envOverrideValue)
{
    VideoDecodeStartupState state;
    state.probe = probe;
    state.userPreferenceEnabled = userPreferenceEnabled;
    state.envOverridden = envOverridden;
    state.envOverrideValue = envOverrideValue;

    const QString trimmedEnv = envOverrideValue.trimmed();
    const QString adapterPrefix = formatAdapterPrefix(probe.adapterName);

    if (envOverridden) {
        state.activeModeTag = QStringLiteral("env_override");
        state.statusLabel = QStringLiteral("Env Override");
        state.activeUsingHardware = !trimmedEnv.isEmpty()
                                    && trimmedEnv.compare(QStringLiteral("none"), Qt::CaseInsensitive) != 0;
        const QString displayVal = trimmedEnv.isEmpty() ? QStringLiteral("<empty>") : trimmedEnv;
        state.detailSummary = QStringLiteral("%1Overridden by QT_FFMPEG_DECODING_HW_DEVICE_TYPES=%2")
                                  .arg(adapterPrefix, displayVal);
        return state;
    }

    if (!userPreferenceEnabled) {
        state.activeModeTag = QStringLiteral("software_forced");
        state.statusLabel = QStringLiteral("Software (Forced)");
        state.activeUsingHardware = false;
        state.detailSummary = QStringLiteral("%1Hardware video decoding disabled in Preferences — using CPU decoding")
                                  .arg(adapterPrefix);
        return state;
    }

    if (!probe.hardwareSupported) {
        state.activeModeTag = QStringLiteral("software_fallback");
        state.statusLabel = QStringLiteral("Software Fallback");
        state.activeUsingHardware = false;
        state.detailSummary = adapterPrefix + probe.reason;
        return state;
    }

    state.activeModeTag = QStringLiteral("hardware");
    state.statusLabel = QStringLiteral("Hardware Active");
    state.activeUsingHardware = true;
    state.detailSummary = adapterPrefix + probe.reason;
    return state;
}

VideoDecodeStartupState VideoDecodeConfig::configureStartup()
{
    QSettings settings(QStringLiteral("CasterSoundboard"), QStringLiteral("CasterSoundboard"));
    const bool userPref = settings.value(QString::fromLatin1(kSettingsKey), true).toBool();
    const bool envOverridden = qEnvironmentVariableIsSet("QT_FFMPEG_DECODING_HW_DEVICE_TYPES");
    const QString envVal = envOverridden ? qEnvironmentVariable("QT_FFMPEG_DECODING_HW_DEVICE_TYPES") : QString();

    const VideoDecodeProbeResult probe = probeHostHardwareDecode();
    const VideoDecodeStartupState state = resolveStartupState(userPref, probe, envOverridden, envVal);

    if (!state.envOverridden && !state.activeUsingHardware) {
        qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", "none");
    }

    cachedStartupState() = state;
    return state;
}

VideoDecodeStartupState VideoDecodeConfig::startupState()
{
    return cachedStartupState();
}
