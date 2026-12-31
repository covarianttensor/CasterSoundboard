#ifndef VIDEODECODECONFIG_H
#define VIDEODECODECONFIG_H

#include <QString>
#include <QStringList>

/**
 * @brief Result of probing the host GPU / display adapter for hardware video decoding support.
 */
struct VideoDecodeProbeResult
{
    bool probed{false};
    bool hardwareSupported{false};
    bool isSoftwareAdapter{false};
    QString adapterName;
    QStringList supportedCodecs;
    QString reason;
};

/**
 * @brief Effective startup decision for Qt FFmpeg video decoding.
 */
struct VideoDecodeStartupState
{
    VideoDecodeProbeResult probe;
    bool userPreferenceEnabled{true};
    bool envOverridden{false};
    QString envOverrideValue;
    bool activeUsingHardware{false};
    QString activeModeTag;
    QString statusLabel;
    QString detailSummary;
};

/**
 * @brief Probes host hardware video decoding capability on startup and applies
 *        QT_FFMPEG_DECODING_HW_DEVICE_TYPES when software fallback is needed or requested.
 */
class VideoDecodeConfig
{
public:
    static constexpr const char *kSettingsKey = "video/hardwareDecodingEnabled";

    /**
     * @brief Probes the host machine for hardware video decode support.
     * On Windows, queries DXGI adapters and D3D11 video decoder profiles.
     * On non-Windows platforms, defers to Qt FFmpeg / system GPU drivers.
     */
    static VideoDecodeProbeResult probeHostHardwareDecode();

    /**
     * @brief Deterministically resolves the effective startup state from preference,
     *        probe result, and environment variable override.
     */
    static VideoDecodeStartupState resolveStartupState(bool userPreferenceEnabled,
                                                       const VideoDecodeProbeResult &probe,
                                                       bool envOverridden,
                                                       const QString &envOverrideValue);

    /**
     * @brief Runs startup probe, reads persisted preference, applies env var if needed,
     *        and caches the result for the lifetime of the process.
     */
    static VideoDecodeStartupState configureStartup();

    /**
     * @brief Returns the cached startup state populated by configureStartup().
     */
    static VideoDecodeStartupState startupState();
};

#endif // VIDEODECODECONFIG_H
