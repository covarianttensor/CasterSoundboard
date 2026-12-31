import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    signal actionHotkeyPromptRequested(string action)
    signal openWaylandShortcutsDocsRequested()

    component DarkTextField : TextField {
        id: dtf
        color: "#FFFFFF"
        placeholderTextColor: "#7E8590"
        implicitHeight: 36
        background: Rectangle {
            color: dtf.activeFocus ? "#30353C" : (dtf.hovered ? "#2D3238" : "#282C32")
            radius: 6
            border.color: dtf.activeFocus ? "#8E2DE2" : (dtf.hovered ? "#606875" : "#454B54")
            border.width: dtf.activeFocus ? 2 : 1
            Behavior on color { ColorAnimation { duration: 150 } }
            Behavior on border.color { ColorAnimation { duration: 150 } }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#181A1B"

        Flickable {
            id: prefFlickable
            anchors.fill: parent
            anchors.margins: 24
            contentHeight: prefCol.implicitHeight
            clip: true

            Timer {
                interval: 50
                running: typeof scrollBottomOnStart !== "undefined" && scrollBottomOnStart
                repeat: false
                onTriggered: {
                    prefFlickable.contentY = Math.max(0, prefFlickable.contentHeight - prefFlickable.height);
                }
            }

            ColumnLayout {
                id: prefCol
                width: parent.width
                spacing: 20

                // Header
                RowLayout {
                    spacing: 12
                    Image {
                        source: "../icons/cog.png"
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        sourceSize: Qt.size(36, 36)
                        fillMode: Image.PreserveAspectFit
                    }
                    ColumnLayout {
                        spacing: 2
                        Text {
                            text: qsTr("Preferences & Workspace Settings")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 18
                        }
                        Text {
                            text: qsTr("Caster Soundboard v2.0 - Touch-first QML Edition")
                            color: "#888888"
                            font.pointSize: 10
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: "#33373B"
                }

                // Startup & Settings Persistence Card
                Rectangle {
                    id: persistenceSettingsCard
                    Layout.fillWidth: true
                    implicitHeight: persistenceCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    property string statusFeedback: ""

                    Timer {
                        id: persistenceStatusTimer
                        interval: 2000
                        repeat: false
                        onTriggered: persistenceSettingsCard.statusFeedback = ""
                    }

                    ColumnLayout {
                        id: persistenceCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        Text {
                            text: qsTr("Startup & Settings Persistence")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 12
                        }

                        Text {
                            text: qsTr("Control whether Caster Soundboard automatically restores your last project on launch and saves workspace, audio, and shortcut changes as defaults for new projects.")
                            color: "#AAAAAA"
                            font.pointSize: 9.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        CheckBox {
                            id: reopenLastProjectCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: reopenLastProjectCb
                                property: "checked"
                                value: typeof projectController !== "undefined" ? projectController.reopenLastProject : true
                            }
                            onToggled: {
                                if (typeof projectController !== "undefined") {
                                    projectController.reopenLastProject = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: reopenLastProjectCb.leftPadding
                                y: reopenLastProjectCb.height / 2 - height / 2
                                radius: 4
                                color: reopenLastProjectCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: reopenLastProjectCb.checked ? "#A855F7" : (reopenLastProjectCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: reopenLastProjectCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: reopenLastProjectCb.indicator.width + reopenLastProjectCb.spacing
                                text: qsTr("Reopen last opened or saved project on startup")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 28
                            spacing: 10
                            opacity: (reopenLastProjectCb.checked || lastProjectHover.hovered) ? 1.0 : 0.45
                            Behavior on opacity { NumberAnimation { duration: 150 } }
                            HoverHandler { id: lastProjectHover }

                            Text {
                                Layout.fillWidth: true
                                text: (typeof projectController !== "undefined" && projectController.lastProjectPath.length > 0)
                                      ? qsTr("Last project: %1").arg(projectController.sanitizePathForDiagnostics(projectController.lastProjectPath))
                                      : qsTr("No saved project recorded yet.")
                                color: (typeof projectController !== "undefined" && projectController.lastProjectPath.length > 0) ? "#A7B0BC" : "#7E8590"
                                font.pointSize: 8.5
                                elide: Text.ElideMiddle
                            }

                            Button {
                                visible: typeof projectController !== "undefined" && projectController.lastProjectPath.length > 0
                                text: qsTr("Clear")
                                Layout.preferredHeight: 26
                                implicitWidth: clearLastBtnText.implicitWidth + 18
                                onClicked: {
                                    if (typeof projectController !== "undefined") {
                                        projectController.clearLastProjectPath();
                                    }
                                }
                                background: Rectangle {
                                    color: parent.hovered ? "#353A42" : "#282C32"
                                    radius: 5
                                    border.color: parent.hovered ? "#606875" : "#454B54"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: clearLastBtnText
                                    text: parent.text
                                    color: "#E5E7EB"
                                    font.pointSize: 8.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }

                        CheckBox {
                            id: persistAppDefaultsCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: persistAppDefaultsCb
                                property: "checked"
                                value: typeof projectController !== "undefined" ? projectController.persistAppDefaults : true
                            }
                            onToggled: {
                                if (typeof projectController !== "undefined") {
                                    projectController.persistAppDefaults = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: persistAppDefaultsCb.leftPadding
                                y: persistAppDefaultsCb.height / 2 - height / 2
                                radius: 4
                                color: persistAppDefaultsCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: persistAppDefaultsCb.checked ? "#A855F7" : (persistAppDefaultsCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: persistAppDefaultsCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: persistAppDefaultsCb.indicator.width + persistAppDefaultsCb.spacing
                                text: qsTr("Save workspace, audio, and shortcut changes as defaults for new projects")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: 28
                            text: persistAppDefaultsCb.checked
                                  ? qsTr("Enabled: Workspace, audio, and shortcut edits persist in app settings and initialize new projects (opening a .caster file still loads its own project settings without overwriting your defaults).")
                                  : qsTr("Project-file only: Edits are not saved to app settings — new projects start with built-in defaults, and settings are saved/loaded exclusively inside .caster project files.")
                            color: "#8E96A0"
                            font.pointSize: 8.5
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 28
                            spacing: 10
                            opacity: (persistAppDefaultsCb.checked || defaultsActionsHover.hovered || saveDefaultsBtn.activeFocus || resetDefaultsBtn.activeFocus) ? 1.0 : 0.45
                            Behavior on opacity { NumberAnimation { duration: 150 } }
                            HoverHandler { id: defaultsActionsHover }

                            Button {
                                id: saveDefaultsBtn
                                text: qsTr("Save Current as Defaults")
                                Layout.preferredHeight: 30
                                implicitWidth: saveDefaultsBtnText.implicitWidth + 22
                                onClicked: {
                                    if (typeof projectController !== "undefined") {
                                        projectController.saveCurrentSettingsAsDefaults();
                                        persistenceSettingsCard.statusFeedback = qsTr("Defaults updated");
                                        persistenceStatusTimer.restart();
                                    }
                                }
                                background: Rectangle {
                                    color: parent.hovered ? "#3A2654" : "#281D38"
                                    radius: 6
                                    border.color: parent.hovered ? "#A855F7" : "#6D28D9"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: saveDefaultsBtnText
                                    text: parent.text
                                    color: "#E9D5FF"
                                    font.bold: true
                                    font.pointSize: 8.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Button {
                                id: resetDefaultsBtn
                                text: qsTr("Reset Saved Defaults")
                                Layout.preferredHeight: 30
                                implicitWidth: resetDefaultsBtnText.implicitWidth + 22
                                onClicked: {
                                    if (typeof projectController !== "undefined") {
                                        projectController.resetSavedDefaults();
                                        persistenceSettingsCard.statusFeedback = qsTr("Reset to built-in defaults");
                                        persistenceStatusTimer.restart();
                                    }
                                }
                                background: Rectangle {
                                    color: parent.hovered ? "#353A42" : "#282C32"
                                    radius: 6
                                    border.color: parent.hovered ? "#606875" : "#454B54"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: resetDefaultsBtnText
                                    text: parent.text
                                    color: "#D1D5DB"
                                    font.pointSize: 8.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Text {
                                visible: persistenceSettingsCard.statusFeedback.length > 0
                                text: persistenceSettingsCard.statusFeedback
                                color: "#10B981"
                                font.bold: true
                                font.pointSize: 8.5
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }

                        CheckBox {
                            id: prefsVerboseLogCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: prefsVerboseLogCb
                                property: "checked"
                                value: typeof logManager !== "undefined" ? logManager.verboseLogging : false
                            }
                            onToggled: {
                                if (typeof logManager !== "undefined") {
                                    logManager.verboseLogging = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: prefsVerboseLogCb.leftPadding
                                y: prefsVerboseLogCb.height / 2 - height / 2
                                radius: 4
                                color: prefsVerboseLogCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: prefsVerboseLogCb.checked ? "#A855F7" : (prefsVerboseLogCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: prefsVerboseLogCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: prefsVerboseLogCb.indicator.width + prefsVerboseLogCb.spacing
                                text: qsTr("Verbose diagnostic logging (Wayland, graphics & audio traces)")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: 28
                            text: qsTr("Captures extra Qt Wayland, graphics, and multimedia details in your daily log file. Copy or export logs under About → Application Logs.")
                            color: "#8E96A0"
                            font.pointSize: 8.5
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Video Playback & Hardware Decoding Card
                Rectangle {
                    id: videoDecodeCard
                    Layout.fillWidth: true
                    implicitHeight: videoDecodeCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    readonly property string modeTag: typeof projectController !== "undefined" ? (projectController.videoDecodingModeTag || "") : ""

                    ColumnLayout {
                        id: videoDecodeCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                text: qsTr("Video Playback & Hardware Decoding")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }

                            Item { Layout.fillWidth: true }

                            Rectangle {
                                implicitWidth: videoDecodeStatusTxt.implicitWidth + 16
                                implicitHeight: 22
                                radius: 11
                                color: videoDecodeCard.modeTag === "hardware"
                                       ? "#064E3B"
                                       : (videoDecodeCard.modeTag === "software_fallback" ? "#451A03" : "#282C32")
                                border.color: videoDecodeCard.modeTag === "hardware"
                                              ? "#10B981"
                                              : (videoDecodeCard.modeTag === "software_fallback" ? "#F59E0B" : "#454B54")
                                border.width: 1

                                Text {
                                    id: videoDecodeStatusTxt
                                    anchors.centerIn: parent
                                    text: typeof projectController !== "undefined" ? projectController.videoDecodingStatusLabel : qsTr("Unknown")
                                    color: videoDecodeCard.modeTag === "hardware"
                                           ? "#6EE7B7"
                                           : (videoDecodeCard.modeTag === "software_fallback" ? "#FCD34D" : "#9AA0A6")
                                    font.pointSize: 8
                                    font.bold: true
                                }
                            }
                        }

                        CheckBox {
                            id: hwVideoDecodeCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: hwVideoDecodeCb
                                property: "checked"
                                value: typeof projectController !== "undefined" ? projectController.hardwareVideoDecodingEnabled : true
                            }
                            onToggled: {
                                if (typeof projectController !== "undefined") {
                                    projectController.hardwareVideoDecodingEnabled = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: hwVideoDecodeCb.leftPadding
                                y: hwVideoDecodeCb.height / 2 - height / 2
                                radius: 4
                                color: hwVideoDecodeCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: hwVideoDecodeCb.checked ? "#A855F7" : (hwVideoDecodeCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: hwVideoDecodeCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: hwVideoDecodeCb.indicator.width + hwVideoDecodeCb.spacing
                                text: qsTr("Use GPU hardware video decoding when supported by this machine")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: 28
                            text: ((typeof projectController !== "undefined" && projectController.videoDecodingSummary.length > 0)
                                   ? (projectController.videoDecodingSummary + "\n")
                                   : "")
                                  + qsTr("Uncheck to force CPU software decoding if video tiles appear blank on an older GPU or driver.")
                            color: "#8E96A0"
                            font.pointSize: 8.5
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: 28
                            visible: typeof projectController !== "undefined" && projectController.videoDecodingRestartRequired
                            text: qsTr("Restart Caster Soundboard to apply the new video decoding mode.")
                            color: "#F59E0B"
                            font.bold: true
                            font.pointSize: 8.5
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Audio Ducking & Voice Auto-Ducking Card
                Rectangle {
                    id: duckSettingsCard
                    Layout.fillWidth: true
                    implicitHeight: duckCardCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: (typeof projectController !== "undefined" && projectController.isAutoDuckingActive)
                                  ? "#F59E0B"
                                  : ((typeof projectController !== "undefined" && projectController.autoDuckEnabled) ? "#4B2B6E" : "#33373B")
                    border.width: (typeof projectController !== "undefined" && projectController.isAutoDuckingActive) ? 2 : 1

                    ColumnLayout {
                        id: duckCardCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                text: qsTr("Audio Ducking & Voice Auto-Duck")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }

                            Item { Layout.fillWidth: true }

                            // Live Voice Auto-Duck Status Pill
                            Rectangle {
                                visible: typeof projectController !== "undefined" && (projectController.autoDuckEnabled || projectController.isAutoDuckingActive)
                                implicitWidth: autoDuckStateText.implicitWidth + 16
                                implicitHeight: 22
                                radius: 11
                                color: (typeof projectController !== "undefined" && projectController.isAutoDuckingActive) ? "#451A03" : "#064E3B"
                                border.color: (typeof projectController !== "undefined" && projectController.isAutoDuckingActive) ? "#F59E0B" : "#10B981"
                                border.width: 1

                                Text {
                                    id: autoDuckStateText
                                    anchors.centerIn: parent
                                    text: (typeof projectController !== "undefined" && projectController.isAutoDuckingActive)
                                          ? qsTr("DUCKING NOW")
                                          : qsTr("AUTO-DUCK ARMED")
                                    color: (typeof projectController !== "undefined" && projectController.isAutoDuckingActive) ? "#FCD34D" : "#6EE7B7"
                                    font.pointSize: 8
                                    font.bold: true
                                }
                            }
                        }

                        RowLayout {
                            spacing: 12
                            Text {
                                text: qsTr("Attenuation:")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                            }
                            Slider {
                                id: duckSlider
                                from: 0.05
                                to: 0.75
                                value: typeof projectController !== "undefined" ? projectController.duckingVolumeRatio : 0.25
                                stepSize: 0.05
                                Layout.preferredWidth: 240
                                onMoved: {
                                    if (typeof projectController !== "undefined") {
                                        projectController.duckingVolumeRatio = value;
                                    }
                                }
                            }
                            Text {
                                text: Math.round(duckSlider.value * 100) + "%"
                                color: "#8E2DE2"
                                font.bold: true
                                font.pointSize: 11
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }

                        CheckBox {
                            id: autoDuckCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: autoDuckCb
                                property: "checked"
                                value: typeof projectController !== "undefined" ? projectController.autoDuckEnabled : false
                            }
                            onToggled: {
                                if (typeof projectController !== "undefined") {
                                    projectController.autoDuckEnabled = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: autoDuckCb.leftPadding
                                y: autoDuckCb.height / 2 - height / 2
                                radius: 4
                                color: autoDuckCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: autoDuckCb.checked ? "#A855F7" : (autoDuckCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: autoDuckCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: autoDuckCb.indicator.width + autoDuckCb.spacing
                                text: qsTr("Voice-Activated Auto-Ducking (automatically dip SFX while speaking into your microphone)")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        ColumnLayout {
                            id: autoDuckTuningCol
                            Layout.fillWidth: true
                            spacing: 8
                            opacity: (autoDuckCb.checked || autoDuckHover.hovered || autoDuckThresholdSlider.activeFocus || autoDuckHoldSlider.activeFocus) ? 1.0 : 0.45
                            Behavior on opacity { NumberAnimation { duration: 150 } }
                            HoverHandler { id: autoDuckHover }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12

                                Text {
                                    text: qsTr("Voice Threshold:")
                                    color: "#CCCCCC"
                                    font.pointSize: 9.5
                                    Layout.preferredWidth: 108
                                }
                                Slider {
                                    id: autoDuckThresholdSlider
                                    from: -45.0
                                    to: -10.0
                                    stepSize: 1.0
                                    enabled: autoDuckCb.checked
                                    value: typeof projectController !== "undefined" ? projectController.autoDuckThresholdDb : -30.0
                                    Layout.preferredWidth: 220
                                    onMoved: {
                                        if (typeof projectController !== "undefined") {
                                            projectController.autoDuckThresholdDb = value;
                                        }
                                    }
                                }
                                Text {
                                    text: Math.round(autoDuckThresholdSlider.value) + " dB"
                                    color: "#F59E0B"
                                    font.bold: true
                                    font.pointSize: 10
                                    Layout.preferredWidth: 54
                                }

                                Rectangle {
                                    visible: typeof audioMeterController !== "undefined" && audioMeterController.micMonitorActive
                                    implicitWidth: liveMicReadout.implicitWidth + 14
                                    implicitHeight: 22
                                    radius: 4
                                    color: "#181A1D"
                                    border.color: (typeof audioMeterController !== "undefined" && audioMeterController.micDb >= autoDuckThresholdSlider.value) ? "#F59E0B" : "#33373B"
                                    border.width: 1
                                    Text {
                                        id: liveMicReadout
                                        anchors.centerIn: parent
                                        text: qsTr("Mic: %1 dB").arg(typeof audioMeterController !== "undefined" ? Math.round(audioMeterController.micDb) : -60)
                                        color: (typeof audioMeterController !== "undefined" && audioMeterController.micDb >= autoDuckThresholdSlider.value) ? "#FCD34D" : "#9CA3AF"
                                        font.family: "Monospace"
                                        font.pointSize: 8.5
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12

                                Text {
                                    text: qsTr("Release Hold:")
                                    color: "#CCCCCC"
                                    font.pointSize: 9.5
                                    Layout.preferredWidth: 108
                                }
                                Slider {
                                    id: autoDuckHoldSlider
                                    from: 200
                                    to: 2000
                                    stepSize: 50
                                    enabled: autoDuckCb.checked
                                    value: typeof projectController !== "undefined" ? projectController.autoDuckHoldMs : 600
                                    Layout.preferredWidth: 220
                                    onMoved: {
                                        if (typeof projectController !== "undefined") {
                                            projectController.autoDuckHoldMs = Math.round(value);
                                        }
                                    }
                                }
                                Text {
                                    text: Math.round(autoDuckHoldSlider.value) + " ms"
                                    color: "#8E2DE2"
                                    font.bold: true
                                    font.pointSize: 10
                                }
                            }
                        }
                    }
                }

                // Auto-Loudness Normalization (EBU R128 LUFS)
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: lufsCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: (typeof projectController !== "undefined" && projectController.autoNormalizeEnabled) ? "#4B2B6E" : "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: lufsCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                text: qsTr("Auto-Loudness Normalization (LUFS)")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }

                            Item { Layout.fillWidth: true }

                            Rectangle {
                                visible: typeof projectController !== "undefined" && projectController.loudnessAnalyzingCount > 0
                                implicitWidth: lufsBusyText.implicitWidth + 16
                                implicitHeight: 22
                                radius: 11
                                color: "#2D1E42"
                                border.color: "#8E2DE2"
                                border.width: 1

                                Text {
                                    id: lufsBusyText
                                    anchors.centerIn: parent
                                    text: qsTr("Analyzing (%1 left)…").arg(typeof projectController !== "undefined" ? projectController.loudnessAnalyzingCount : 0)
                                    color: "#E0C3FC"
                                    font.pointSize: 8.5
                                    font.bold: true
                                }
                            }
                        }

                        Text {
                            text: qsTr("Automatically measure integrated clip loudness (EBU R128 via ffmpeg) and balance tile volumes to a consistent target.")
                            color: "#AAAAAA"
                            font.pointSize: 9.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        CheckBox {
                            id: autoNormalizeCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: autoNormalizeCb
                                property: "checked"
                                value: typeof projectController !== "undefined" ? projectController.autoNormalizeEnabled : false
                            }
                            onToggled: {
                                if (typeof projectController !== "undefined") {
                                    projectController.autoNormalizeEnabled = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: autoNormalizeCb.leftPadding
                                y: autoNormalizeCb.height / 2 - height / 2
                                radius: 4
                                color: autoNormalizeCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: autoNormalizeCb.checked ? "#A855F7" : (autoNormalizeCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: autoNormalizeCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: autoNormalizeCb.indicator.width + autoNormalizeCb.spacing
                                text: qsTr("Automatically normalize sound tile playback loudness")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            Text {
                                text: qsTr("Target Level:")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                            }

                            Slider {
                                id: lufsTargetSlider
                                from: -24.0
                                to: -6.0
                                stepSize: 0.5
                                value: typeof projectController !== "undefined" ? projectController.targetLufs : -14.0
                                Layout.preferredWidth: 240
                                onMoved: {
                                    if (typeof projectController !== "undefined") {
                                        projectController.targetLufs = value;
                                    }
                                }
                            }

                            Text {
                                text: Number(lufsTargetSlider.value).toFixed(1) + " LUFS"
                                color: "#A855F7"
                                font.bold: true
                                font.pointSize: 10.5
                            }

                            Item { Layout.fillWidth: true }

                            Button {
                                implicitHeight: 32
                                implicitWidth: analyzeAllLabel.implicitWidth + 24
                                flat: true
                                enabled: typeof projectController !== "undefined"
                                onClicked: {
                                    if (typeof projectController !== "undefined") {
                                        projectController.analyzeAllTilesLoudness(true);
                                    }
                                }

                                background: Rectangle {
                                    radius: 6
                                    color: parent.hovered ? "#3A2B50" : "#282C32"
                                    border.color: parent.hovered ? "#8E2DE2" : "#3E434D"
                                    border.width: 1
                                }

                                contentItem: Text {
                                    id: analyzeAllLabel
                                    text: qsTr("Analyze All Tiles")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 9
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }

                        Text {
                            text: qsTr("Reference: -14.0 LUFS for Streaming / Discord / YouTube · -16.0 LUFS for Podcasts & Spoken Word.")
                            color: "#7E8590"
                            font.pointSize: 8.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }

                // Audio Activity Meters Settings
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: metersCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: metersCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        Text {
                            text: qsTr("Audio Activity Meters")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 12
                        }

                        Text {
                            text: qsTr("Configure the live segmented LED meters for microphone voice activity and soundboard SFX playback.")
                            color: "#AAAAAA"
                            font.pointSize: 9.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        CheckBox {
                            id: showMeterBarCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: showMeterBarCb
                                property: "checked"
                                value: typeof audioMeterController !== "undefined" ? audioMeterController.showMeterBar : true
                            }
                            onToggled: {
                                if (typeof audioMeterController !== "undefined") {
                                    audioMeterController.showMeterBar = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: showMeterBarCb.leftPadding
                                y: showMeterBarCb.height / 2 - height / 2
                                radius: 4
                                color: showMeterBarCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: showMeterBarCb.checked ? "#A855F7" : (showMeterBarCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: showMeterBarCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: showMeterBarCb.indicator.width + showMeterBarCb.spacing
                                text: qsTr("Show bottom audio level meter bar")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        CheckBox {
                            id: passiveMicMonitorCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: passiveMicMonitorCb
                                property: "checked"
                                value: typeof audioMeterController !== "undefined" ? audioMeterController.micMonitorEnabled : false
                            }
                            onToggled: {
                                if (typeof audioMeterController !== "undefined") {
                                    audioMeterController.micMonitorEnabled = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: passiveMicMonitorCb.leftPadding
                                y: passiveMicMonitorCb.height / 2 - height / 2
                                radius: 4
                                color: passiveMicMonitorCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: passiveMicMonitorCb.checked ? "#A855F7" : (passiveMicMonitorCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: passiveMicMonitorCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: passiveMicMonitorCb.indicator.width + passiveMicMonitorCb.spacing
                                text: qsTr("Monitor microphone voice activity when virtual routing is off (note: keeps the system mic input open and may switch Bluetooth headsets to call mode)")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        // Divider before Bottom Mixer Bar Layout style selector
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            height: 1
                            color: "#33373B"
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Text {
                                text: qsTr("Bottom Mixer Bar Layout")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 10.5
                            }

                            Text {
                                text: qsTr("Choose how independent MIC, SFX, and MON volume/mute controls appear in the bottom meter bar:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            Repeater {
                                model: [
                                    {
                                        style: 0,
                                        title: qsTr("Compact 2-Row Mixer — Default"),
                                        desc: qsTr("Always-visible volume sliders & mute buttons directly under each meter.")
                                    },
                                    {
                                        style: 1,
                                        title: qsTr("Slim 1-Row Bar (Popover & Wheel)"),
                                        desc: qsTr("46 px compact bar; click the % pill to open slider or scroll mouse wheel.")
                                    }
                                ]

                                delegate: Rectangle {
                                    required property var modelData
                                    readonly property bool isSelected: typeof audioMeterController !== "undefined" && audioMeterController.meterBarStyle === modelData.style

                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 62
                                    radius: 6
                                    color: isSelected ? "#2F2344" : "#1A1C1F"
                                    border.color: isSelected ? "#8E2DE2" : (barStyleHover.hovered ? "#4D535D" : "#33373B")
                                    border.width: isSelected ? 2 : 1

                                    HoverHandler {
                                        id: barStyleHover
                                        cursorShape: Qt.PointingHandCursor
                                    }

                                    TapHandler {
                                        onTapped: {
                                            if (typeof audioMeterController !== "undefined") {
                                                audioMeterController.meterBarStyle = modelData.style;
                                            }
                                        }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 12
                                        spacing: 10

                                        Rectangle {
                                            width: 18
                                            height: 18
                                            radius: 9
                                            color: "transparent"
                                            border.color: isSelected ? "#8E2DE2" : "#555A62"
                                            border.width: 2

                                            Rectangle {
                                                anchors.centerIn: parent
                                                width: 10
                                                height: 10
                                                radius: 5
                                                color: "#8E2DE2"
                                                visible: isSelected
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2

                                            Text {
                                                text: modelData.title
                                                color: isSelected ? "#FFFFFF" : "#CCCCCC"
                                                font.bold: true
                                                font.pointSize: 9.5
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }

                                            Text {
                                                text: modelData.desc
                                                color: "#888888"
                                                font.pointSize: 8.5
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Hotkey Scope & Shared Hotkey Behavior
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: hotkeyScopeCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: hotkeyScopeCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        Text {
                            text: qsTr("Sound Tile Hotkey Scope")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 12
                        }

                        Text {
                            text: qsTr("Control whether in-app sound tile hotkeys trigger only on the currently active tab (Bank Mode) or across all tabs.")
                            color: "#AAAAAA"
                            font.pointSize: 9.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        RowLayout {
                            spacing: 16
                            Layout.fillWidth: true

                            // Mode B (Default, TabScoped / Sound Banks)
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 64
                                radius: 6
                                color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 0) ? "#2F2344" : "#1A1C1F"
                                border.color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 0) ? "#8E2DE2" : (modeBMouse.containsMouse ? "#4D535D" : "#33373B")
                                border.width: (typeof projectController !== "undefined" && projectController.hotkeyScope === 0) ? 2 : 1

                                MouseArea {
                                    id: modeBMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (typeof projectController !== "undefined") {
                                            projectController.hotkeyScope = 0;
                                        }
                                    }
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 10

                                    Rectangle {
                                        width: 18
                                        height: 18
                                        radius: 9
                                        color: "transparent"
                                        border.color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 0) ? "#8E2DE2" : "#555A62"
                                        border.width: 2

                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: 10
                                            height: 10
                                            radius: 5
                                            color: "#8E2DE2"
                                            visible: typeof projectController !== "undefined" && projectController.hotkeyScope === 0
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text {
                                            text: qsTr("Sound Banks (Tab-Scoped) — Default")
                                            color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 0) ? "#FFFFFF" : "#CCCCCC"
                                            font.bold: true
                                            font.pointSize: 9.5
                                        }
                                        Text {
                                            text: qsTr("Only active tab tiles respond. Allows reusing keys on each tab.")
                                            color: "#888888"
                                            font.pointSize: 8.5
                                        }
                                    }
                                }
                            }

                            // Mode A (Global)
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 64
                                radius: 6
                                color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 1) ? "#2F2344" : "#1A1C1F"
                                border.color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 1) ? "#8E2DE2" : (modeAMouse.containsMouse ? "#4D535D" : "#33373B")
                                border.width: (typeof projectController !== "undefined" && projectController.hotkeyScope === 1) ? 2 : 1

                                MouseArea {
                                    id: modeAMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (typeof projectController !== "undefined") {
                                            projectController.hotkeyScope = 1;
                                        }
                                    }
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 10

                                    Rectangle {
                                        width: 18
                                        height: 18
                                        radius: 9
                                        color: "transparent"
                                        border.color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 1) ? "#8E2DE2" : "#555A62"
                                        border.width: 2

                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: 10
                                            height: 10
                                            radius: 5
                                            color: "#8E2DE2"
                                            visible: typeof projectController !== "undefined" && projectController.hotkeyScope === 1
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text {
                                            text: qsTr("All Tabs (Project-Wide)")
                                            color: (typeof projectController !== "undefined" && projectController.hotkeyScope === 1) ? "#FFFFFF" : "#CCCCCC"
                                            font.bold: true
                                            font.pointSize: 9.5
                                        }
                                        Text {
                                            text: qsTr("In-app tile hotkeys trigger regardless of which tab is currently active.")
                                            color: "#888888"
                                            font.pointSize: 8.5
                                        }
                                    }
                            }
                        }
                    }

                    // Divider before Shared Hotkey Behavior section
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        height: 1
                        color: "#33373B"
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Text {
                            text: qsTr("Shared Hotkey Behavior")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 10.5
                        }

                        Text {
                            text: qsTr("Choose what happens when multiple tiles share the exact same in-app hotkey:")
                            color: "#AAAAAA"
                            font.pointSize: 9
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 12

                        Repeater {
                            model: [
                                {
                                    mode: 0,
                                    title: qsTr("First Match — Default"),
                                    desc: qsTr("Triggers only the first matching tile in grid order.")
                                },
                                {
                                    mode: 1,
                                    title: qsTr("Cycle Next (Round-Robin)"),
                                    desc: qsTr("Steps sequentially through each tile sharing that hotkey.")
                                },
                                {
                                    mode: 2,
                                    title: qsTr("Play Random"),
                                    desc: qsTr("Picks a random matching tile (avoids back-to-back repeats).")
                                },
                                {
                                    mode: 3,
                                    title: qsTr("Play All (Layered)"),
                                    desc: qsTr("Simultaneously triggers every tile sharing that hotkey.")
                                }
                            ]

                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool isSelected: typeof projectController !== "undefined" && projectController.sharedHotkeyMode === modelData.mode

                                Layout.fillWidth: true
                                Layout.preferredHeight: 62
                                radius: 6
                                color: isSelected ? "#2F2344" : "#1A1C1F"
                                border.color: isSelected ? "#8E2DE2" : (sharedOptHover.hovered ? "#4D535D" : "#33373B")
                                border.width: isSelected ? 2 : 1

                                HoverHandler {
                                    id: sharedOptHover
                                    cursorShape: Qt.PointingHandCursor
                                }

                                TapHandler {
                                    onTapped: {
                                        if (typeof projectController !== "undefined") {
                                            projectController.sharedHotkeyMode = modelData.mode;
                                        }
                                    }
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 10

                                    Rectangle {
                                        width: 18
                                        height: 18
                                        radius: 9
                                        color: "transparent"
                                        border.color: isSelected ? "#8E2DE2" : "#555A62"
                                        border.width: 2

                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: 10
                                            height: 10
                                            radius: 5
                                            color: "#8E2DE2"
                                            visible: isSelected
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        Text {
                                            text: modelData.title
                                            color: isSelected ? "#FFFFFF" : "#CCCCCC"
                                            font.bold: true
                                            font.pointSize: 9.5
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }

                                        Text {
                                            text: modelData.desc
                                            color: "#888888"
                                            font.pointSize: 8.5
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

                // Windows Global Hotkeys (WH_KEYBOARD_LL)
                Rectangle {
                    id: win32HotkeysCard
                    visible: Qt.platform.os === "windows"
                    Layout.fillWidth: true
                    implicitHeight: win32HotkeysCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: (typeof win32GlobalHotkeys !== "undefined" && win32GlobalHotkeys.isActive) ? "#2E4F44" : "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: win32HotkeysCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                text: qsTr("Windows Global Hotkeys")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }

                            Rectangle {
                                property bool active: typeof win32GlobalHotkeys !== "undefined" && win32GlobalHotkeys.isActive
                                implicitHeight: 22
                                implicitWidth: win32StatusText.implicitWidth + 16
                                radius: 11
                                color: active ? "#14352A" : "#282C32"
                                border.color: active ? "#10B981" : "#454B54"
                                border.width: 1

                                Text {
                                    id: win32StatusText
                                    anchors.centerIn: parent
                                    text: typeof win32GlobalHotkeys !== "undefined" ? win32GlobalHotkeys.statusText : qsTr("Unavailable")
                                    color: parent.active ? "#34D399" : "#9CA3AF"
                                    font.bold: true
                                    font.pointSize: 8.5
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        CheckBox {
                            id: win32HotkeysEnabledCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: win32HotkeysEnabledCb
                                property: "checked"
                                value: typeof win32GlobalHotkeys !== "undefined" ? win32GlobalHotkeys.enabled : true
                            }
                            onToggled: {
                                if (typeof win32GlobalHotkeys !== "undefined") {
                                    win32GlobalHotkeys.enabled = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: win32HotkeysEnabledCb.leftPadding
                                y: win32HotkeysEnabledCb.height / 2 - height / 2
                                radius: 4
                                color: win32HotkeysEnabledCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: win32HotkeysEnabledCb.checked ? "#A855F7" : (win32HotkeysEnabledCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: win32HotkeysEnabledCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: win32HotkeysEnabledCb.indicator.width + win32HotkeysEnabledCb.spacing
                                text: qsTr("Enable global hotkeys while Caster Soundboard is unfocused or minimized")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: 28
                            text: qsTr("Uses a non-blocking Windows keyboard hook so keys continue passing through to your game or app while triggering sound tiles, Panic Stop, Ducking, and Mute Hotkeys. Synthetic Push-to-Talk keys are automatically filtered to prevent feedback loops. Note: Windows UIPI blocks global hooks inside apps running as Administrator unless Caster Soundboard is also run elevated.")
                            color: "#8E96A0"
                            font.pointSize: 8.5
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Wayland Global Shortcuts (XDG Desktop Portal)
                Rectangle {
                    visible: Qt.platform.os !== "windows"
                    Layout.fillWidth: true
                    implicitHeight: waylandShortcutsCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: (typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.isConnected) ? "#2E4F44" : "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: waylandShortcutsCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                text: qsTr("Wayland Global Shortcuts (XDG Portal)")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }

                            Rectangle {
                                property bool connected: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.isConnected
                                implicitHeight: 22
                                implicitWidth: waylandStatusText.implicitWidth + 16
                                radius: 11
                                color: connected ? "#14352A" : "#282C32"
                                border.color: connected ? "#10B981" : "#454B54"
                                border.width: 1

                                Text {
                                    id: waylandStatusText
                                    anchors.centerIn: parent
                                    text: typeof waylandGlobalShortcuts !== "undefined" ? waylandGlobalShortcuts.statusText : qsTr("Unavailable")
                                    color: parent.connected ? "#34D399" : "#9CA3AF"
                                    font.bold: true
                                    font.pointSize: 8.5
                                }
                            }

                            Item { Layout.fillWidth: true }

                            Button {
                                text: qsTr("? How It Works")
                                Layout.preferredHeight: 28
                                implicitWidth: wlHelpBtnText.implicitWidth + 20
                                background: Rectangle {
                                    color: parent.hovered ? "#3A2654" : "#281D38"
                                    radius: 6
                                    border.color: parent.hovered ? "#A855F7" : "#6D28D9"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: wlHelpBtnText
                                    text: parent.text
                                    color: "#D8B4FE"
                                    font.bold: true
                                    font.pointSize: 8.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: root.openWaylandShortcutsDocsRequested()
                            }
                        }

                        Text {
                            text: qsTr("Trigger sounds, Panic Stop, and Ducking globally while unfocused on Wayland (KDE Plasma, GNOME 48+, Hyprland). Sync registers your tiles and controls with your desktop's Shortcuts settings so you can bind keys like F13–F24.")
                            color: "#AAAAAA"
                            font.pointSize: 9.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        // Action Buttons Row
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Button {
                                text: qsTr("Sync Shortcuts with Desktop")
                                enabled: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.isConnected
                                Layout.preferredHeight: 34
                                implicitWidth: syncBtnText.implicitWidth + 28
                                background: Rectangle {
                                    color: !parent.enabled ? "#2B2F36" : (parent.hovered ? "#9D3BF0" : "#8E2DE2")
                                    radius: 6
                                }
                                contentItem: Text {
                                    id: syncBtnText
                                    text: parent.text
                                    color: parent.enabled ? "#FFFFFF" : "#6B7280"
                                    font.bold: true
                                    font.pointSize: 9.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (typeof waylandGlobalShortcuts !== "undefined") {
                                        waylandGlobalShortcuts.syncShortcuts();
                                    }
                                }
                            }

                            Button {
                                text: qsTr("Configure in System")
                                enabled: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.isConnected
                                visible: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.canConfigure
                                Layout.preferredHeight: 34
                                implicitWidth: cfgBtnText.implicitWidth + 24
                                background: Rectangle {
                                    color: !parent.enabled ? "#24272C" : (parent.hovered ? "#383E46" : "#282C32")
                                    radius: 6
                                    border.color: parent.enabled ? "#4A525D" : "#33373B"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: cfgBtnText
                                    text: parent.text
                                    color: parent.enabled ? "#FFFFFF" : "#6B7280"
                                    font.bold: true
                                    font.pointSize: 9.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (typeof waylandGlobalShortcuts !== "undefined") {
                                        waylandGlobalShortcuts.openSystemConfiguration();
                                    }
                                }
                            }

                            Button {
                                text: qsTr("Refresh")
                                enabled: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.isAvailable
                                Layout.preferredHeight: 34
                                implicitWidth: refBtnText.implicitWidth + 20
                                background: Rectangle {
                                    color: !parent.enabled ? "#24272C" : (parent.hovered ? "#383E46" : "#282C32")
                                    radius: 6
                                    border.color: parent.enabled ? "#4A525D" : "#33373B"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: refBtnText
                                    text: parent.text
                                    color: parent.enabled ? "#CCCCCC" : "#6B7280"
                                    font.bold: true
                                    font.pointSize: 9
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (typeof waylandGlobalShortcuts !== "undefined") {
                                        waylandGlobalShortcuts.refreshShortcuts();
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        // Optional Active-Bank Slots toggle
                        CheckBox {
                            id: exposeBankSlotsCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            checked: typeof waylandGlobalShortcuts !== "undefined" ? waylandGlobalShortcuts.exposeBankSlots : false
                            onToggled: {
                                if (typeof waylandGlobalShortcuts !== "undefined") {
                                    waylandGlobalShortcuts.exposeBankSlots = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: exposeBankSlotsCb.leftPadding
                                y: exposeBankSlotsCb.height / 2 - height / 2
                                radius: 4
                                color: exposeBankSlotsCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: exposeBankSlotsCb.checked ? "#A855F7" : (exposeBankSlotsCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: exposeBankSlotsCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: exposeBankSlotsCb.indicator.width + exposeBankSlotsCb.spacing
                                text: qsTr("Expose 12 reusable Active-Tab Slots (Tile 1–12) so keys like F13–F24 follow your active tab in Bank Mode")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        // Auto-sync global shortcuts on startup and project load (defaults on for Hyprland)
                        CheckBox {
                            id: autoSyncShortcutsCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            checked: typeof waylandGlobalShortcuts !== "undefined" ? waylandGlobalShortcuts.autoSyncOnLoad : false
                            onToggled: {
                                if (typeof waylandGlobalShortcuts !== "undefined") {
                                    waylandGlobalShortcuts.autoSyncOnLoad = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: autoSyncShortcutsCb.leftPadding
                                y: autoSyncShortcutsCb.height / 2 - height / 2
                                radius: 4
                                color: autoSyncShortcutsCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: autoSyncShortcutsCb.checked ? "#A855F7" : (autoSyncShortcutsCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: autoSyncShortcutsCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: autoSyncShortcutsCb.indicator.width + autoSyncShortcutsCb.spacing
                                text: qsTr("Automatically sync shortcuts with the desktop on startup and project load (recommended for Hyprland)")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        // Wayland Opt-In Activation Tip
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: waylandTipRow.implicitHeight + 16
                            Layout.preferredHeight: implicitHeight
                            radius: 6
                            color: "#1B222C"
                            border.color: "#2B3B52"
                            border.width: 1

                            RowLayout {
                                id: waylandTipRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 10

                                Rectangle {
                                    Layout.preferredWidth: 34
                                    Layout.preferredHeight: 20
                                    Layout.alignment: Qt.AlignTop
                                    Layout.topMargin: 1
                                    radius: 4
                                    color: "#1E3A5F"
                                    border.color: "#3B82F6"
                                    border.width: 1

                                    Text {
                                        anchors.centerIn: parent
                                        text: qsTr("TIP")
                                        color: "#93C5FD"
                                        font.bold: true
                                        font.pointSize: 7.5
                                    }
                                }

                                Text {
                                    text: qsTr("For security, Wayland registers newly synced shortcuts disabled by default. Tick the checkbox or assign keys once in the system dialog (or System Settings → Keyboard → Shortcuts → Applications → Caster Soundboard) to activate them — your bindings are saved automatically across restarts.")
                                    color: "#B6C2D2"
                                    font.pointSize: 8.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        // Last Error Alert (only visible if portal returned an error)
                        Text {
                            visible: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.lastError.length > 0
                            text: typeof waylandGlobalShortcuts !== "undefined" ? qsTr("Portal notice: %1").arg(waylandGlobalShortcuts.lastError) : ""
                            color: "#F59E0B"
                            font.pointSize: 8.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        // PTT Key Overlap Warning (only visible when an active PTT key collides with a bound Wayland shortcut)
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: pttConflictCol.implicitHeight + 16
                            Layout.preferredHeight: implicitHeight
                            radius: 6
                            color: "#2C2214"
                            border.color: "#F59E0B"
                            border.width: 1
                            visible: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.pttConflicts.length > 0

                            ColumnLayout {
                                id: pttConflictCol
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 4

                                Text {
                                    text: qsTr("PTT Key Conflict Detected")
                                    color: "#FBBF24"
                                    font.bold: true
                                    font.pointSize: 9
                                }

                                Repeater {
                                    model: typeof waylandGlobalShortcuts !== "undefined" ? waylandGlobalShortcuts.pttConflicts : []
                                    delegate: Text {
                                        text: "• " + modelData
                                        color: "#FDE68A"
                                        font.pointSize: 8.5
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }

                        // Active Compositor Bindings Preview
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: boundListCol.implicitHeight + 20
                            Layout.preferredHeight: implicitHeight
                            radius: 6
                            color: "#181A1D"
                            border.color: "#33383E"
                            border.width: 1
                            visible: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.isConnected

                            ColumnLayout {
                                id: boundListCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        text: typeof waylandGlobalShortcuts !== "undefined"
                                              ? qsTr("Compositor-Registered Global Shortcuts (%1)").arg(waylandGlobalShortcuts.boundShortcutCount)
                                              : ""
                                        color: "#C084FC"
                                        font.bold: true
                                        font.pointSize: 9
                                        Layout.fillWidth: true
                                    }

                                    Text {
                                        visible: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.lastRefreshedText.length > 0
                                        text: typeof waylandGlobalShortcuts !== "undefined" ? waylandGlobalShortcuts.lastRefreshedText : ""
                                        color: "#6B7280"
                                        font.pointSize: 8
                                    }
                                }

                                Text {
                                    visible: typeof waylandGlobalShortcuts !== "undefined" && waylandGlobalShortcuts.boundShortcutCount === 0
                                    text: qsTr("No shortcuts registered with the desktop yet. Click \"Sync Shortcuts with Desktop\" to register them.")
                                    color: "#7E8590"
                                    font.pointSize: 8.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                Repeater {
                                    model: typeof waylandGlobalShortcuts !== "undefined" ? waylandGlobalShortcuts.boundShortcuts : []
                                    delegate: RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Text {
                                            text: modelData.description || modelData.id
                                            color: "#E5E7EB"
                                            font.pointSize: 9
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                        }

                                        Rectangle {
                                            implicitHeight: 22
                                            implicitWidth: Math.max(54, portalTrigText.implicitWidth + 14)
                                            radius: 4
                                            color: "#222528"
                                            border.color: (modelData.trigger && modelData.trigger.length > 0) ? "#10B981" : "#3A3F47"
                                            border.width: 1

                                            Text {
                                                id: portalTrigText
                                                anchors.centerIn: parent
                                                text: (modelData.trigger && modelData.trigger.length > 0) ? modelData.trigger : qsTr("Unbound")
                                                color: (modelData.trigger && modelData.trigger.length > 0) ? "#34D399" : "#6B7280"
                                                font.bold: modelData.trigger && modelData.trigger.length > 0
                                                font.pointSize: 8.5
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Global & Top Bar Action Shortcuts Setting
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: shortcutsCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    component ShortcutRow : RowLayout {
                        id: sr
                        property string iconSource: ""
                        property string iconColor: "#2C353D"
                        property string iconText: ""
                        property string title: ""
                        property string subtitle: ""
                        property string hotkey: ""
                        property string actionKey: ""
                        signal clearRequested()

                        Layout.fillWidth: true
                        spacing: 12

                        Rectangle {
                            width: 28
                            height: 28
                            radius: 4
                            color: sr.iconColor

                            Image {
                                anchors.centerIn: parent
                                source: sr.iconSource
                                sourceSize: Qt.size(16, 16)
                                fillMode: Image.PreserveAspectFit
                                visible: sr.iconSource.length > 0
                            }

                            Text {
                                anchors.centerIn: parent
                                text: sr.iconText
                                font.pixelSize: 13
                                visible: sr.iconText.length > 0
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: sr.title
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 10
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Text {
                                text: sr.subtitle
                                color: "#888888"
                                font.pointSize: 8.5
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                            }
                        }

                        // Shortcut Badge
                        Rectangle {
                            Layout.preferredHeight: 30
                            Layout.preferredWidth: Math.max(70, badgeText.implicitWidth + 20)
                            radius: 6
                            color: "#16181B"
                            border.color: (sr.hotkey && sr.hotkey.length > 0) ? "#8E2DE2" : "#33373B"
                            border.width: 1

                            Text {
                                id: badgeText
                                anchors.centerIn: parent
                                text: (sr.hotkey && sr.hotkey.length > 0) ? sr.hotkey : qsTr("None")
                                color: (sr.hotkey && sr.hotkey.length > 0) ? "#FFFFFF" : "#777777"
                                font.bold: (sr.hotkey && sr.hotkey.length > 0)
                                font.pointSize: 9.5
                            }
                        }

                        Button {
                            text: qsTr("Change")
                            Layout.preferredHeight: 32
                            Layout.preferredWidth: 70
                            background: Rectangle {
                                color: parent.hovered ? "#9D3BF0" : "#8E2DE2"
                                radius: 5
                            }
                            contentItem: Text {
                                text: parent.text
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 9
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: root.actionHotkeyPromptRequested(sr.actionKey)
                        }

                        Button {
                            text: qsTr("Clear")
                            Layout.preferredHeight: 32
                            Layout.preferredWidth: 60
                            visible: sr.hotkey && sr.hotkey.length > 0
                            background: Rectangle {
                                color: parent.hovered ? "#3E1E22" : "#2A181A"
                                radius: 5
                                border.color: "#8B2635"
                                border.width: 1
                            }
                            contentItem: Text {
                                text: parent.text
                                color: "#FF8A96"
                                font.bold: true
                                font.pointSize: 9
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: sr.clearRequested()
                        }
                    }

                    ColumnLayout {
                        id: shortcutsCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Text {
                            text: qsTr("Global & Top Bar Action Shortcuts")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 12
                        }

                        Text {
                            text: qsTr("Configure keyboard shortcuts for top bar actions, project management, soundboard tabs, and live production controls.")
                            color: "#AAAAAA"
                            font.pointSize: 9.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        // --- Production & Audio Controls ---
                        Text {
                            text: qsTr("Production & Audio Controls")
                            color: "#C084FC"
                            font.bold: true
                            font.pointSize: 9.5
                            Layout.topMargin: 4
                        }

                        ShortcutRow {
                            iconSource: "../icons/stopAll.png"
                            iconColor: "#962D22"
                            title: qsTr("Stop All Sounds (Panic Button)")
                            subtitle: qsTr("Immediately halts playback of all active sounds on every tab.")
                            hotkey: typeof projectController !== "undefined" ? projectController.stopAllHotkey : ""
                            actionKey: "stopAll"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.stopAllHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconSource: "../icons/duck.png"
                            iconColor: "#F39C12"
                            title: qsTr("Toggle Audio Ducking")
                            subtitle: qsTr("Ducks playing sound volume down to the configured attenuation ratio.")
                            hotkey: typeof projectController !== "undefined" ? projectController.duckingHotkey : ""
                            actionKey: "ducking"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.duckingHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconSource: "../icons/Key.png"
                            iconColor: "#2C353D"
                            title: qsTr("Toggle Hotkey Listening (Mute Mode)")
                            subtitle: qsTr("Temporarily mutes/unmutes sound tile shortcuts while typing notes or chat.")
                            hotkey: typeof projectController !== "undefined" ? projectController.muteHotkeysHotkey : ""
                            actionKey: "muteHotkeys"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.muteHotkeysHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconText: "🎙️"
                            iconColor: "#2F2344"
                            title: qsTr("Configure Push-to-Talk (PTT)")
                            subtitle: qsTr("Opens the Push-to-Talk and microphone automation dialog.")
                            hotkey: typeof projectController !== "undefined" ? projectController.pttDialogHotkey : ""
                            actionKey: "pttDialog"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.pttDialogHotkey = "";
                            }
                        }

                        // --- Soundboard Tab Controls ---
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                            Layout.topMargin: 4
                            Layout.bottomMargin: 2
                        }

                        Text {
                            text: qsTr("Soundboard Tab Controls")
                            color: "#C084FC"
                            font.bold: true
                            font.pointSize: 9.5
                        }

                        ShortcutRow {
                            iconSource: "../icons/newTab.png"
                            iconColor: "#2C353D"
                            title: qsTr("Add Soundboard Tab")
                            subtitle: qsTr("Creates a new soundboard bank tab in the current workspace.")
                            hotkey: typeof projectController !== "undefined" ? projectController.newTabHotkey : ""
                            actionKey: "newTab"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.newTabHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconSource: "../icons/import_directory.png"
                            iconColor: "#2C2340"
                            title: qsTr("Import Directory as Soundboard")
                            subtitle: qsTr("Discovers audio files in a folder and creates a populated soundboard tab.")
                            hotkey: typeof projectController !== "undefined" ? projectController.importDirectoryHotkey : ""
                            actionKey: "importDirectory"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.importDirectoryHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconSource: "../icons/rename.png"
                            iconColor: "#2C353D"
                            title: qsTr("Rename Current Tab")
                            subtitle: qsTr("Opens the prompt to rename the currently active soundboard tab.")
                            hotkey: typeof projectController !== "undefined" ? projectController.renameTabHotkey : ""
                            actionKey: "renameTab"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.renameTabHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconText: "🔍"
                            iconColor: "#2F2344"
                            title: qsTr("Filter / Search Sound Tiles")
                            subtitle: qsTr("Opens the instant search bar to filter sound tiles on the active tab.")
                            hotkey: typeof projectController !== "undefined" ? projectController.searchHotkey : ""
                            actionKey: "search"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.searchHotkey = "";
                            }
                        }

                        // --- Project & File Controls ---
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                            Layout.topMargin: 4
                            Layout.bottomMargin: 2
                        }

                        Text {
                            text: qsTr("Project & File Controls")
                            color: "#C084FC"
                            font.bold: true
                            font.pointSize: 9.5
                        }

                        ShortcutRow {
                            iconSource: "../icons/open.png"
                            iconColor: "#2C353D"
                            title: qsTr("Open Project")
                            subtitle: qsTr("Opens an existing .caster project file from disk.")
                            hotkey: typeof projectController !== "undefined" ? projectController.openProjectHotkey : ""
                            actionKey: "openProject"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.openProjectHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconSource: "../icons/save.png"
                            iconColor: "#2C353D"
                            title: qsTr("Save Project")
                            subtitle: qsTr("Saves the active soundboard project to disk.")
                            hotkey: typeof projectController !== "undefined" ? projectController.saveProjectHotkey : ""
                            actionKey: "saveProject"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.saveProjectHotkey = "";
                            }
                        }

                        ShortcutRow {
                            iconSource: "../icons/save_as.png"
                            iconColor: "#2C353D"
                            title: qsTr("Save Project As...")
                            subtitle: qsTr("Saves the current soundboard project under a new file path.")
                            hotkey: typeof projectController !== "undefined" ? projectController.saveAsProjectHotkey : ""
                            actionKey: "saveAsProject"
                            onClearRequested: {
                                if (typeof projectController !== "undefined") projectController.saveAsProjectHotkey = "";
                            }
                        }
                    }
                }

                // Web Remote Control Server Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: webCol.implicitHeight + 32
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: webCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 14

                        RowLayout {
                            spacing: 12
                            Layout.fillWidth: true

                            Rectangle {
                                width: 14
                                height: 14
                                radius: 7
                                color: (typeof webRemoteController !== "undefined" && webRemoteController.isRunning) ? "#2ECC71" : "#7E8590"
                            }

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Text {
                                    text: qsTr("Web Remote Control Server")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 13
                                }
                                Text {
                                    text: (typeof webRemoteController !== "undefined" && webRemoteController.isRunning)
                                          ? qsTr("Active on %1 (%2 connected)").arg(webRemoteController.localUrl).arg(webRemoteController.connectedClients)
                                          : qsTr("Control soundboards, ducking, and panic-stop from any smartphone, tablet, or browser.")
                                    color: (typeof webRemoteController !== "undefined" && webRemoteController.isRunning) ? "#4EBA6F" : "#888888"
                                    font.pointSize: 9.5
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            Button {
                                text: (typeof webRemoteController !== "undefined" && webRemoteController.isRunning) ? qsTr("Stop Server") : qsTr("Start Server")
                                Layout.preferredHeight: 36
                                Layout.preferredWidth: 120
                                background: Rectangle {
                                    color: (typeof webRemoteController !== "undefined" && webRemoteController.isRunning) ? "#8B2635" : "#8E2DE2"
                                    radius: 6
                                }
                                contentItem: Text {
                                    text: parent.text
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 9.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (typeof webRemoteController !== "undefined") {
                                        webRemoteController.toggleServer();
                                    }
                                }
                            }
                        }

                        // URL list & quick copy when running
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            radius: 6
                            color: "#181A1D"
                            border.color: "#33383E"
                            visible: typeof webRemoteController !== "undefined" && webRemoteController.isRunning

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 10

                                Text {
                                    text: qsTr("Connect browser to:")
                                    color: "#AAAAAA"
                                    font.pointSize: 9
                                }

                                Text {
                                    text: (typeof webRemoteController !== "undefined" && webRemoteController.availableUrls.length > 0)
                                          ? webRemoteController.availableUrls[0] : (typeof webRemoteController !== "undefined" ? webRemoteController.localUrl : "")
                                    color: "#00D2FF"
                                    font.bold: true
                                    font.family: "Monospace"
                                    font.pointSize: 9.5
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }

                                Button {
                                    text: qsTr("Copy URL")
                                    Layout.preferredHeight: 28
                                    Layout.preferredWidth: 76
                                    onClicked: {
                                        if (typeof projectController !== "undefined" && typeof webRemoteController !== "undefined") {
                                            var url = webRemoteController.availableUrls.length > 0 ? webRemoteController.availableUrls[0] : webRemoteController.localUrl;
                                            projectController.copyToClipboard(url);
                                        }
                                    }
                                    background: Rectangle {
                                        color: parent.hovered ? "#383E44" : "#282C32"
                                        radius: 4
                                        border.color: "#4A525D"
                                        border.width: 1
                                    }
                                    contentItem: Text {
                                        text: parent.text
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 8.5
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }

                        // Form grid: Port, Bind Address, User, Password
                        GridLayout {
                            columns: 4
                            columnSpacing: 14
                            rowSpacing: 8
                            Layout.fillWidth: true

                            Text {
                                text: qsTr("Port:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                            }
                            DarkTextField {
                                text: typeof webRemoteController !== "undefined" ? String(webRemoteController.port) : "5052"
                                Layout.preferredWidth: 100
                                enabled: typeof webRemoteController !== "undefined" && !webRemoteController.isRunning
                                onEditingFinished: {
                                    if (typeof webRemoteController !== "undefined") {
                                        var p = parseInt(text);
                                        if (!isNaN(p)) webRemoteController.port = p;
                                    }
                                }
                            }

                            Text {
                                text: qsTr("Bind Address:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                            }
                            DarkTextField {
                                text: typeof webRemoteController !== "undefined" ? webRemoteController.bindAddress : "0.0.0.0"
                                Layout.fillWidth: true
                                enabled: typeof webRemoteController !== "undefined" && !webRemoteController.isRunning
                                onEditingFinished: {
                                    if (typeof webRemoteController !== "undefined") {
                                        webRemoteController.bindAddress = text.trim();
                                    }
                                }
                            }

                            Text {
                                text: qsTr("Username:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                            }
                            DarkTextField {
                                text: typeof webRemoteController !== "undefined" ? webRemoteController.username : "caster"
                                Layout.preferredWidth: 140
                                onEditingFinished: {
                                    if (typeof webRemoteController !== "undefined") {
                                        webRemoteController.username = text.trim();
                                    }
                                }
                            }

                            Text {
                                text: qsTr("Password:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                            }
                            DarkTextField {
                                text: typeof webRemoteController !== "undefined" ? webRemoteController.password : "caster"
                                Layout.fillWidth: true
                                onEditingFinished: {
                                    if (typeof webRemoteController !== "undefined") {
                                        webRemoteController.password = text;
                                    }
                                }
                            }
                        }

                        // Auto-start Checkbox
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            CheckBox {
                                id: autoStartWebCb
                                Layout.fillWidth: true
                                leftPadding: 0
                                rightPadding: 0
                                topPadding: 2
                                bottomPadding: 2
                                spacing: 10
                                text: qsTr("Automatically start Web Remote Server on application startup")
                                checked: typeof webRemoteController !== "undefined" ? webRemoteController.autoStart : false
                                onToggled: {
                                    if (typeof webRemoteController !== "undefined") {
                                        webRemoteController.autoStart = checked;
                                    }
                                }
                                indicator: Rectangle {
                                    implicitWidth: 18
                                    implicitHeight: 18
                                    x: autoStartWebCb.leftPadding
                                    y: autoStartWebCb.height / 2 - height / 2
                                    radius: 4
                                    color: autoStartWebCb.checked ? "#8E2DE2" : "#181A1D"
                                    border.color: autoStartWebCb.checked ? "#A855F7" : (autoStartWebCb.hovered ? "#6B7280" : "#454B54")
                                    border.width: 1.5

                                    Text {
                                        anchors.centerIn: parent
                                        text: "✓"
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pixelSize: 12
                                        visible: autoStartWebCb.checked
                                    }
                                }
                                contentItem: Text {
                                    leftPadding: autoStartWebCb.indicator.width + autoStartWebCb.spacing
                                    text: autoStartWebCb.text
                                    color: "#CCCCCC"
                                    font.pointSize: 9.5
                                    wrapMode: Text.WordWrap
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }
                }

                // Model Context Protocol (MCP) Server Setting
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: mcpContentCol.implicitHeight + 32
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: mcpContentCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 14

                        RowLayout {
                            spacing: 12
                            Layout.fillWidth: true

                            Rectangle {
                                width: 14
                                height: 14
                                radius: 7
                                color: (typeof mcpServerController !== "undefined" && mcpServerController.isRunning) ? "#2ECC71" : "#7E8590"
                            }

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Text {
                                    text: qsTr("Model Context Protocol (MCP) AI Server")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 13
                                }
                                Text {
                                    text: (typeof mcpServerController !== "undefined" && mcpServerController.isRunning)
                                          ? qsTr("Active on %1 (%2 client%3 connected &bull; %4 tool calls)")
                                                .arg(mcpServerController.sseUrl)
                                                .arg(mcpServerController.connectedClients)
                                                .arg(mcpServerController.connectedClients === 1 ? "" : "s")
                                                .arg(mcpServerController.toolInvocationsCount)
                                          : qsTr("Exposes native AI tools for Antigravity, Claude Desktop, Cursor, and LLM assistants.")
                                    color: (typeof mcpServerController !== "undefined" && mcpServerController.isRunning) ? "#4EBA6F" : "#888888"
                                    font.pointSize: 9.5
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            Button {
                                text: (typeof mcpServerController !== "undefined" && mcpServerController.isRunning) ? qsTr("Stop Server") : qsTr("Start Server")
                                Layout.preferredHeight: 36
                                Layout.preferredWidth: 120
                                background: Rectangle {
                                    color: (typeof mcpServerController !== "undefined" && mcpServerController.isRunning) ? "#8B2635" : "#8E2DE2"
                                    radius: 6
                                }
                                contentItem: Text {
                                    text: parent.text
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 9.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (typeof mcpServerController !== "undefined") {
                                        mcpServerController.toggleServer();
                                    }
                                }
                            }
                        }

                        // SSE Endpoint box & Quick Copy
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            radius: 6
                            color: "#181A1D"
                            border.color: "#33383E"
                            visible: typeof mcpServerController !== "undefined" && mcpServerController.isRunning

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 10

                                Text {
                                    text: qsTr("SSE Endpoint:")
                                    color: "#AAAAAA"
                                    font.pointSize: 9
                                }

                                Text {
                                    text: typeof mcpServerController !== "undefined" ? mcpServerController.sseUrl : ""
                                    color: "#10B981"
                                    font.bold: true
                                    font.family: "Monospace"
                                    font.pointSize: 9.5
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }

                                Button {
                                    text: qsTr("Copy SSE URL")
                                    Layout.preferredHeight: 28
                                    Layout.preferredWidth: 96
                                    onClicked: {
                                        if (typeof projectController !== "undefined" && typeof mcpServerController !== "undefined") {
                                            projectController.copyToClipboard(mcpServerController.sseUrl);
                                        }
                                    }
                                    background: Rectangle {
                                        color: parent.hovered ? "#383E44" : "#282C32"
                                        radius: 4
                                        border.color: "#4A525D"
                                        border.width: 1
                                    }
                                    contentItem: Text {
                                        text: parent.text
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 8.5
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }

                        // Port & Bind Address inputs
                        GridLayout {
                            columns: 4
                            columnSpacing: 14
                            rowSpacing: 8
                            Layout.fillWidth: true

                            Text {
                                text: qsTr("Port:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                            }
                            DarkTextField {
                                text: typeof mcpServerController !== "undefined" ? String(mcpServerController.port) : "5055"
                                Layout.preferredWidth: 100
                                enabled: typeof mcpServerController !== "undefined" && !mcpServerController.isRunning
                                onEditingFinished: {
                                    if (typeof mcpServerController !== "undefined") {
                                        var p = parseInt(text);
                                        if (!isNaN(p)) mcpServerController.port = p;
                                    }
                                }
                            }

                            Text {
                                text: qsTr("Bind Address:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                            }
                            DarkTextField {
                                text: typeof mcpServerController !== "undefined" ? mcpServerController.bindAddress : "127.0.0.1"
                                Layout.fillWidth: true
                                enabled: typeof mcpServerController !== "undefined" && !mcpServerController.isRunning
                                onEditingFinished: {
                                    if (typeof mcpServerController !== "undefined") {
                                        mcpServerController.bindAddress = text.trim();
                                    }
                                }
                            }
                        }

                        // Last tool invoked indicator
                        RowLayout {
                            spacing: 8
                            visible: typeof mcpServerController !== "undefined" && mcpServerController.toolInvocationsCount > 0

                            Text {
                                text: qsTr("Last Invoked Tool:")
                                color: "#8E96A0"
                                font.pointSize: 9
                            }
                            Rectangle {
                                color: "#338E2DE2"
                                border.color: "#8E2DE2"
                                radius: 4
                                implicitHeight: 22
                                implicitWidth: toolLabel.implicitWidth + 12

                                Text {
                                    id: toolLabel
                                    anchors.centerIn: parent
                                    text: typeof mcpServerController !== "undefined" ? mcpServerController.lastInvokedTool : ""
                                    color: "#D8B4FE"
                                    font.bold: true
                                    font.family: "Monospace"
                                    font.pointSize: 9
                                }
                            }
                        }

                        // Auto-start Checkbox
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            CheckBox {
                                id: autoStartMcpCb
                                Layout.fillWidth: true
                                leftPadding: 0
                                rightPadding: 0
                                topPadding: 2
                                bottomPadding: 2
                                spacing: 10
                                text: qsTr("Automatically start MCP Server on application startup")
                                checked: typeof mcpServerController !== "undefined" ? mcpServerController.autoStart : false
                                onToggled: {
                                    if (typeof mcpServerController !== "undefined") {
                                        mcpServerController.autoStart = checked;
                                    }
                                }
                                indicator: Rectangle {
                                    implicitWidth: 18
                                    implicitHeight: 18
                                    x: autoStartMcpCb.leftPadding
                                    y: autoStartMcpCb.height / 2 - height / 2
                                    radius: 4
                                    color: autoStartMcpCb.checked ? "#8E2DE2" : "#181A1D"
                                    border.color: autoStartMcpCb.checked ? "#A855F7" : (autoStartMcpCb.hovered ? "#6B7280" : "#454B54")
                                    border.width: 1.5

                                    Text {
                                        anchors.centerIn: parent
                                        text: "✓"
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pixelSize: 12
                                        visible: autoStartMcpCb.checked
                                    }
                                }
                                contentItem: Text {
                                    leftPadding: autoStartMcpCb.indicator.width + autoStartMcpCb.spacing
                                    text: autoStartMcpCb.text
                                    color: "#CCCCCC"
                                    font.pointSize: 9.5
                                    wrapMode: Text.WordWrap
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }
                }

                // Desktop & System Tray
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: trayCol.implicitHeight + 32
                    Layout.preferredHeight: implicitHeight
                    color: "#222528"
                    radius: 8
                    border.color: (typeof systemTrayController !== "undefined" && systemTrayController.isAvailable && systemTrayController.trayEnabled) ? "#2E4F44" : "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: trayCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                text: qsTr("Desktop & System Tray")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }

                            Rectangle {
                                property bool active: typeof systemTrayController !== "undefined" && systemTrayController.isAvailable && systemTrayController.trayEnabled
                                implicitHeight: 22
                                implicitWidth: trayStatusTxt.implicitWidth + 16
                                radius: 11
                                color: active ? "#113A2A" : "#282C32"
                                border.color: active ? "#10B981" : "#454B54"
                                border.width: 1

                                Text {
                                    id: trayStatusTxt
                                    anchors.centerIn: parent
                                    text: parent.active ? qsTr("Tray Active") : qsTr("Unavailable / Off")
                                    color: parent.active ? "#A7F3D0" : "#9AA0A6"
                                    font.pointSize: 8.5
                                    font.bold: true
                                }
                            }
                        }

                        Text {
                            text: Qt.platform.os === "windows"
                                  ? qsTr("Expose quick controls (Show/Hide Window, Stop All, Ducking, Mute Hotkeys) in your native Windows system tray.")
                                  : qsTr("Expose quick controls (Show/Hide Window, Stop All, Ducking, Mute Hotkeys) in your desktop panel via native StatusNotifierItem D-Bus.")
                            color: "#AAAAAA"
                            font.pointSize: 9.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        CheckBox {
                            id: trayEnabledCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: trayEnabledCb
                                property: "checked"
                                value: typeof systemTrayController !== "undefined" ? systemTrayController.trayEnabled : true
                            }
                            onToggled: {
                                if (typeof systemTrayController !== "undefined") {
                                    systemTrayController.trayEnabled = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: trayEnabledCb.leftPadding
                                y: trayEnabledCb.height / 2 - height / 2
                                radius: 4
                                color: trayEnabledCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: trayEnabledCb.checked ? "#A855F7" : (trayEnabledCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: trayEnabledCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: trayEnabledCb.indicator.width + trayEnabledCb.spacing
                                text: qsTr("Show system tray icon")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        CheckBox {
                            id: closeToTrayCb
                            Layout.fillWidth: true
                            enabled: typeof systemTrayController !== "undefined" && systemTrayController.trayEnabled
                            opacity: enabled ? 1.0 : 0.45
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: closeToTrayCb
                                property: "checked"
                                value: typeof systemTrayController !== "undefined" ? systemTrayController.closeToTray : false
                            }
                            onToggled: {
                                if (typeof systemTrayController !== "undefined") {
                                    systemTrayController.closeToTray = checked;
                                }
                            }
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: closeToTrayCb.leftPadding
                                y: closeToTrayCb.height / 2 - height / 2
                                radius: 4
                                color: closeToTrayCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: closeToTrayCb.checked ? "#A855F7" : (closeToTrayCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: closeToTrayCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: closeToTrayCb.indicator.width + closeToTrayCb.spacing
                                text: qsTr("Minimize to system tray when closing window (keeps audio & hotkeys running)")
                                color: "#CCCCCC"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }

                // About card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 120
                    color: "#222528"
                    radius: 8
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 6

                        Text {
                            text: qsTr("About Caster Soundboard")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 12
                        }
                        Text {
                            text: qsTr("An open-source hotkeyed soundboard engineered for live broadcasting, podcasting, gaming, and theater productions.")
                            color: "#AAAAAA"
                            font.pointSize: 10
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        Text {
                            text: qsTr("Licensed under GNU Lesser General Public License (LGPL v3).")
                            color: "#666666"
                            font.pointSize: 9
                        }
                    }
                }
            }
        }
    }
}
