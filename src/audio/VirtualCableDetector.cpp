#include "VirtualCableDetector.h"

#include <QRegularExpression>

namespace Audio {
namespace {

struct CableSignature
{
    QString family;
    QString key; // normalized pairing key (e.g. "cable-a", "voicemeeter-vaio3", "vac-line-1")
};

// Classifies a playback (output) endpoint label.
CableSignature classifyOutput(const QString &label)
{
    const QString lower = label.toLower().trimmed();
    if (lower.isEmpty()) {
        return {};
    }

    // VB-Cable A/B/C/D variants (check before generic "cable input")
    static const QRegularExpression vbVariantRe(QStringLiteral(R"(\bcable[- ]([a-d])\s+input\b)"));
    if (const auto m = vbVariantRe.match(lower); m.hasMatch()) {
        return {QStringLiteral("VB-Cable"), QStringLiteral("vb-cable-%1").arg(m.captured(1))};
    }

    // Standard VB-Cable playback side
    if (lower.contains(QStringLiteral("cable input")) ||
        (lower.contains(QStringLiteral("vb-audio virtual cable")) && lower.contains(QStringLiteral("input")))) {
        return {QStringLiteral("VB-Cable"), QStringLiteral("vb-cable")};
    }
    if (lower.contains(QStringLiteral("vb-audio virtual cable")) &&
        !lower.contains(QStringLiteral("output"))) {
        return {QStringLiteral("VB-Cable"), QStringLiteral("vb-cable")};
    }

    // VoiceMeeter virtual inputs (check specific variants before base "voicemeeter input")
    if (lower.contains(QStringLiteral("voicemeeter vaio3 input"))) {
        return {QStringLiteral("VoiceMeeter"), QStringLiteral("vm-vaio3")};
    }
    if (lower.contains(QStringLiteral("voicemeeter aux input"))) {
        return {QStringLiteral("VoiceMeeter"), QStringLiteral("vm-aux")};
    }
    if (lower.contains(QStringLiteral("voicemeeter input"))) {
        return {QStringLiteral("VoiceMeeter"), QStringLiteral("vm-main")};
    }

    // Virtual Audio Cable (Eugene Muzychenko VAC) — Line N
    static const QRegularExpression vacLineRe(QStringLiteral(R"(\bline\s+(\d+)\b.*virtual audio cable)"));
    if (const auto m = vacLineRe.match(lower); m.hasMatch()) {
        return {QStringLiteral("Virtual Audio Cable"), QStringLiteral("vac-line-%1").arg(m.captured(1))};
    }
    if (lower.contains(QStringLiteral("virtual audio cable")) &&
        !lower.contains(QStringLiteral("vb-audio"))) {
        return {QStringLiteral("Virtual Audio Cable"), QStringLiteral("vac-default")};
    }

    return {};
}

// Classifies a recording (input) endpoint label.
CableSignature classifyInput(const QString &label)
{
    const QString lower = label.toLower().trimmed();
    if (lower.isEmpty()) {
        return {};
    }

    // VB-Cable A/B/C/D variants
    static const QRegularExpression vbVariantRe(QStringLiteral(R"(\bcable[- ]([a-d])\s+output\b)"));
    if (const auto m = vbVariantRe.match(lower); m.hasMatch()) {
        return {QStringLiteral("VB-Cable"), QStringLiteral("vb-cable-%1").arg(m.captured(1))};
    }

    // Standard VB-Cable recording side
    if (lower.contains(QStringLiteral("cable output")) ||
        (lower.contains(QStringLiteral("vb-audio virtual cable")) && lower.contains(QStringLiteral("output")))) {
        return {QStringLiteral("VB-Cable"), QStringLiteral("vb-cable")};
    }
    if (lower.contains(QStringLiteral("vb-audio virtual cable")) &&
        !lower.contains(QStringLiteral("input"))) {
        return {QStringLiteral("VB-Cable"), QStringLiteral("vb-cable")};
    }

    // VoiceMeeter virtual outputs
    if (lower.contains(QStringLiteral("voicemeeter vaio3 output"))) {
        return {QStringLiteral("VoiceMeeter"), QStringLiteral("vm-vaio3")};
    }
    if (lower.contains(QStringLiteral("voicemeeter aux output"))) {
        return {QStringLiteral("VoiceMeeter"), QStringLiteral("vm-aux")};
    }
    if (lower.contains(QStringLiteral("voicemeeter output"))) {
        return {QStringLiteral("VoiceMeeter"), QStringLiteral("vm-main")};
    }

    // Virtual Audio Cable — Line N
    static const QRegularExpression vacLineRe(QStringLiteral(R"(\bline\s+(\d+)\b.*virtual audio cable)"));
    if (const auto m = vacLineRe.match(lower); m.hasMatch()) {
        return {QStringLiteral("Virtual Audio Cable"), QStringLiteral("vac-line-%1").arg(m.captured(1))};
    }
    if (lower.contains(QStringLiteral("virtual audio cable")) &&
        !lower.contains(QStringLiteral("vb-audio"))) {
        return {QStringLiteral("Virtual Audio Cable"), QStringLiteral("vac-default")};
    }

    return {};
}

} // namespace

bool VirtualCableDetector::isVirtualCableOutputLabel(const QString &label)
{
    return !classifyOutput(label).key.isEmpty();
}

bool VirtualCableDetector::isVirtualCableInputLabel(const QString &label)
{
    return !classifyInput(label).key.isEmpty();
}

QVector<VirtualCablePair> VirtualCableDetector::detectPairs(const QVector<Endpoint> &endpoints)
{
    QVector<VirtualCablePair> pairs;

    for (const auto &outEp : endpoints) {
        if (outEp.input || !outEp.available) {
            continue;
        }
        const QString outLabel = outEp.label.isEmpty() ? outEp.id : outEp.label;
        const CableSignature outSig = classifyOutput(outLabel);
        if (outSig.key.isEmpty()) {
            continue;
        }

        // Find matching recording endpoint for this cable key
        QString matchedInId;
        QString matchedInLabel;
        for (const auto &inEp : endpoints) {
            if (!inEp.input || !inEp.available) {
                continue;
            }
            const QString inLabel = inEp.label.isEmpty() ? inEp.id : inEp.label;
            const CableSignature inSig = classifyInput(inLabel);
            if (inSig.key == outSig.key) {
                matchedInId = inEp.id;
                matchedInLabel = inLabel;
                break;
            }
        }

        VirtualCablePair pair;
        pair.outputId = outEp.id;
        pair.outputLabel = outLabel;
        pair.inputId = matchedInId;
        pair.inputLabel = matchedInLabel;
        pair.driverFamily = outSig.family;
        pairs.append(pair);
    }

    return pairs;
}

bool VirtualCableDetector::isFeedbackPair(const QString &micLabel, const QString &targetOutputLabel)
{
    const CableSignature outSig = classifyOutput(targetOutputLabel);
    if (outSig.key.isEmpty()) {
        return false;
    }
    const CableSignature inSig = classifyInput(micLabel);
    return !inSig.key.isEmpty() && inSig.key == outSig.key;
}

} // namespace Audio
