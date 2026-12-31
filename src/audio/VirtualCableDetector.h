#ifndef CASTER_VIRTUAL_CABLE_DETECTOR_H
#define CASTER_VIRTUAL_CABLE_DETECTOR_H

#include "AudioBackend.h"
#include <QString>
#include <QVector>

namespace Audio {

struct VirtualCablePair
{
    QString outputId;
    QString outputLabel;
    QString inputId;
    QString inputLabel;
    QString driverFamily; // e.g. "VB-Cable", "VoiceMeeter", "Virtual Audio Cable"
};

/**
 * @brief Detects virtual audio cable playback/recording pairs (VB-Cable, VoiceMeeter, VAC)
 *        and guards against routing a virtual cable's recording side back into its playback side.
 */
class VirtualCableDetector
{
public:
    static bool isVirtualCableOutputLabel(const QString &label);
    static bool isVirtualCableInputLabel(const QString &label);
    static QVector<VirtualCablePair> detectPairs(const QVector<Endpoint> &endpoints);
    static bool isFeedbackPair(const QString &micLabel, const QString &targetOutputLabel);
};

} // namespace Audio

#endif // CASTER_VIRTUAL_CABLE_DETECTOR_H
