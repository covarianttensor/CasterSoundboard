import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root

    readonly property int barStyle: typeof audioMeterController !== "undefined" ? audioMeterController.meterBarStyle : 0
    readonly property bool isCompactMixer: barStyle === 0

    height: isCompactMixer ? 68 : 46
    implicitHeight: height
    Layout.preferredHeight: height
    Layout.fillWidth: true
    color: "#1E2023"

    readonly property bool routingActive: typeof audioRoutingController !== "undefined" && audioRoutingController.isRouting
    readonly property bool monitorEnabled: typeof audioRoutingController !== "undefined" && audioRoutingController.monitorSoundboard

    readonly property bool micActive: typeof audioMeterController !== "undefined" && audioMeterController.micMonitorActive
    readonly property bool voiceActive: typeof audioMeterController !== "undefined" && audioMeterController.voiceActive
    readonly property real micLevel: typeof audioMeterController !== "undefined" ? audioMeterController.micLevel : 0.0
    readonly property real micPeak: typeof audioMeterController !== "undefined" ? audioMeterController.micPeak : 0.0
    readonly property real micDb: typeof audioMeterController !== "undefined" ? audioMeterController.micDb : -60.0
    readonly property bool micMuted: typeof audioRoutingController !== "undefined" && audioRoutingController.micPassthroughMuted
    readonly property real micMixVolume: typeof audioRoutingController !== "undefined" ? audioRoutingController.micMixVolume : 1.0

    readonly property bool ducked: typeof projectController !== "undefined" && projectController.isEffectiveDuckingActive
    readonly property bool autoDucked: typeof projectController !== "undefined" && projectController.isAutoDuckingActive && !projectController.isDuckingActive
    readonly property bool sfxActive: typeof audioMeterController !== "undefined" && audioMeterController.sfxActive
    readonly property real sfxLevel: typeof audioMeterController !== "undefined" ? audioMeterController.sfxLevel : 0.0
    readonly property real sfxPeak: typeof audioMeterController !== "undefined" ? audioMeterController.sfxPeak : 0.0
    readonly property real sfxDb: typeof audioMeterController !== "undefined" ? audioMeterController.sfxDb : -60.0
    readonly property bool sfxMuted: routingActive
        ? (typeof audioRoutingController !== "undefined" && audioRoutingController.sfxToMicMuted)
        : (typeof projectController !== "undefined" && projectController.isSfxMuted)
    readonly property real sfxVolume: routingActive
        ? (typeof audioRoutingController !== "undefined" ? audioRoutingController.sfxToMicVolume : 1.0)
        : (typeof projectController !== "undefined" ? projectController.masterVolume : 1.0)

    readonly property bool monitorActive: typeof audioMeterController !== "undefined" && audioMeterController.monitorActive
    readonly property real monitorLevel: typeof audioMeterController !== "undefined" ? audioMeterController.monitorLevel : 0.0
    readonly property real monitorPeak: typeof audioMeterController !== "undefined" ? audioMeterController.monitorPeak : 0.0
    readonly property real monitorDb: typeof audioMeterController !== "undefined" ? audioMeterController.monitorDb : -60.0
    readonly property bool monitorMuted: typeof audioRoutingController !== "undefined" && audioRoutingController.monitorMuted
    readonly property real monitorVolume: typeof audioRoutingController !== "undefined" ? audioRoutingController.monitorVolume : 1.0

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

    component MixerSlider : Slider {
        id: mSlider
        property color accentColor: "#8E2DE2"
        property bool mutedState: false

        implicitHeight: 16
        leftPadding: 2
        rightPadding: 2

        background: Rectangle {
            x: mSlider.leftPadding
            y: mSlider.topPadding + mSlider.availableHeight / 2 - height / 2
            width: mSlider.availableWidth
            height: 4
            radius: 2
            color: "#131518"
            border.color: "#2C3036"
            border.width: 1

            Rectangle {
                width: mSlider.visualPosition * parent.width
                height: parent.height
                radius: 2
                color: mSlider.mutedState ? "#555B64" : mSlider.accentColor
            }
        }

        handle: Rectangle {
            x: mSlider.leftPadding + mSlider.visualPosition * (mSlider.availableWidth - width)
            y: mSlider.topPadding + mSlider.availableHeight / 2 - height / 2
            width: 12
            height: 12
            radius: 6
            color: mSlider.mutedState ? "#9CA3AF" : (mSlider.pressed ? "#FFFFFF" : mSlider.accentColor)
            border.color: "#181A1B"
            border.width: 1.5
        }
    }

    component ChannelMuteBtn : Rectangle {
        id: mBtn
        property bool mutedState: false
        property bool controlsActive: true
        property string tooltipText: ""
        signal toggled()

        implicitWidth: 24
        implicitHeight: 22
        Layout.preferredWidth: 24
        Layout.preferredHeight: 22
        radius: 4
        color: mBtn.mutedState
               ? (muteHover.hovered ? "#5C1E24" : "#3F171B")
               : (muteHover.hovered ? "#2F343B" : "#262A30")
        border.color: mBtn.mutedState ? "#E74C3C" : (muteHover.hovered ? "#6B7280" : "#3E434D")
        border.width: 1
        opacity: controlsActive ? 1.0 : 0.45

        HoverHandler {
            id: muteHover
            enabled: mBtn.controlsActive
            cursorShape: mBtn.controlsActive ? Qt.PointingHandCursor : Qt.ArrowCursor
        }
        TapHandler {
            enabled: mBtn.controlsActive
            cursorShape: Qt.PointingHandCursor
            onTapped: mBtn.toggled()
        }
        ToolTip.visible: muteHover.hovered && mBtn.tooltipText.length > 0
        ToolTip.delay: 350
        ToolTip.text: mBtn.tooltipText

        Text {
            anchors.centerIn: parent
            text: mBtn.mutedState ? "🔇" : "🔊"
            color: mBtn.mutedState ? "#FCA5A5" : "#D1D5DB"
            font.pointSize: 8.5
        }
    }

    component MixerChannel : Item {
        id: ch
        property string label: ""
        property string roleSubtitle: ""
        property string meterMode: "mic"
        property color accentColor: "#3B82F6"
        property color dotColor: accentColor
        property color borderColor: accentColor
        property real level: 0.0
        property real peak: 0.0
        property real db: -60.0
        property bool meterActive: true
        property bool ducked: false
        property bool autoDucked: false
        property bool controlsEnabled: true
        property bool channelMuted: false
        property real channelVolume: 1.0
        property real maxVolume: 1.5
        property bool pillClickable: false
        property string pillTooltip: ""
        property string muteTooltip: ""
        property string inactiveMeterText: ""

        signal pillClicked()
        signal muteToggled()
        signal volumeMoved(real newValue)

        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1

        WheelHandler {
            enabled: !root.isCompactMixer && ch.controlsEnabled
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (wheel) => {
                var step = wheel.angleDelta.y > 0 ? 0.05 : -0.05;
                var next = Math.max(0.0, Math.min(ch.maxVolume, Math.round((ch.channelVolume + step) * 20) / 20));
                ch.volumeMoved(next);
            }
        }

        // === Style 0: Option A — Compact 2-Row Mixer Strip ===
        ColumnLayout {
            anchors.fill: parent
            visible: root.isCompactMixer
            spacing: 4

            // Top row: Pill + Meter + dB
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Rectangle {
                    Layout.preferredWidth: pillRowA.implicitWidth + 12
                    Layout.preferredHeight: 22
                    implicitWidth: Layout.preferredWidth
                    implicitHeight: 22
                    radius: 4
                    color: (ch.pillClickable && pillHoverA.hovered) ? "#2F343B" : (ch.ducked ? "#2B2214" : "#282C32")
                    border.color: ch.controlsEnabled || ch.pillClickable ? ch.borderColor : "#3E434D"
                    border.width: 1

                    HoverHandler {
                        id: pillHoverA
                        cursorShape: ch.pillClickable ? Qt.PointingHandCursor : Qt.ArrowCursor
                    }
                    TapHandler {
                        enabled: ch.pillClickable
                        cursorShape: Qt.PointingHandCursor
                        onTapped: ch.pillClicked()
                    }
                    ToolTip.visible: pillHoverA.hovered && ch.pillTooltip.length > 0
                    ToolTip.delay: 350
                    ToolTip.text: ch.pillTooltip

                    RowLayout {
                        id: pillRowA
                        anchors.centerIn: parent
                        spacing: 5
                        Rectangle {
                            width: 7
                            height: 7
                            radius: 3.5
                            color: ch.dotColor

                            SequentialAnimation on opacity {
                                running: ch.autoDucked
                                loops: Animation.Infinite
                                NumberAnimation { from: 0.4; to: 1.0; duration: 350; easing.type: Easing.InOutQuad }
                                NumberAnimation { from: 1.0; to: 0.4; duration: 350; easing.type: Easing.InOutQuad }
                            }
                        }
                        Text {
                            text: ch.label
                            color: ch.ducked ? "#FCD34D" : "#E5E7EB"
                            font.bold: true
                            font.pointSize: 8
                        }
                    }
                }

                LedAudioMeter {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    mode: ch.meterMode
                    segmentCount: 18
                    barHeight: 12
                    showScale: false
                    level: ch.level
                    peak: ch.peak
                    active: ch.meterActive
                    ducked: ch.ducked
                    inactiveText: ch.inactiveMeterText
                }

                Text {
                    Layout.preferredWidth: 40
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    text: root.formatDb(ch.meterActive, ch.db)
                    color: !ch.meterActive ? "#6B7280" : (ch.peak > 0.88 ? "#E74C3C" : "#9CA3AF")
                    font.family: "Monospace"
                    font.pointSize: 8
                }
            }

            // Bottom row: Mute + Independent Volume Slider + %
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                opacity: ch.controlsEnabled ? 1.0 : 0.45

                ChannelMuteBtn {
                    mutedState: ch.channelMuted
                    controlsActive: ch.controlsEnabled
                    tooltipText: ch.muteTooltip
                    onToggled: ch.muteToggled()
                }

                MixerSlider {
                    Layout.fillWidth: true
                    enabled: ch.controlsEnabled
                    from: 0.0
                    to: ch.maxVolume
                    stepSize: 0.05
                    accentColor: ch.accentColor
                    mutedState: ch.channelMuted
                    value: ch.channelVolume
                    onMoved: ch.volumeMoved(value)
                }

                Text {
                    Layout.preferredWidth: 40
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    text: ch.channelMuted ? qsTr("MUTE") : Math.round(ch.channelVolume * 100) + "%"
                    color: ch.channelMuted ? "#FCA5A5" : (ch.controlsEnabled ? ch.accentColor : "#6B7280")
                    font.family: "Monospace"
                    font.pointSize: 8
                    font.bold: true
                }
            }
        }

        // === Style 1: Option B — Slim 1-Row Bar + Popover & Wheel ===
        RowLayout {
            anchors.fill: parent
            visible: !root.isCompactMixer
            spacing: 6

            Rectangle {
                Layout.preferredWidth: pillRowB.implicitWidth + 12
                Layout.preferredHeight: 24
                implicitWidth: Layout.preferredWidth
                implicitHeight: 24
                radius: 4
                color: (ch.pillClickable && pillHoverB.hovered) ? "#2F343B" : (ch.ducked ? "#2B2214" : "#282C32")
                border.color: ch.controlsEnabled || ch.pillClickable ? ch.borderColor : "#3E434D"
                border.width: 1

                HoverHandler {
                    id: pillHoverB
                    cursorShape: ch.pillClickable ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
                TapHandler {
                    enabled: ch.pillClickable
                    cursorShape: Qt.PointingHandCursor
                    onTapped: ch.pillClicked()
                }
                ToolTip.visible: pillHoverB.hovered && ch.pillTooltip.length > 0
                ToolTip.delay: 350
                ToolTip.text: ch.pillTooltip

                RowLayout {
                    id: pillRowB
                    anchors.centerIn: parent
                    spacing: 5
                    Rectangle {
                        width: 7
                        height: 7
                        radius: 3.5
                        color: ch.dotColor

                        SequentialAnimation on opacity {
                            running: ch.autoDucked
                            loops: Animation.Infinite
                            NumberAnimation { from: 0.4; to: 1.0; duration: 350; easing.type: Easing.InOutQuad }
                            NumberAnimation { from: 1.0; to: 0.4; duration: 350; easing.type: Easing.InOutQuad }
                        }
                    }
                    Text {
                        text: ch.label
                        color: ch.ducked ? "#FCD34D" : "#E5E7EB"
                        font.bold: true
                        font.pointSize: 8
                    }
                }
            }

            ChannelMuteBtn {
                mutedState: ch.channelMuted
                controlsActive: ch.controlsEnabled
                tooltipText: ch.muteTooltip
                onToggled: ch.muteToggled()
            }

            LedAudioMeter {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                mode: ch.meterMode
                segmentCount: 16
                barHeight: 13
                showScale: false
                level: ch.level
                peak: ch.peak
                active: ch.meterActive
                ducked: ch.ducked
                inactiveText: ch.inactiveMeterText
            }

            Rectangle {
                id: volPopBtn
                Layout.preferredWidth: 44
                Layout.preferredHeight: 24
                radius: 4
                opacity: ch.controlsEnabled ? 1.0 : 0.45
                color: volPopup.opened ? "#2E2340" : (ch.channelMuted ? "#3F171B" : (volBtnHover.hovered ? "#2F343B" : "#262A30"))
                border.color: volPopup.opened ? ch.accentColor : (ch.channelMuted ? "#E74C3C" : (volBtnHover.hovered ? ch.accentColor : "#3E434D"))
                border.width: 1

                HoverHandler {
                    id: volBtnHover
                    enabled: ch.controlsEnabled
                    cursorShape: ch.controlsEnabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
                TapHandler {
                    enabled: ch.controlsEnabled
                    cursorShape: Qt.PointingHandCursor
                    onTapped: {
                        if (volPopup.opened) volPopup.close();
                        else volPopup.open();
                    }
                }
                ToolTip.visible: volBtnHover.hovered
                ToolTip.delay: 350
                ToolTip.text: qsTr("Click to open %1 volume slider (or scroll wheel over channel)").arg(ch.label)

                Text {
                    anchors.centerIn: parent
                    text: ch.channelMuted ? qsTr("MUTE") : Math.round(ch.channelVolume * 100) + "%"
                    color: ch.channelMuted ? "#FCA5A5" : (ch.controlsEnabled ? "#E5E7EB" : "#8E96A0")
                    font.family: "Monospace"
                    font.pointSize: 8
                    font.bold: true
                }

                Popup {
                    id: volPopup
                    parent: volPopBtn
                    width: 210
                    height: 82
                    x: Math.round(volPopBtn.width - width)
                    y: -height - 8
                    padding: 10
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

                    background: Rectangle {
                        radius: 8
                        color: "#222528"
                        border.color: ch.accentColor
                        border.width: 1
                    }

                    contentItem: ColumnLayout {
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: qsTr("%1 Volume").arg(ch.label)
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 9
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: Math.round(ch.channelVolume * 100) + "%"
                                color: ch.accentColor
                                font.family: "Monospace"
                                font.bold: true
                                font.pointSize: 9
                            }
                        }

                        MixerSlider {
                            Layout.fillWidth: true
                            from: 0.0
                            to: ch.maxVolume
                            stepSize: 0.05
                            accentColor: ch.accentColor
                            mutedState: ch.channelMuted
                            value: ch.channelVolume
                            onMoved: ch.volumeMoved(value)
                        }

                        Text {
                            text: ch.roleSubtitle
                            color: "#8E96A0"
                            font.pointSize: 7.5
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        anchors.topMargin: root.isCompactMixer ? 6 : 4
        anchors.bottomMargin: root.isCompactMixer ? 5 : 4
        spacing: 10

        // --- 1. Physical Microphone -> Virtual Mic ---
        MixerChannel {
            label: qsTr("MIC")
            roleSubtitle: qsTr("Voice Passthrough -> Virtual Mic")
            meterMode: "mic"
            accentColor: "#3B82F6"
            dotColor: !root.micActive ? "#555B64" : (root.micMuted ? "#E74C3C" : (root.voiceActive ? "#10B981" : "#3B82F6"))
            borderColor: root.micMuted ? "#E74C3C" : (root.micActive ? (root.voiceActive ? "#10B981" : "#3B82F6") : "#454B54")
            level: root.micLevel
            peak: root.micPeak
            db: root.micDb
            meterActive: root.micActive
            controlsEnabled: root.routingActive
            channelMuted: root.micMuted
            channelVolume: root.micMixVolume
            maxVolume: 1.5
            pillClickable: true
            pillTooltip: root.routingActive
                ? qsTr("Microphone Voice Activity Monitor (Active while routing is enabled)")
                : (root.micActive ? qsTr("Click to pause microphone monitor") : qsTr("Click to monitor physical microphone voice activity"))
            muteTooltip: root.routingActive
                ? (root.micMuted ? qsTr("Unmute Microphone Passthrough -> Virtual Mic") : qsTr("Mute Microphone Passthrough -> Virtual Mic"))
                : qsTr("Enable Virtual Audio Routing to adjust independent Mic mix volume/mute")
            inactiveMeterText: (typeof audioMeterController !== "undefined" && audioMeterController.micStatusText === "No Mic")
                ? qsTr("No mic")
                : qsTr("Click MIC")
            onPillClicked: {
                if (typeof audioMeterController !== "undefined") {
                    audioMeterController.toggleMicMonitor();
                }
            }
            onMuteToggled: {
                if (typeof audioRoutingController !== "undefined") {
                    audioRoutingController.toggleMicPassthroughMuted();
                }
            }
            onVolumeMoved: (v) => {
                if (typeof audioRoutingController !== "undefined") {
                    audioRoutingController.micMixVolume = v;
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.fillHeight: true
            Layout.topMargin: 2
            Layout.bottomMargin: 2
            color: "#33373B"
        }

        // --- 2. Soundboard SFX -> Virtual Mic (or Standalone Master) ---
        MixerChannel {
            label: root.autoDucked ? qsTr("SFX · AUTO DUCK") : (root.ducked ? qsTr("SFX · DUCK") : qsTr("SFX"))
            roleSubtitle: root.routingActive
                ? qsTr("Soundboard Clips -> Virtual Mic")
                : qsTr("Standalone Direct Playback Master Volume")
            meterMode: "sfx"
            accentColor: root.ducked ? "#F59E0B" : "#8E2DE2"
            dotColor: root.sfxMuted ? "#E74C3C" : (root.ducked ? "#F59E0B" : (root.sfxActive ? "#8E2DE2" : "#555B64"))
            borderColor: root.sfxMuted ? "#E74C3C" : (root.ducked ? "#F59E0B" : (root.sfxActive ? "#8E2DE2" : "#454B54"))
            level: root.sfxLevel
            peak: root.sfxPeak
            db: root.sfxDb
            meterActive: true
            ducked: root.ducked
            autoDucked: root.autoDucked
            controlsEnabled: true
            channelMuted: root.sfxMuted
            channelVolume: root.sfxVolume
            maxVolume: root.routingActive ? 1.5 : 1.0
            pillTooltip: root.routingActive
                ? qsTr("Soundboard SFX level sent into Virtual Mic")
                : qsTr("Soundboard Direct Playback Output level")
            muteTooltip: root.routingActive
                ? (root.sfxMuted ? qsTr("Unmute Soundboard SFX -> Virtual Mic (keeps Headphones Monitor live)") : qsTr("Mute Soundboard SFX -> Virtual Mic (audition privately in headphones)"))
                : (root.sfxMuted ? qsTr("Unmute Direct Soundboard Playback") : qsTr("Mute Direct Soundboard Playback"))
            onMuteToggled: {
                if (root.routingActive && typeof audioRoutingController !== "undefined") {
                    audioRoutingController.toggleSfxToMicMuted();
                } else if (typeof projectController !== "undefined") {
                    projectController.toggleSfxMuted();
                }
            }
            onVolumeMoved: (v) => {
                if (root.routingActive && typeof audioRoutingController !== "undefined") {
                    audioRoutingController.sfxToMicVolume = v;
                } else if (typeof projectController !== "undefined") {
                    projectController.masterVolume = v;
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.fillHeight: true
            Layout.topMargin: 2
            Layout.bottomMargin: 2
            color: "#33373B"
        }

        // --- 3. Headphones Monitor Output (SFX -> Ears) ---
        MixerChannel {
            label: qsTr("MON")
            roleSubtitle: qsTr("Soundboard Clips -> Headphones Monitor")
            meterMode: "monitor"
            accentColor: "#F59E0B"
            dotColor: !root.routingActive ? "#555B64" : (root.monitorMuted ? "#E74C3C" : (root.monitorActive ? "#F59E0B" : "#92400E"))
            borderColor: root.monitorMuted ? "#E74C3C" : (root.routingActive && root.monitorEnabled ? "#F59E0B" : "#454B54")
            level: root.monitorLevel
            peak: root.monitorPeak
            db: root.monitorDb
            meterActive: root.routingActive && root.monitorEnabled
            controlsEnabled: root.routingActive && root.monitorEnabled
            channelMuted: root.monitorMuted
            channelVolume: root.monitorVolume
            maxVolume: 1.5
            pillTooltip: qsTr("Independent Headphones Monitor Output (does not affect Virtual Mic)")
            muteTooltip: (root.routingActive && root.monitorEnabled)
                ? (root.monitorMuted ? qsTr("Unmute Headphones Monitor") : qsTr("Mute Headphones Monitor"))
                : qsTr("Enable Virtual Routing & Monitor Output to control Headphones Monitor")
            inactiveMeterText: !root.routingActive ? qsTr("Routing off") : qsTr("Monitor off")
            onMuteToggled: {
                if (typeof audioRoutingController !== "undefined") {
                    audioRoutingController.toggleMonitorMuted();
                }
            }
            onVolumeMoved: (v) => {
                if (typeof audioRoutingController !== "undefined") {
                    audioRoutingController.monitorVolume = v;
                }
            }
        }
    }
}
