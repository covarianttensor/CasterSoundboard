import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: root

    signal openDocumentationRequested()

    property var sysInfo: (typeof projectController !== "undefined" && projectController.systemDiagnostics)
                          ? projectController.systemDiagnostics(false) : ({})

    function calculateTotalTiles() {
        if (typeof projectController === "undefined" || !projectController.tabModel) return 0;
        var total = 0;
        for (var i = 0; i < projectController.tabModel.count; ++i) {
            var g = projectController.tabModel.gridModelAt(i);
            if (g) total += g.count;
        }
        return total;
    }

    function generateDiagnosticReport() {
        var lines = [];
        var diag = (typeof projectController !== "undefined" && projectController.systemDiagnostics)
                   ? projectController.systemDiagnostics(true) : root.sysInfo;
        root.sysInfo = diag;

        var verStr = (typeof projectController !== "undefined" && projectController.appVersion) ? projectController.appVersion : (Qt.application.version || "2.0.0");
        var pkgFmt = diag.packageFormat || "Native";
        var qtRt = diag.qtRuntimeVersion || "6.x";
        var qtBuild = diag.qtBuildVersion || qtRt;
        var distro = diag.distro || "Linux";
        var kernel = diag.kernel || "Unknown";
        var arch = diag.arch || "Unknown";
        var de = diag.desktopEnvironment || "Unknown";
        var displaySrv = diag.displayServer || "Unknown";
        var audioSrv = diag.audioServer || "Unknown";
        var pactlSt = diag.pactlStatus || "Unknown";
        var ffmpegSt = diag.ffmpegStatus || "Unknown";

        lines.push("### Caster Soundboard Diagnostic Report");
        lines.push("- **Application Version:** " + verStr + " (" + pkgFmt + ")");
        lines.push("- **Qt / Core:** Qt " + qtRt + " (built with " + qtBuild + ") · C++17");
        lines.push("- **OS / Distro:** " + distro + " · Kernel " + kernel + " (" + arch + ")");
        lines.push("- **Desktop Environment:** " + de);
        lines.push("- **Display Server:** " + displaySrv);
        lines.push("- **Audio Server:** " + audioSrv + " · pactl: " + pactlSt + " · FFmpeg: " + ffmpegSt);
        if (diag.videoDecoder && diag.videoDecoder.length > 0) {
            lines.push("- **Video Decoding:** " + diag.videoDecoder);
        }

        var routingState = "Inactive";
        var virtMic = "Caster Soundboard Mic";
        if (typeof audioRoutingController !== "undefined") {
            routingState = audioRoutingController.isRouting ? "Active" : "Inactive";
            if (audioRoutingController.virtualMicName && audioRoutingController.virtualMicName.length > 0) {
                virtMic = audioRoutingController.virtualMicName;
            }
        }
        lines.push("- **Virtual Routing:** " + routingState + " (" + virtMic + ")");
        lines.push("- **Audio Hardware Target:** " + ((typeof projectController !== "undefined" && projectController.outputDeviceName.length > 0) ? projectController.outputDeviceName : "System Default"));
        lines.push("- **Audio Ducking:** " + ((typeof projectController !== "undefined" && projectController.isDuckingActive) ? "Active" : "Idle") + " (" + ((typeof projectController !== "undefined") ? Math.round(projectController.duckingVolumeRatio * 100) + "% volume" : "25%") + ")");

        var scopeStr = (typeof projectController !== "undefined" && projectController.hotkeyScope === 1)
                       ? "All Tabs (Project-Wide)" : "Sound Banks (Tab-Scoped)";
        var muteStr = (typeof hotkeyManager !== "undefined" && hotkeyManager.isMuted) ? "Muted" : "Active";
        lines.push("- **Hotkeys:** " + scopeStr + " · " + muteStr);

        if (Qt.platform.os === "windows") {
            var winHkStr = (typeof win32GlobalHotkeys !== "undefined") ? win32GlobalHotkeys.statusText : "Unavailable";
            lines.push("- **Windows Global Hotkeys:** " + winHkStr);
        } else if (typeof waylandGlobalShortcuts !== "undefined") {
            var wlLine = waylandGlobalShortcuts.statusText
                         + " · " + waylandGlobalShortcuts.boundShortcutCount + " registered"
                         + " · Bank Slots: " + (waylandGlobalShortcuts.exposeBankSlots ? "On" : "Off")
                         + " · PTT Conflicts: " + waylandGlobalShortcuts.pttConflicts.length;
            lines.push("- **Wayland Global Shortcuts:** " + wlLine);
        } else {
            lines.push("- **Wayland Global Shortcuts:** Unavailable");
        }

        var pttCount = (typeof projectController !== "undefined" && projectController.pttController) ? projectController.pttController.count : 0;
        var pttDriverStr = (typeof projectController !== "undefined" && projectController.pttController && projectController.pttController.uinputStatus && projectController.pttController.uinputStatus.length > 0)
                           ? projectController.pttController.uinputStatus
                           : ((typeof projectController !== "undefined" && projectController.pttController && projectController.pttController.uinputAvailable) ? "Ready (/dev/uinput)" : "Fallback / User Mode");
        lines.push("- **PTT:** " + pttCount + " profile(s) · Driver: " + pttDriverStr);

        var projPath = "Unsaved Project (Memory)";
        if (typeof projectController !== "undefined" && projectController.filePath.length > 0) {
            projPath = projectController.sanitizePathForDiagnostics
                       ? projectController.sanitizePathForDiagnostics(projectController.filePath)
                       : projectController.filePath;
        }
        var projStatus = "New Project (Clean)";
        if (typeof projectController !== "undefined" && projectController.filePath.length > 0) {
            projStatus = projectController.isDirty ? "Modified *" : "Saved / Clean";
        } else if (typeof projectController !== "undefined" && projectController.isDirty) {
            projStatus = "Unsaved Changes (Memory) *";
        }
        var tabCount = (typeof projectController !== "undefined" && projectController.tabModel) ? projectController.tabModel.count : 0;
        var zoomStr = (typeof projectController !== "undefined") ? Math.round(projectController.tileScale * 100) + "%" : "100%";
        lines.push("- **Active Project:** " + projPath + " (" + projStatus + " · " + tabCount + " tab(s) · " + calculateTotalTiles() + " tile(s) · " + zoomStr + " zoom)");

        var webStr = (typeof webRemoteController !== "undefined" && webRemoteController.isRunning) ? ("Online (Port " + webRemoteController.port + ")") : "Stopped";
        var mcpStr = (typeof mcpServerController !== "undefined" && mcpServerController.isRunning) ? ("Online (Port " + mcpServerController.port + ")") : "Stopped";
        var oscStr = (typeof oscController !== "undefined" && oscController.isRunning) ? ("Listening (Port " + oscController.inboundPort + ")") : "Stopped";
        lines.push("- **Servers:** Web Remote: " + webStr + " · MCP: " + mcpStr + " · OSC: " + oscStr);
        lines.push("- **Bug Tracker & Feature Requests:** https://github.com/covarianttensor/CasterSoundboard/issues");
        return lines.join("\n");
    }

    Rectangle {
        anchors.fill: parent
        color: "#181A1B"

        Flickable {
            id: aboutFlickable
            anchors.fill: parent
            anchors.margins: 24
            contentHeight: contentCol.implicitHeight + 40
            clip: true
            flickableDirection: Flickable.VerticalFlick

            Timer {
                interval: 50
                running: typeof scrollBottomOnStart !== "undefined" && scrollBottomOnStart
                repeat: false
                onTriggered: {
                    aboutFlickable.contentY = Math.max(0, aboutFlickable.contentHeight - aboutFlickable.height);
                }
            }

            // Touch-Friendly Vertical ScrollBar
            ScrollBar.vertical: ScrollBar {
                id: aboutScrollbar
                width: 14
                policy: ScrollBar.AsNeeded
                interactive: true
                background: Rectangle {
                    color: "#16181B"
                    radius: 7
                }
                contentItem: Rectangle {
                    radius: 7
                    color: aboutScrollbar.pressed ? "#8E2DE2" : (aboutScrollbar.hovered ? "#5A6270" : "#353940")
                }
            }

            ColumnLayout {
                id: contentCol
                width: parent.width - 24
                spacing: 20

                // View Header
                RowLayout {
                    spacing: 12
                    Image {
                        source: "../icons/about.png"
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        sourceSize: Qt.size(36, 36)
                        fillMode: Image.PreserveAspectFit
                    }
                    ColumnLayout {
                        spacing: 2
                        Text {
                            text: qsTr("About & System Information")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 18
                        }
                        Text {
                            text: qsTr("Caster Soundboard %1 • Linux & Windows Touch-First Soundboard & Virtual Audio Router")
                                  .arg((typeof projectController !== "undefined" && projectController.appVersion) ? ("v" + projectController.appVersion) : (Qt.application.version ? ("v" + Qt.application.version) : "v2.0"))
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

                // 1. App Identity Hero Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: heroLayout.implicitHeight + 36
                    color: "#222528"
                    radius: 10
                    border.color: "#33373B"
                    border.width: 1

                    RowLayout {
                        id: heroLayout
                        anchors.fill: parent
                        anchors.margins: 20
                        spacing: 20

                        // App Icon with glow badge
                        Rectangle {
                            Layout.preferredWidth: 84
                            Layout.preferredHeight: 84
                            radius: 16
                            color: "#181A1D"
                            border.color: "#8E2DE2"
                            border.width: 1.5

                            Image {
                                anchors.centerIn: parent
                                source: "../icons/app.png"
                                width: 68
                                height: 68
                                sourceSize: Qt.size(68, 68)
                                fillMode: Image.PreserveAspectFit
                            }
                        }

                        // App Title & Description
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            RowLayout {
                                spacing: 10
                                Text {
                                    text: "Caster Soundboard"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 17
                                }
                                Rectangle {
                                    color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#1E293B" : "#3D1E4E"
                                    border.color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#3B82F6" : "#8E2DE2"
                                    border.width: 1
                                    radius: 4
                                    implicitWidth: versionBadgeText.implicitWidth + 12
                                    implicitHeight: 22
                                    Text {
                                        id: versionBadgeText
                                        anchors.centerIn: parent
                                        text: "v" + ((typeof projectController !== "undefined" && projectController.appVersion) ? projectController.appVersion : (Qt.application.version || "2.0.0"))
                                        color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#93C5FD" : "#E0C3FC"
                                        font.bold: true
                                        font.pointSize: 8.5
                                    }
                                }
                                Rectangle {
                                    color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#451A03" : "#064E3B"
                                    border.color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#F59E0B" : "#10B981"
                                    border.width: 1
                                    radius: 4
                                    implicitWidth: platformBadgeText.implicitWidth + 12
                                    implicitHeight: 22
                                    Text {
                                        id: platformBadgeText
                                        anchors.centerIn: parent
                                        text: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "Dev Build" : "Release"
                                        color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#FDE68A" : "#A7F3D0"
                                        font.bold: true
                                        font.pointSize: 8.5
                                    }
                                }
                            }

                            Text {
                                text: qsTr("High-performance, touch-first soundboard and live audio routing tool for Linux (Wayland & X11) and Windows 10/11. Built for streamers, podcasters, broadcasters, and tabletop gamers.")
                                color: "#B0B5BD"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            Text {
                                text: qsTr("Rebuilt from the ground up from CasterSoundboard v1 (Qt Widgets) in modern C++17 and declarative QtQuick/QML.")
                                color: "#7E8590"
                                font.pointSize: 8.5
                                font.italic: true
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            RowLayout {
                                spacing: 12
                                Layout.topMargin: 4

                                Button {
                                    id: copyDiagBtn
                                    implicitHeight: 34
                                    background: Rectangle {
                                        color: copyDiagBtn.hovered ? "#3E2B5A" : "#2A1D3B"
                                        radius: 6
                                        border.color: "#8E2DE2"
                                        border.width: 1
                                    }
                                    contentItem: RowLayout {
                                        spacing: 6
                                        anchors.centerIn: parent
                                        Text { text: "📋"; font.pixelSize: 11 }
                                        Text {
                                            text: qsTr("Copy System Diagnostic Report")
                                            color: "#FFFFFF"
                                            font.bold: true
                                            font.pointSize: 9
                                        }
                                    }
                                    onClicked: {
                                        if (typeof projectController !== "undefined") {
                                            projectController.copyToClipboard(generateDiagnosticReport());
                                            copiedNoticeTimer.restart();
                                        }
                                    }
                                }

                                Text {
                                    id: copiedNotice
                                    text: qsTr("✓ Copied to clipboard!")
                                    color: "#10B981"
                                    font.bold: true
                                    font.pointSize: 9
                                    visible: copiedNoticeTimer.running
                                }

                                Timer {
                                    id: copiedNoticeTimer
                                    interval: 2500
                                    repeat: false
                                }

                                Item { Layout.fillWidth: true }

                                Button {
                                    id: githubBtn
                                    implicitHeight: 34
                                    background: Rectangle {
                                        color: githubBtn.hovered ? "#3A3F47" : "#282C32"
                                        radius: 6
                                        border.color: "#454B54"
                                        border.width: 1
                                    }
                                    contentItem: RowLayout {
                                        spacing: 6
                                        anchors.centerIn: parent
                                        Text { text: "🔗"; font.pixelSize: 11 }
                                        Text {
                                            text: qsTr("GitHub Repository")
                                            color: "#D1D5DB"
                                            font.pointSize: 9
                                        }
                                    }
                                    onClicked: Qt.openUrlExternally("https://github.com/covarianttensor/CasterSoundboard")
                                }
                            }
                        }
                    }
                }

                // 2. Active Project Information Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: projectCardCol.implicitHeight + 32
                    color: "#222528"
                    radius: 10
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: projectCardCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        RowLayout {
                            spacing: 8
                            Rectangle {
                                width: 4
                                height: 18
                                radius: 2
                                color: "#8E2DE2"
                            }
                            Text {
                                text: qsTr("Active Project Information")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }
                            Item { Layout.fillWidth: true }
                            // Project Persistence Status Badge (New, Saved, or Modified)
                            Rectangle {
                                readonly property bool hasFile: typeof projectController !== "undefined" && projectController.filePath.length > 0
                                readonly property bool isModified: typeof projectController !== "undefined" && projectController.isDirty

                                color: isModified ? "#4A2B0F" : (hasFile ? "#064E3B" : "#1E293B")
                                border.color: isModified ? "#F59E0B" : (hasFile ? "#10B981" : "#475569")
                                border.width: 1
                                radius: 4
                                implicitWidth: projectStatusText.implicitWidth + 14
                                implicitHeight: 22

                                RowLayout {
                                    anchors.centerIn: parent
                                    spacing: 4
                                    Text {
                                        text: parent.parent.isModified ? "●" : (parent.parent.hasFile ? "✓" : "○")
                                        color: parent.parent.isModified ? "#F59E0B" : (parent.parent.hasFile ? "#10B981" : "#94A3B8")
                                        font.pixelSize: 8
                                    }
                                    Text {
                                        id: projectStatusText
                                        text: parent.parent.isModified
                                              ? (parent.parent.hasFile ? qsTr("Modified *") : qsTr("Unsaved *"))
                                              : (parent.parent.hasFile ? qsTr("Saved") : qsTr("New Project"))
                                        color: parent.parent.isModified ? "#FDE68A" : (parent.parent.hasFile ? "#A7F3D0" : "#94A3B8")
                                        font.bold: true
                                        font.pointSize: 8.5
                                    }
                                }
                            }
                        }

                        // Project File Location Row
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 40
                            color: "#181A1D"
                            radius: 6
                            border.color: "#2C3036"
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 10

                                Text {
                                    text: qsTr("File:")
                                    color: "#7E8590"
                                    font.bold: true
                                    font.pointSize: 9
                                }
                                Text {
                                    text: (typeof projectController !== "undefined" && projectController.filePath.length > 0)
                                          ? projectController.filePath : qsTr("(Unsaved Project)")
                                    color: (typeof projectController !== "undefined" && projectController.filePath.length > 0)
                                           ? "#FFFFFF" : "#7E8590"
                                    font.pointSize: 9
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Button {
                                    text: qsTr("Copy Path")
                                    implicitHeight: 26
                                    visible: typeof projectController !== "undefined" && projectController.filePath.length > 0
                                    background: Rectangle {
                                        color: parent.hovered ? "#33373B" : "#222528"
                                        radius: 4
                                    }
                                    contentItem: Text {
                                        text: parent.text
                                        color: "#B0B5BD"
                                        font.pointSize: 8
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    onClicked: {
                                        if (typeof projectController !== "undefined") {
                                            projectController.copyToClipboard(projectController.filePath);
                                        }
                                    }
                                }
                            }
                        }

                        // Project Metric Badges (4 cards in row)
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            MetricCard {
                                Layout.fillWidth: true
                                metricLabel: qsTr("Soundboard Tabs")
                                metricValue: (typeof projectController !== "undefined" && projectController.tabModel) ? String(projectController.tabModel.count) : "0"
                                metricIcon: "🗂️"
                                accentColor: "#8E2DE2"
                            }

                            MetricCard {
                                Layout.fillWidth: true
                                metricLabel: qsTr("Sound Tiles")
                                metricValue: String(root.calculateTotalTiles())
                                metricIcon: "🎵"
                                accentColor: "#10B981"
                            }

                            MetricCard {
                                Layout.fillWidth: true
                                metricLabel: qsTr("PTT Profiles")
                                metricValue: (typeof projectController !== "undefined" && projectController.pttController) ? String(projectController.pttController.count) : "0"
                                metricIcon: "🎙️"
                                accentColor: "#3B82F6"
                            }

                            MetricCard {
                                Layout.fillWidth: true
                                metricLabel: qsTr("Tile Zoom Scale")
                                metricValue: (typeof projectController !== "undefined") ? Math.round(projectController.tileScale * 100) + "%" : "100%"
                                metricIcon: "🔍"
                                accentColor: "#F59E0B"
                            }
                        }
                    }
                }

                // 3. Audio Engine & Virtual Routing Status Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: audioCardCol.implicitHeight + 32
                    color: "#222528"
                    radius: 10
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: audioCardCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 12

                        RowLayout {
                            spacing: 8
                            Rectangle {
                                width: 4
                                height: 18
                                radius: 2
                                color: "#3B82F6"
                            }
                            Text {
                                text: qsTr("Audio Engine & Virtual Routing")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }
                        }

                        GridLayout {
                            columns: 2
                            rowSpacing: 10
                            columnSpacing: 20
                            Layout.fillWidth: true

                            InfoRow {
                                label: qsTr("Audio Subsystem:")
                                value: (root.sysInfo && root.sysInfo.audioServer)
                                       ? (root.sysInfo.audioServer + " (pactl: " + (root.sysInfo.pactlStatus || "Unknown") + ")")
                                       : qsTr("Direct PipeWire & PulseAudio integration via pactl")
                            }
                            InfoRow {
                                label: qsTr("Virtual Mic Endpoint:")
                                value: (typeof audioRoutingController !== "undefined")
                                       ? ((audioRoutingController.isRouting ? qsTr("Active — ") : qsTr("Inactive — ")) + (audioRoutingController.virtualMicName || "Caster Soundboard Mic"))
                                       : qsTr("Caster Soundboard Mic (caster_sink.monitor)")
                            }
                            InfoRow {
                                label: qsTr("Platform & Desktop:")
                                value: (root.sysInfo && root.sysInfo.distro)
                                       ? (root.sysInfo.distro + " • " + (root.sysInfo.desktopEnvironment || "Linux"))
                                       : qsTr("Linux Desktop")
                            }
                            InfoRow {
                                label: qsTr("Display & Runtime:")
                                value: (root.sysInfo && root.sysInfo.displayServer)
                                       ? (root.sysInfo.displayServer + " • Qt " + (root.sysInfo.qtRuntimeVersion || "6") + " (" + (root.sysInfo.packageFormat || "Native") + ")")
                                       : qsTr("Qt 6")
                            }
                            InfoRow {
                                label: qsTr("Direct Hardware Output:")
                                value: (typeof projectController !== "undefined" && projectController.outputDeviceName.length > 0)
                                       ? projectController.outputDeviceName : qsTr("System Default Audio Device")
                            }
                            InfoRow {
                                label: qsTr("PTT Automation Driver:")
                                value: (typeof projectController !== "undefined" && projectController.pttController && projectController.pttController.uinputStatus && projectController.pttController.uinputStatus.length > 0)
                                       ? ((projectController.pttController.uinputAvailable ? "✓ " : "") + projectController.pttController.uinputStatus)
                                       : ((typeof projectController !== "undefined" && projectController.pttController && projectController.pttController.uinputAvailable)
                                          ? qsTr("✓ Ready (/dev/uinput virtual keyboard)")
                                          : qsTr("Simulated / User-mode key injector"))
                            }
                            InfoRow {
                                label: qsTr("Voice-Over Ducking:")
                                value: (typeof projectController !== "undefined")
                                       ? ((projectController.isDuckingActive ? qsTr("Active (") : qsTr("Idle (")) + Math.round(projectController.duckingVolumeRatio * 100) + qsTr("% level)"))
                                       : qsTr("Idle (25% level)")
                            }
                            InfoRow {
                                label: qsTr("Multi-Codec Waveforms:")
                                value: qsTr("Native PCM WAV parser + FFmpeg downsampling (MP3, OGG, FLAC, M4A)")
                            }
                        }
                    }
                }

                // 4. Remote Control Surfaces & AI Integrations Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: remoteCardCol.implicitHeight + 32
                    color: "#222528"
                    radius: 10
                    border.color: "#33373B"
                    border.width: 1

                    ColumnLayout {
                        id: remoteCardCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 12

                        RowLayout {
                            spacing: 8
                            Rectangle {
                                width: 4
                                height: 18
                                radius: 2
                                color: "#10B981"
                            }
                            Text {
                                text: qsTr("Remote Control & Network Interfaces")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14

                            ServiceCard {
                                Layout.fillWidth: true
                                title: qsTr("Local Web Remote")
                                isOnline: typeof webRemoteController !== "undefined" && webRemoteController.isRunning
                                detail: isOnline ? qsTr("Listening on port %1").arg(webRemoteController.port) : qsTr("Stopped")
                                actionText: qsTr("Open Browser")
                                onActionClicked: {
                                    if (typeof webRemoteController !== "undefined" && webRemoteController.isRunning) {
                                        Qt.openUrlExternally("http://127.0.0.1:" + webRemoteController.port);
                                    }
                                }
                            }

                            ServiceCard {
                                Layout.fillWidth: true
                                title: qsTr("Model Context Protocol (MCP)")
                                isOnline: typeof mcpServerController !== "undefined" && mcpServerController.isRunning
                                detail: isOnline ? qsTr("HTTP/SSE on port %1 & stdio bridge").arg(mcpServerController.port) : qsTr("Stopped")
                                actionText: qsTr("Status")
                                onActionClicked: {
                                    if (typeof mcpServerController !== "undefined" && mcpServerController.isRunning) {
                                        Qt.openUrlExternally("http://127.0.0.1:" + mcpServerController.port + "/status");
                                    }
                                }
                            }

                            ServiceCard {
                                Layout.fillWidth: true
                                title: qsTr("Open Sound Control (OSC)")
                                isOnline: typeof oscController !== "undefined" && oscController.isRunning
                                detail: isOnline ? qsTr("Two-way UDP port %1").arg(oscController.inboundPort) : qsTr("Stopped")
                                actionText: ""
                            }
                        }
                    }
                }

                // 5. Application Logs & Troubleshooting Card
                Rectangle {
                    id: logCard
                    Layout.fillWidth: true
                    implicitHeight: logCardCol.implicitHeight + 32
                    color: "#222528"
                    radius: 10
                    border.color: "#33373B"
                    border.width: 1

                    property string statusMessage: ""
                    property bool statusIsError: false

                    Timer {
                        id: logStatusTimer
                        interval: 2500
                        repeat: false
                        onTriggered: {
                            logCard.statusMessage = "";
                            logCard.statusIsError = false;
                        }
                    }

                    FileDialog {
                        id: exportLogDialog
                        title: qsTr("Export Diagnostic Log")
                        fileMode: FileDialog.SaveFile
                        defaultSuffix: "log"
                        nameFilters: ["Log Files (*.log *.txt)", "All Files (*)"]
                        onAccepted: {
                            if (typeof logManager !== "undefined") {
                                var target = logManager.resolveExportLogPath(selectedFile.toString());
                                var ok = logManager.exportDiagnosticLog(target, root.generateDiagnosticReport());
                                logCard.statusIsError = !ok;
                                logCard.statusMessage = ok ? qsTr("✓ Exported!") : qsTr("Export failed");
                                logStatusTimer.restart();
                            }
                        }
                    }

                    ColumnLayout {
                        id: logCardCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle {
                                width: 4
                                height: 18
                                radius: 2
                                color: "#10B981"
                            }
                            Text {
                                text: qsTr("Application Logs & Troubleshooting")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 12
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                visible: logCard.statusMessage.length > 0
                                text: logCard.statusMessage
                                color: logCard.statusIsError ? "#F87171" : "#10B981"
                                font.bold: true
                                font.pointSize: 8.5
                            }
                        }

                        Text {
                            text: qsTr("Daily rotating logs (5 MB per file, 14-day retention) capture startup, Wayland/graphics errors, audio routing, playback, and project save/load results with home paths anonymized.")
                            color: "#A0A7B4"
                            font.pointSize: 9
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 38
                            color: "#181A1D"
                            radius: 6
                            border.color: "#2C3036"
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 10

                                Text {
                                    text: qsTr("Active Log:")
                                    color: "#7E8590"
                                    font.bold: true
                                    font.pointSize: 8.5
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: (typeof logManager !== "undefined" && logManager.currentLogFilePath.length > 0)
                                          ? logManager.sanitizedCurrentLogFilePath()
                                          : qsTr("(Not initialized)")
                                    color: (typeof logManager !== "undefined" && logManager.currentLogFilePath.length > 0)
                                           ? "#D1D5DB" : "#7E8590"
                                    font.family: "Monospace"
                                    font.pointSize: 8.5
                                    elide: Text.ElideMiddle
                                }
                            }
                        }

                        CheckBox {
                            id: aboutVerboseLogCb
                            Layout.fillWidth: true
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 2
                            bottomPadding: 2
                            spacing: 10
                            Binding {
                                target: aboutVerboseLogCb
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
                                x: aboutVerboseLogCb.leftPadding
                                y: aboutVerboseLogCb.height / 2 - height / 2
                                radius: 4
                                color: aboutVerboseLogCb.checked ? "#8E2DE2" : "#181A1D"
                                border.color: aboutVerboseLogCb.checked ? "#A855F7" : (aboutVerboseLogCb.hovered ? "#6B7280" : "#454B54")
                                border.width: 1.5

                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pixelSize: 12
                                    visible: aboutVerboseLogCb.checked
                                }
                            }
                            contentItem: Text {
                                leftPadding: aboutVerboseLogCb.indicator.width + aboutVerboseLogCb.spacing
                                text: qsTr("Verbose diagnostic logging (enables Qt Wayland, graphics & audio traces — restart recommended for full startup trace)")
                                color: "#CCCCCC"
                                font.pointSize: 9
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Button {
                                id: copyRecentLogBtn
                                implicitHeight: 34
                                implicitWidth: copyRecentLogLabel.implicitWidth + 28
                                background: Rectangle {
                                    color: copyRecentLogBtn.hovered ? "#3E2B5A" : "#2A1D3B"
                                    radius: 6
                                    border.color: "#8E2DE2"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: copyRecentLogLabel
                                    text: qsTr("Copy Recent Log")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 9
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (typeof projectController !== "undefined" && typeof logManager !== "undefined") {
                                        var recent = logManager.readRecentLog(300);
                                        var bundle = root.generateDiagnosticReport()
                                                     + "\n\n### Recent Application Log\n```text\n"
                                                     + (recent.length > 0 ? recent : "(No log entries recorded yet)")
                                                     + "\n```";
                                        projectController.copyToClipboard(bundle);
                                        logCard.statusIsError = false;
                                        logCard.statusMessage = qsTr("✓ Copied!");
                                        logStatusTimer.restart();
                                    }
                                }
                            }

                            Button {
                                id: exportDiagLogBtn
                                implicitHeight: 34
                                implicitWidth: exportDiagLogLabel.implicitWidth + 28
                                background: Rectangle {
                                    color: exportDiagLogBtn.hovered ? "#353A42" : "#282C32"
                                    radius: 6
                                    border.color: exportDiagLogBtn.hovered ? "#606875" : "#454B54"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: exportDiagLogLabel
                                    text: qsTr("Export Diagnostic Log…")
                                    color: "#E5E7EB"
                                    font.bold: true
                                    font.pointSize: 9
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: exportLogDialog.open()
                            }

                            Button {
                                id: openLogsFolderBtn
                                implicitHeight: 34
                                implicitWidth: openLogsFolderLabel.implicitWidth + 28
                                enabled: typeof logManager !== "undefined" && logManager.logDirectory.length > 0
                                background: Rectangle {
                                    color: !parent.enabled ? "#202327" : (openLogsFolderBtn.hovered ? "#353A42" : "#282C32")
                                    radius: 6
                                    border.color: openLogsFolderBtn.hovered && parent.enabled ? "#606875" : "#454B54"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    id: openLogsFolderLabel
                                    text: qsTr("Open Logs Folder")
                                    color: parent.enabled ? "#E5E7EB" : "#6B7280"
                                    font.pointSize: 9
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (typeof logManager !== "undefined") {
                                        Qt.openUrlExternally(logManager.logDirectoryUrl());
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }
                    }
                }

                // 6. Bug Reports & Feature Requests Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: feedbackCardCol.implicitHeight + 28
                    color: "#222528"
                    radius: 10
                    border.color: "#33373B"
                    border.width: 1

                    RowLayout {
                        id: feedbackCardCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 16

                        Text {
                            text: "🐛"
                            font.pixelSize: 24
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3

                            RowLayout {
                                spacing: 8
                                Text {
                                    text: qsTr("Bug Reports & Feature Requests")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 11
                                }
                                Rectangle {
                                    color: "#1E293B"
                                    border.color: "#3B82F6"
                                    border.width: 1
                                    radius: 4
                                    implicitWidth: issuesBadgeText.implicitWidth + 10
                                    implicitHeight: 18
                                    Text {
                                        id: issuesBadgeText
                                        anchors.centerIn: parent
                                        text: "GitHub Issues"
                                        color: "#93C5FD"
                                        font.bold: true
                                        font.pointSize: 7.5
                                    }
                                }
                            }

                            Text {
                                text: qsTr("Encountered an audio glitch, crash, or have an idea for a new feature? You can report bugs or submit feature requests on our GitHub tracker:")
                                color: "#A0A7B4"
                                font.pointSize: 9
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            Text {
                                text: "https://github.com/covarianttensor/CasterSoundboard/issues"
                                color: "#00D2FF"
                                font.family: "Monospace"
                                font.pointSize: 8.5
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Button {
                            id: openIssuesBtn
                            implicitHeight: 34
                            background: Rectangle {
                                color: openIssuesBtn.hovered ? "#2563EB" : "#1D4ED8"
                                radius: 6
                                border.color: "#3B82F6"
                                border.width: 1
                            }
                            contentItem: RowLayout {
                                spacing: 6
                                anchors.centerIn: parent
                                Text { text: "🚀"; font.pixelSize: 11 }
                                Text {
                                    text: qsTr("Open GitHub Issues")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 9
                                }
                            }
                            onClicked: Qt.openUrlExternally("https://github.com/covarianttensor/CasterSoundboard/issues")
                        }
                    }
                }

                // 6. Open Source Community & Documentation Jump Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: communityCardCol.implicitHeight + 28
                    color: "#1E2023"
                    radius: 10
                    border.color: "#2C3035"
                    border.width: 1

                    RowLayout {
                        id: communityCardCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 16

                        Text { text: "📖"; font.pixelSize: 22 }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: qsTr("Need help with audio setup, CLI commands, or keyboard shortcuts?")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 10.5
                            }
                            Text {
                                text: qsTr("Explore comprehensive documentation, Discord audio troubleshooting steps, and production recipes.")
                                color: "#8E95A0"
                                font.pointSize: 9
                            }
                        }

                        Button {
                            id: openDocsBtn
                            implicitHeight: 34
                            background: Rectangle {
                                color: openDocsBtn.hovered ? "#9D3BF0" : "#8E2DE2"
                                radius: 6
                            }
                            contentItem: RowLayout {
                                spacing: 6
                                anchors.centerIn: parent
                                Text { text: "📚"; font.pixelSize: 11 }
                                Text {
                                    text: qsTr("Open Documentation View")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 9
                                }
                            }
                            onClicked: root.openDocumentationRequested()
                        }
                    }
                }

                // 7. Open-Source Licenses & Third-Party Notices Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: licensesCardCol.implicitHeight + 32
                    color: "#1E2023"
                    radius: 10
                    border.color: "#2C3035"
                    border.width: 1

                    ColumnLayout {
                        id: licensesCardCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            spacing: 8
                            Text { text: "⚖️"; font.pixelSize: 18 }
                            Text {
                                text: qsTr("Open-Source Licenses & Third-Party Notices")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 11
                            }
                            Rectangle {
                                color: "#2B1B4A"
                                border.color: "#8E2DE2"
                                border.width: 1
                                radius: 4
                                implicitWidth: lgplBadgeText.implicitWidth + 10
                                implicitHeight: 18
                                Text {
                                    id: lgplBadgeText
                                    anchors.centerIn: parent
                                    text: "LGPL-3.0"
                                    color: "#E0C3FC"
                                    font.bold: true
                                    font.pointSize: 7.5
                                }
                            }
                        }

                        Text {
                            text: qsTr("• Caster Soundboard — GNU Lesser General Public License v3.0 or later (LGPL-3.0-or-later).\n• Qt 6 — LGPL-3.0 (dynamically linked unmodified runtime libraries).\n• FFmpeg — LGPL-3.0 shared libraries & ffmpeg CLI (compiled without GPL or nonfree components).")
                            color: "#D1D5DB"
                            font.pointSize: 8.8
                            lineHeight: 1.35
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Text {
                            text: qsTr("Full license texts (LICENSE.txt, COPYING.GPLv3.txt, FFMPEG-LICENSE-LGPL.txt), build flags (FFMPEG-BUILD-INFO.txt), and source offers are bundled in THIRD-PARTY-NOTICES.txt with Windows portable releases and in the project repository.")
                            color: "#8E95A0"
                            font.pointSize: 8.2
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        RowLayout {
                            spacing: 10
                            Layout.topMargin: 2

                            Button {
                                id: ffmpegSiteBtn
                                implicitHeight: 30
                                background: Rectangle {
                                    color: ffmpegSiteBtn.hovered ? "#2D3436" : "#24282E"
                                    radius: 6
                                    border.color: "#3A3F47"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    text: qsTr("FFmpeg (ffmpeg.org)")
                                    color: "#00D2FF"
                                    font.bold: true
                                    font.pointSize: 8.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    leftPadding: 10
                                    rightPadding: 10
                                }
                                onClicked: Qt.openUrlExternally("https://ffmpeg.org/")
                            }

                            Button {
                                id: qtLicenseBtn
                                implicitHeight: 30
                                background: Rectangle {
                                    color: qtLicenseBtn.hovered ? "#2D3436" : "#24282E"
                                    radius: 6
                                    border.color: "#3A3F47"
                                    border.width: 1
                                }
                                contentItem: Text {
                                    text: qsTr("Qt Licensing")
                                    color: "#6EE7B7"
                                    font.bold: true
                                    font.pointSize: 8.5
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    leftPadding: 10
                                    rightPadding: 10
                                }
                                onClicked: Qt.openUrlExternally("https://www.qt.io/licensing/")
                            }
                        }
                    }
                }
            }
        }
    }

    // Reusable Sub-components
    component MetricCard : Rectangle {
        property string metricLabel: ""
        property string metricValue: ""
        property string metricIcon: ""
        property color accentColor: "#8E2DE2"

        implicitHeight: 68
        radius: 8
        color: "#181A1D"
        border.color: "#2C3036"
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10

            Text {
                text: metricIcon
                font.pixelSize: 18
            }

            ColumnLayout {
                spacing: 2
                Layout.fillWidth: true
                Text {
                    text: metricValue
                    color: "#FFFFFF"
                    font.bold: true
                    font.pointSize: 13
                }
                Text {
                    text: metricLabel
                    color: "#7E8590"
                    font.pointSize: 8.5
                }
            }
        }
    }

    component InfoRow : RowLayout {
        property string label: ""
        property string value: ""

        spacing: 8
        Layout.fillWidth: true

        Text {
            text: label
            color: "#7E8590"
            font.bold: true
            font.pointSize: 9
            Layout.preferredWidth: 170
        }
        Text {
            text: value
            color: "#D1D5DB"
            font.pointSize: 9
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
    }

    component ServiceCard : Rectangle {
        id: scRoot
        property string title: ""
        property bool isOnline: false
        property string detail: ""
        property string actionText: ""
        signal actionClicked()

        implicitHeight: 88
        radius: 8
        color: "#181A1D"
        border.color: isOnline ? "#10B981" : "#2C3036"
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 4

            RowLayout {
                spacing: 6
                Rectangle {
                    width: 7
                    height: 7
                    radius: 3.5
                    color: scRoot.isOnline ? "#10B981" : "#6E7684"
                }
                Text {
                    text: scRoot.title
                    color: "#FFFFFF"
                    font.bold: true
                    font.pointSize: 9.5
                    Layout.fillWidth: true
                }
            }

            Text {
                text: scRoot.detail
                color: scRoot.isOnline ? "#A7F3D0" : "#7E8590"
                font.pointSize: 8.5
            }

            Item { Layout.fillHeight: true }

            Button {
                visible: scRoot.actionText.length > 0 && scRoot.isOnline
                text: scRoot.actionText
                implicitHeight: 22
                background: Rectangle {
                    color: parent.hovered ? "#2D3436" : "#202428"
                    radius: 4
                    border.color: "#3A3F47"
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: "#8E2DE2"
                    font.bold: true
                    font.pointSize: 7.5
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: scRoot.actionClicked()
            }
        }
    }
}
