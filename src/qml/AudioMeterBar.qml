import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root

    height: 46
    implicitHeight: 46
    Layout.preferredHeight: 46
    Layout.fillWidth: true
    color: "#1E2023"

    readonly property bool routingActive: typeof audioRoutingController !== "undefined" && audioRoutingController.isRouting
    readonly property bool micActive: typeof audioMeterController !== "undefined" && audioMeterController.micMonitorActive
    readonly property bool voiceActive: typeof audioMeterController !== "undefined" && audioMeterController.voiceActive
    readonly property real micLevel: typeof audioMeterController !== "undefined" ? audioMeterController.micLevel : 0.0
    readonly property real micPeak: typeof audioMeterController !== "undefined" ? audioMeterController.micPeak : 0.0
    readonly property real micDb: typeof audioMeterController !== "undefined" ? audioMeterController.micDb : -60.0

    readonly property bool ducked: typeof projectController !== "undefined" && projectController.isDuckingActive
    readonly property bool sfxActive: typeof audioMeterController !== "undefined" && audioMeterController.sfxActive
    readonly property real sfxLevel: typeof audioMeterController !== "undefined" ? audioMeterController.sfxLevel : 0.0
    readonly property real sfxPeak: typeof audioMeterController !== "undefined" ? audioMeterController.sfxPeak : 0.0
    readonly property real sfxDb: typeof audioMeterController !== "undefined" ? audioMeterController.sfxDb : -60.0

    function formatDb(active, dbVal) {
        if (!active) return qsTr("OFF");
        if (dbVal <= -54.0) return "-∞ dB";
        return Math.round(dbVal) + " dB";
    }

    // 1px Top Border
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: "#33373B"
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 5
        anchors.bottomMargin: 3
        spacing: 12

        // --- Left Channel: Microphone / Voice Activity ---
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 8

            Rectangle {
                id: micPill
                Layout.preferredWidth: micPillRow.implicitWidth + 14
                Layout.preferredHeight: 24
                implicitWidth: Layout.preferredWidth
                implicitHeight: 24
                radius: 5
                color: micPillHover.hovered ? "#2F343B" : "#282C32"
                border.color: root.micActive
                    ? (root.voiceActive ? "#10B981" : "#3B82F6")
                    : (micPillHover.hovered ? "#6B7280" : "#454B54")
                border.width: 1
                Behavior on border.color { ColorAnimation { duration: 150 } }
                Behavior on color { ColorAnimation { duration: 120 } }

                HoverHandler {
                    id: micPillHover
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    cursorShape: Qt.PointingHandCursor
                    onTapped: {
                        if (typeof audioMeterController !== "undefined") {
                            audioMeterController.toggleMicMonitor();
                        }
                    }
                }

                ToolTip.visible: micPillHover.hovered
                ToolTip.delay: 400
                ToolTip.text: root.routingActive
                    ? qsTr("Microphone Voice Activity Monitor (Active while Virtual Audio Routing is enabled)")
                    : (root.micActive
                       ? qsTr("Click to pause microphone monitor")
                       : qsTr("Click to monitor physical microphone voice activity (auto-enabled during routing)"))

                RowLayout {
                    id: micPillRow
                    anchors.centerIn: parent
                    spacing: 6

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: !root.micActive ? "#555B64" : (root.voiceActive ? "#10B981" : "#3B82F6")
                        Behavior on color { ColorAnimation { duration: 120 } }
                    }

                    Text {
                        text: qsTr("MIC")
                        color: root.micActive ? "#E5E7EB" : "#9CA3AF"
                        font.bold: true
                        font.pointSize: 8.5
                    }
                }
            }

            // Quick Mic Passthrough Mute Pill (visible when virtual routing is active)
            Rectangle {
                id: meterMicMutePill
                visible: root.routingActive
                readonly property bool isMuted: typeof audioRoutingController !== "undefined" && audioRoutingController.micPassthroughMuted
                Layout.preferredWidth: meterMicMuteText.implicitWidth + 12
                Layout.preferredHeight: 24
                implicitWidth: Layout.preferredWidth
                implicitHeight: 24
                radius: 5
                color: isMuted
                    ? (meterMicMuteHover.hovered ? "#5C1E24" : "#3F171B")
                    : (meterMicMuteHover.hovered ? "#253147" : "#22262C")
                border.color: isMuted ? "#E74C3C" : (meterMicMuteHover.hovered ? "#3B82F6" : "#3E434D")
                border.width: 1

                HoverHandler {
                    id: meterMicMuteHover
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    cursorShape: Qt.PointingHandCursor
                    onTapped: {
                        if (typeof audioRoutingController !== "undefined") {
                            audioRoutingController.toggleMicPassthroughMuted();
                        }
                    }
                }

                ToolTip.visible: meterMicMuteHover.hovered
                ToolTip.delay: 350
                ToolTip.text: isMuted
                    ? qsTr("Microphone passthrough to Virtual Mic is muted (Click to unmute)")
                    : qsTr("Quick-mute physical microphone in the Virtual Mic mix")

                Text {
                    id: meterMicMuteText
                    anchors.centerIn: parent
                    text: meterMicMutePill.isMuted ? qsTr("🔇 MUTED") : qsTr("🎙")
                    color: meterMicMutePill.isMuted ? "#FCA5A5" : "#93C5FD"
                    font.pointSize: 8
                    font.bold: true
                }
            }

            LedAudioMeter {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                mode: "mic"
                segmentCount: 28
                barHeight: 15
                showScale: true
                level: root.micLevel
                peak: root.micPeak
                active: root.micActive
                inactiveText: typeof audioMeterController !== "undefined" && audioMeterController.micStatusText === "No Mic"
                    ? qsTr("No microphone detected")
                    : qsTr("Click MIC to monitor")
            }

            Text {
                Layout.preferredWidth: 46
                horizontalAlignment: Text.AlignRight
                verticalAlignment: Text.AlignVCenter
                text: root.formatDb(root.micActive, root.micDb)
                color: !root.micActive
                    ? "#6B7280"
                    : (root.micPeak > 0.88 ? "#E74C3C" : (root.voiceActive ? "#10B981" : "#9CA3AF"))
                font.family: "Monospace"
                font.pointSize: 8.5
                font.bold: root.voiceActive
            }
        }

        // Center Divider
        Rectangle {
            Layout.preferredWidth: 1
            Layout.fillHeight: true
            Layout.topMargin: 3
            Layout.bottomMargin: 3
            color: "#33373B"
        }

        // --- Right Channel: Soundboard Effects (SFX) Output ---
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 8

            Rectangle {
                id: sfxPill
                Layout.preferredWidth: sfxPillRow.implicitWidth + 14
                Layout.preferredHeight: 24
                implicitWidth: Layout.preferredWidth
                implicitHeight: 24
                radius: 5
                color: root.ducked ? "#2B2214" : "#282C32"
                border.color: root.ducked
                    ? "#F59E0B"
                    : (root.sfxActive ? "#8E2DE2" : "#454B54")
                border.width: 1
                Behavior on border.color { ColorAnimation { duration: 150 } }
                Behavior on color { ColorAnimation { duration: 150 } }

                HoverHandler {
                    id: sfxPillHover
                }

                ToolTip.visible: sfxPillHover.hovered
                ToolTip.delay: 400
                ToolTip.text: root.ducked
                    ? qsTr("Soundboard SFX Output Meter (Audio Ducking active)")
                    : qsTr("Soundboard SFX Output Level Meter")

                RowLayout {
                    id: sfxPillRow
                    anchors.centerIn: parent
                    spacing: 6

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: root.ducked
                            ? "#F59E0B"
                            : (root.sfxActive ? "#8E2DE2" : "#555B64")
                        Behavior on color { ColorAnimation { duration: 120 } }
                    }

                    Text {
                        text: root.ducked ? qsTr("SFX · DUCK") : qsTr("SFX")
                        color: root.ducked ? "#FCD34D" : "#E5E7EB"
                        font.bold: true
                        font.pointSize: 8.5
                    }
                }
            }

            LedAudioMeter {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                mode: "sfx"
                segmentCount: 28
                barHeight: 15
                showScale: true
                level: root.sfxLevel
                peak: root.sfxPeak
                active: true
                ducked: root.ducked
            }

            Text {
                Layout.preferredWidth: 46
                horizontalAlignment: Text.AlignRight
                verticalAlignment: Text.AlignVCenter
                text: root.formatDb(true, root.sfxDb)
                color: root.sfxPeak > 0.88
                    ? "#E74C3C"
                    : (root.ducked ? "#F59E0B" : (root.sfxActive ? "#D8B4FE" : "#9CA3AF"))
                font.family: "Monospace"
                font.pointSize: 8.5
                font.bold: root.sfxActive
            }
        }
    }
}
