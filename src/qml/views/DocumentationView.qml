import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property string searchQuery: ""
    property string activeCategory: "all" // "all", "cli", "shortcuts", "osc", "audio", "ptt", "web", "mcp"
    property string copyToastText: ""

    Timer {
        id: toastTimer
        interval: 2000
        onTriggered: root.copyToastText = ""
    }

    function showToast(msg) {
        root.copyToastText = msg;
        toastTimer.restart();
    }

    function copyText(txt) {
        if (typeof projectController !== "undefined" && projectController.copyToClipboard) {
            projectController.copyToClipboard(txt);
        }
        showToast(qsTr("Copied to clipboard: %1").arg(txt));
    }

    function focusWaylandShortcuts() {
        searchInput.text = "";
        root.activeCategory = "shortcuts";
        scrollToWaylandTimer.restart();
    }

    Timer {
        id: scrollToWaylandTimer
        interval: 40
        repeat: false
        onTriggered: {
            var targetY = Math.max(0, waylandShortcutsSection.y - 12);
            var maxY = Math.max(0, flickable.contentHeight - flickable.height);
            flickable.contentY = Math.min(targetY, maxY);
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#181A1B"

        // Toast Notification Badge
        Rectangle {
            z: 100
            anchors.top: parent.top
            anchors.topMargin: 16
            anchors.horizontalCenter: parent.horizontalCenter
            height: 38
            width: toastLabel.implicitWidth + 32
            radius: 19
            color: "#8E2DE2"
            visible: root.copyToastText.length > 0
            opacity: root.copyToastText.length > 0 ? 1.0 : 0.0

            Behavior on opacity {
                NumberAnimation { duration: 200 }
            }

            Text {
                id: toastLabel
                anchors.centerIn: parent
                text: root.copyToastText
                color: "#FFFFFF"
                font.bold: true
                font.pointSize: 10
            }
        }

        Flickable {
            id: flickable
            anchors.fill: parent
            anchors.margins: 24
            contentHeight: contentCol.implicitHeight + 40
            clip: true

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            ColumnLayout {
                id: contentCol
                width: parent.width
                spacing: 20

                // --- 1. Header ---
                RowLayout {
                    spacing: 14
                    Layout.fillWidth: true

                    Image {
                        source: "../icons/book.png"
                        Layout.preferredWidth: 42
                        Layout.preferredHeight: 42
                        sourceSize: Qt.size(42, 42)
                        fillMode: Image.PreserveAspectFit
                    }

                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true

                        RowLayout {
                            spacing: 8
                            Text {
                                text: qsTr("Caster Soundboard Documentation")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 18
                            }
                            Rectangle {
                                implicitWidth: Math.max(56, docVersionBadgeText.implicitWidth + 14)
                                implicitHeight: 22
                                radius: 11
                                color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#1E293B" : "#2B213A"
                                border.color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#3B82F6" : "#8E2DE2"
                                border.width: 1
                                Text {
                                    id: docVersionBadgeText
                                    anchors.centerIn: parent
                                    text: "v" + ((typeof projectController !== "undefined" && projectController.appVersion) ? projectController.appVersion : (Qt.application.version || "2.0.0"))
                                    color: (typeof projectController !== "undefined" && projectController.isDevBuild) ? "#93C5FD" : "#C285FF"
                                    font.bold: true
                                    font.pointSize: 8
                                }
                            }
                        }

                        Text {
                            text: qsTr("Quick visual guide to CLI flags, shortcuts, 3-channel mixer, voice auto-ducking & fades, Push-to-Talk, Web Remote, OSC, and MCP AI control.")
                            color: "#888888"
                            font.pointSize: 10
                        }
                    }
                }

                // Divider
                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: "#33373B"
                }

                // --- 2. Search & Filter Bar ---
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    // Search Box
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 40
                        radius: 8
                        color: "#222528"
                        border.color: searchInput.activeFocus ? "#8E2DE2" : "#33373B"
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            Text {
                                text: "🔍"
                                font.pointSize: 12
                                opacity: 0.7
                            }

                            TextInput {
                                id: searchInput
                                Layout.fillWidth: true
                                color: "#FFFFFF"
                                font.pointSize: 10
                                clip: true
                                selectByMouse: true
                                onTextChanged: root.searchQuery = text.toLowerCase().trim()

                                Text {
                                    text: qsTr("Search CLI options, flags, commands, or shortcuts...")
                                    color: "#666666"
                                    font.pointSize: 10
                                    visible: !searchInput.text && !searchInput.activeFocus
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }

                            Button {
                                visible: searchInput.text.length > 0
                                text: "✕"
                                flat: true
                                onClicked: searchInput.text = ""
                                background: Rectangle { color: "transparent" }
                                contentItem: Text {
                                    text: parent.text
                                    color: "#AAAAAA"
                                    font.bold: true
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }

                    // Category Filter Pills
                    RowLayout {
                        spacing: 6

                        FilterPill {
                            label: qsTr("All Topics")
                            catId: "all"
                        }
                        FilterPill {
                            label: qsTr("CLI Arguments")
                            catId: "cli"
                        }
                        FilterPill {
                            label: qsTr("Shortcuts")
                            catId: "shortcuts"
                        }
                        FilterPill {
                            label: qsTr("OSC API")
                            catId: "osc"
                        }
                        FilterPill {
                            label: qsTr("Audio")
                            catId: "audio"
                        }
                        FilterPill {
                            label: qsTr("Push-to-Talk")
                            catId: "ptt"
                        }
                        FilterPill {
                            label: qsTr("Web Remote")
                            catId: "web"
                        }
                        FilterPill {
                            label: qsTr("MCP AI Server")
                            catId: "mcp"
                        }
                    }
                }

                // ========================================================
                // SECTION: Command Line Interface (CLI) & Terminal Arguments
                // ========================================================
                ColumnLayout {
                    id: cliSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "cli")

                    // Section Title
                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#8E2DE2"
                        }
                        Text {
                            text: qsTr("Terminal & Command Line Arguments")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    // Syntax synopsis card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: synopsisCol.implicitHeight + 24
                        radius: 8
                        color: "#1E2226"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: synopsisCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: qsTr("SYNOPSIS & USAGE")
                                color: "#8E2DE2"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            TerminalBox {
                                commandText: "./CasterSoundboard [options] [project.caster]"
                            }

                            Text {
                                text: qsTr("Preload a project, start background servers (Web Remote, OSC, MCP), launch minimized to tray, or run headless on a studio server.")
                                color: "#AAAAAA"
                                font.pointSize: 9
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // --- CLI ARGUMENT CARDS ---

                    // 1. Project file argument
                    CliCard {
                        optFlag: "[project]"
                        optParams: qsTr("Path to .caster file")
                        optBadge: qsTr("Core Launch")
                        badgeColor: "#8E2DE2"
                        description: qsTr("Loads a .caster project file on launch, restoring tabs, audio tiles, cue points, normalization targets, and hotkeys.")
                        exampleCommand: "./CasterSoundboard ~/podcasts/live_show.caster"
                    }

                    // 2. --view <index>
                    CliCard {
                        optFlag: "--view <index>"
                        optParams: qsTr("0 | 1 | 2 | 3 | 4 | 5")
                        optBadge: qsTr("Navigation")
                        badgeColor: "#00B4D8"
                        description: qsTr("Start on a specific view: 0=Soundboards, 1=Audio Devices, 2=OSC, 3=Preferences, 4=Documentation, 5=About.")
                        exampleCommand: "./CasterSoundboard --view 5"
                    }

                    // 3. --auto-start-osc
                    CliCard {
                        optFlag: "--auto-start-osc"
                        optParams: qsTr("Flag (no arguments)")
                        optBadge: qsTr("OSC / Network")
                        badgeColor: "#4EBA6F"
                        description: qsTr("Starts the UDP Open Sound Control server on launch for Stream Deck, Bitfocus Companion, or TouchOSC.")
                        exampleCommand: "./CasterSoundboard ~/shows/morning.caster --auto-start-osc"
                    }

                    // 4. --headless
                    CliCard {
                        optFlag: "--headless"
                        optParams: qsTr("Flag (no arguments)")
                        optBadge: qsTr("Server / Headless")
                        badgeColor: "#E74C3C"
                        description: qsTr("Runs without a GUI window or display server (X11/Wayland) while running Web Remote, OSC, MCP, and audio routing.")
                        exampleCommand: "./CasterSoundboard ~/shows/live.caster --headless"
                    }

                    // 4b. --start-minimized
                    CliCard {
                        optFlag: "--start-minimized"
                        optParams: qsTr("Flag (no arguments)")
                        optBadge: qsTr("System Tray")
                        badgeColor: "#10B981"
                        description: qsTr("Starts hidden in the desktop system tray (or minimized to taskbar if unavailable). Ideal for autostart login scripts.")
                        exampleCommand: "./CasterSoundboard ~/shows/live.caster --start-minimized"
                    }

                    // 5. --auto-start-web
                    CliCard {
                        optFlag: "--auto-start-web"
                        optParams: qsTr("Flag (no arguments)")
                        optBadge: qsTr("Web Remote")
                        badgeColor: "#00D2FF"
                        description: qsTr("Starts the HTTP + SSE Web Remote server on launch for wireless browser control on your local network.")
                        exampleCommand: "./CasterSoundboard ~/shows/morning.caster --auto-start-web"
                    }

                    // 6. --web-port <port>
                    CliCard {
                        optFlag: "--web-port <port>"
                        optParams: qsTr("Integer port (defaults to 5052)")
                        optBadge: qsTr("Web Remote")
                        badgeColor: "#00D2FF"
                        description: qsTr("Overrides the listening TCP port for the embedded Web Remote server.")
                        exampleCommand: "./CasterSoundboard --auto-start-web --web-port 8080"
                    }

                    // 7. --web-user <user> & --web-pass <password>
                    CliCard {
                        optFlag: "--web-user <user>  /  --web-pass <pass>"
                        optParams: qsTr("Strings (defaults to 'caster' / 'caster')")
                        optBadge: qsTr("Web Remote")
                        badgeColor: "#00D2FF"
                        description: qsTr("Sets the HTTP Basic Auth credentials for Web Remote access (username cannot contain ':').")
                        exampleCommand: "./CasterSoundboard --auto-start-web --web-user studio --web-pass secret123"
                    }

                    // 8. --auto-start-mcp
                    CliCard {
                        optFlag: "--auto-start-mcp"
                        optParams: qsTr("Flag (no arguments)")
                        optBadge: qsTr("MCP / AI")
                        badgeColor: "#8E2DE2"
                        description: qsTr("Starts the Model Context Protocol (MCP) HTTP/SSE server on launch (default port 5055) for AI assistants.")
                        exampleCommand: "./CasterSoundboard ~/shows/morning.caster --auto-start-mcp"
                    }

                    // 9. --mcp-port <port>
                    CliCard {
                        optFlag: "--mcp-port <port>"
                        optParams: qsTr("Integer port (defaults to 5055)")
                        optBadge: qsTr("MCP / AI")
                        badgeColor: "#8E2DE2"
                        description: qsTr("Overrides the listening TCP port for the embedded Model Context Protocol (MCP) server.")
                        exampleCommand: "./CasterSoundboard --auto-start-mcp --mcp-port 5060"
                    }

                    // 10. --mcp-stdio
                    CliCard {
                        optFlag: "--mcp-stdio"
                        optParams: qsTr("Flag (no arguments)")
                        optBadge: qsTr("MCP / AI")
                        badgeColor: "#8E2DE2"
                        description: qsTr("Runs the MCP JSON-RPC loop directly over stdin/stdout in headless mode for AI desktop clients.")
                        exampleCommand: "./CasterSoundboard ~/shows/morning.caster --mcp-stdio"
                    }

                    // 11. -s, --screenshot <path>
                    CliCard {
                        optFlag: "-s, --screenshot <path>"
                        optParams: qsTr("Output image file path (.png)")
                        optBadge: qsTr("Automation & CI")
                        badgeColor: "#E056FD"
                        description: qsTr("Captures a PNG screenshot of the application window to the specified path and exits.")
                        exampleCommand: "./CasterSoundboard -s /tmp/soundboard_snapshot.png"
                    }

                    // 12. --window-width <pixels> & --window-height <pixels>
                    CliCard {
                        optFlag: "--window-width <px>  /  --window-height <px>"
                        optParams: qsTr("Width and height in integer pixels")
                        optBadge: qsTr("Window Geometry")
                        badgeColor: "#F39C12"
                        description: qsTr("Sets initial window width/height in pixels (minimum 640x480), overriding saved project geometry.")
                        exampleCommand: "./CasterSoundboard --window-width 1920 --window-height 1080"
                    }

                    // 13. -f, --fullscreen
                    CliCard {
                        optFlag: "-f, --fullscreen"
                        optParams: qsTr("Flag (no arguments)")
                        optBadge: qsTr("Window Geometry")
                        badgeColor: "#F39C12"
                        description: qsTr("Launches directly in fullscreen mode (toggle anytime with F11).")
                        exampleCommand: "./CasterSoundboard -f"
                    }

                    // 14. -h, --help & -v, --version
                    CliCard {
                        optFlag: "-h, --help  /  -v, --version  /  --help-all"
                        optParams: qsTr("Standard help flags")
                        optBadge: qsTr("Standard Info")
                        badgeColor: "#7F8C8D"
                        description: qsTr("Prints CLI usage syntax, full Qt options (--help-all), or version info and exits.")
                        exampleCommand: "./CasterSoundboard --help"
                    }

                    // Common Production Recipes
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: recipeCol.implicitHeight + 24
                        radius: 8
                        color: "#1E2226"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: recipeCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 12

                            Text {
                                text: qsTr("RECOMMENDED PRODUCTION WORKFLOW RECIPES")
                                color: "#8E2DE2"
                                font.bold: true
                                font.pointSize: 10
                                font.letterSpacing: 0.8
                            }

                            // Recipe 1
                            ColumnLayout {
                                spacing: 4
                                Text {
                                    text: qsTr("1. Autostart Hidden in System Tray + Web Remote:")
                                    color: "#DDDDDD"
                                    font.bold: true
                                    font.pointSize: 9
                                }
                                TerminalBox {
                                    commandText: "./CasterSoundboard ~/Shows/Live.caster --start-minimized --auto-start-web"
                                }
                            }

                            // Recipe 2
                            ColumnLayout {
                                spacing: 4
                                Text {
                                    text: qsTr("2. Headless Studio Server (Web Remote + OSC + MCP):")
                                    color: "#DDDDDD"
                                    font.bold: true
                                    font.pointSize: 9
                                }
                                TerminalBox {
                                    commandText: "./CasterSoundboard ~/Shows/Live.caster --headless --auto-start-osc --auto-start-mcp"
                                }
                            }

                            // Recipe 3
                            ColumnLayout {
                                spacing: 4
                                Text {
                                    text: qsTr("3. Launch Directly into Audio Routing View at 1080p:")
                                    color: "#DDDDDD"
                                    font.bold: true
                                    font.pointSize: 9
                                }
                                TerminalBox {
                                    commandText: "./CasterSoundboard --view 1 --window-width 1920 --window-height 1080"
                                }
                            }
                        }
                    }

                    // Desktop System Tray & Autostart Visual Card
                    Rectangle {
                        visible: root.searchQuery === "" ||
                                 "tray minimized close autostart dbus statusnotifieritem".indexOf(root.searchQuery) !== -1
                        Layout.fillWidth: true
                        Layout.preferredHeight: trayInfoCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: trayInfoCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            Text {
                                text: qsTr("DESKTOP SYSTEM TRAY & AUTOSTART")
                                color: "#10B981"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: trayC1.implicitHeight + 22
                                    implicitHeight: trayC1.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: trayC1
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: trayB1.implicitWidth + 12; height: 20; radius: 10
                                            color: "#064E3B"; border.color: "#10B981"; border.width: 1
                                            Text { id: trayB1; anchors.centerIn: parent; text: qsTr("Tray Icon"); color: "#6EE7B7"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Native Linux D-Bus (StatusNotifierItem) and Windows system tray menu for 1-click Show/Hide, Stop All, Ducking, and Hotkey Mute.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: trayC2.implicitHeight + 22
                                    implicitHeight: trayC2.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: trayC2
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: trayB2.implicitWidth + 12; height: 20; radius: 10
                                            color: "#2B1B4A"; border.color: "#8E2DE2"; border.width: 1
                                            Text { id: trayB2; anchors.centerIn: parent; text: qsTr("Close-to-Tray"); color: "#D8B4FE"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Enable in Preferences → Desktop & System Tray to keep Caster running when closing the window.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: trayC3.implicitHeight + 22
                                    implicitHeight: trayC3.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: trayC3
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: trayB3.implicitWidth + 12; height: 20; radius: 10
                                            color: "#172554"; border.color: "#3B82F6"; border.width: 1
                                            Text { id: trayB3; anchors.centerIn: parent; text: qsTr("Silent Autostart"); color: "#93C5FD"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Pass --start-minimized in your desktop autostart entry to launch tucked cleanly into the tray.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // ========================================================
                // SECTION: Keyboard Shortcuts Reference
                // ========================================================
                ColumnLayout {
                    id: shortcutsSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "shortcuts")

                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#8E2DE2"
                        }
                        Text {
                            text: qsTr("Application Keyboard Shortcuts")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: shortcutGridCol.implicitHeight + 24
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: shortcutGridCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            ShortcutRow { key: "Ctrl+Space"; action: qsTr("Panic Button: Stop all playing sounds across all tabs") }
                            ShortcutRow { key: "Ctrl+D"; action: qsTr("Toggle Audio Ducking (attenuates volume for voice-over)") }
                            ShortcutRow { key: "Ctrl+F"; action: qsTr("Filter tiles on the active sound bank by name or hotkey (configurable in Preferences)") }
                            ShortcutRow { key: "Ctrl+Tab / Ctrl+Shift+Tab"; action: qsTr("Switch to next / previous sound bank tab") }
                            ShortcutRow { key: "F11"; action: qsTr("Toggle Fullscreen mode") }
                            ShortcutRow { key: "Ctrl+N"; action: qsTr("Create a new soundboard project") }
                            ShortcutRow { key: "Ctrl+O"; action: qsTr("Open an existing .caster project file") }
                            ShortcutRow { key: "Ctrl+S"; action: qsTr("Save current project") }
                            ShortcutRow { key: "Ctrl+Shift+S"; action: qsTr("Save project as a new file") }
                            ShortcutRow { key: "Ctrl+T"; action: qsTr("Add a new soundboard tab") }
                            ShortcutRow { key: "Ctrl+W"; action: qsTr("Delete / close the current soundboard tab") }
                            ShortcutRow { key: "1 - 9"; action: qsTr("Quick-switch to Tab 1–9 (Mode B) or trigger all-tab sound tile hotkeys (Mode A)") }
                            ShortcutRow { key: "🎙️ PTT (Top Bar)"; action: qsTr("Open Push-to-Talk & Mic Automation dialog (or right-click any sound tab)") }
                        }
                    }

                    // Shared Hotkey Behavior Visual Card
                    Rectangle {
                        visible: root.searchQuery === "" ||
                                 "shared hotkey behavior cycle next play random play all first match".indexOf(root.searchQuery) !== -1
                        Layout.fillWidth: true
                        Layout.preferredHeight: sharedHotkeyCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: sharedHotkeyCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Text {
                                    text: qsTr("SHARED HOTKEY BEHAVIOR")
                                    color: "#8E2DE2"
                                    font.bold: true
                                    font.pointSize: 9
                                    font.letterSpacing: 1.0
                                }
                                Text {
                                    text: qsTr("When multiple tiles share one key (Preferences → Shared Hotkey Behavior):")
                                    color: "#9AA0A6"
                                    font.pointSize: 8.5
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: shmC1.implicitHeight + 22
                                    implicitHeight: shmC1.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: shmC1
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: shmB1.implicitWidth + 12; height: 20; radius: 10
                                            color: "#2B1B4A"; border.color: "#8E2DE2"; border.width: 1
                                            Text { id: shmB1; anchors.centerIn: parent; text: qsTr("First Match"); color: "#D8B4FE"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Triggers the first matching tile.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: shmC2.implicitHeight + 22
                                    implicitHeight: shmC2.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: shmC2
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: shmB2.implicitWidth + 12; height: 20; radius: 10
                                            color: "#172554"; border.color: "#3B82F6"; border.width: 1
                                            Text { id: shmB2; anchors.centerIn: parent; text: qsTr("Cycle Next"); color: "#93C5FD"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Round-robins to the next clip each press.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: shmC3.implicitHeight + 22
                                    implicitHeight: shmC3.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: shmC3
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: shmB3.implicitWidth + 12; height: 20; radius: 10
                                            color: "#451A03"; border.color: "#F59E0B"; border.width: 1
                                            Text { id: shmB3; anchors.centerIn: parent; text: qsTr("Play Random"); color: "#FCD34D"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Picks a random clip from the group.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: shmC4.implicitHeight + 22
                                    implicitHeight: shmC4.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: shmC4
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: shmB4.implicitWidth + 12; height: 20; radius: 10
                                            color: "#064E3B"; border.color: "#10B981"; border.width: 1
                                            Text { id: shmB4; anchors.centerIn: parent; text: qsTr("Play All"); color: "#6EE7B7"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Layers all matching clips simultaneously.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // ========================================================
                // SECTION: Wayland Global Shortcuts (XDG Desktop Portal)
                // ========================================================
                ColumnLayout {
                    id: waylandShortcutsSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "shortcuts") &&
                             (root.searchQuery.length === 0 ||
                              "wayland global shortcuts xdg portal kde gnome hyprland f13 f24 bank slots macro pad ptt sync refresh windows win32 hook uipi global hotkeys".indexOf(root.searchQuery) !== -1)

                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#10B981"
                        }
                        Text {
                            text: qsTr("Global Shortcuts (Wayland Portal & Windows)")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            implicitHeight: 20
                            implicitWidth: wlBadgeText.implicitWidth + 12
                            radius: 10
                            color: "#14352A"
                            border.color: "#10B981"
                            border.width: 1
                            Text {
                                id: wlBadgeText
                                anchors.centerIn: parent
                                text: qsTr("Wayland • Windows 10/11")
                                color: "#34D399"
                                font.bold: true
                                font.pointSize: 8
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    // Card 1: 3-Step Visual Setup Flow
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: wlStepsCol.implicitHeight + 28
                        Layout.preferredHeight: implicitHeight
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: wlStepsCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 12

                            Text {
                                text: qsTr("HOW IT WORKS — 3-STEP SETUP")
                                color: "#10B981"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            Text {
                                text: qsTr("Wayland blocks apps from secretly grabbing keys across windows. Caster Soundboard integrates with the XDG GlobalShortcuts Portal so your desktop safely routes global hotkeys—even while gaming or unfocused.")
                                color: "#AAAAAA"
                                font.pointSize: 9.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                // Step 1
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: s1Col.implicitHeight + 22
                                    implicitHeight: s1Col.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1

                                    ColumnLayout {
                                        id: s1Col
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 10
                                        spacing: 6

                                        RowLayout {
                                            spacing: 8
                                            Rectangle {
                                                width: 22; height: 22; radius: 11
                                                color: "#8E2DE2"
                                                Text { anchors.centerIn: parent; text: "1"; color: "#FFFFFF"; font.bold: true; font.pointSize: 9 }
                                            }
                                            Text { text: qsTr("Sync with Desktop"); color: "#FFFFFF"; font.bold: true; font.pointSize: 9.5; Layout.fillWidth: true; elide: Text.ElideRight }
                                        }
                                        Text {
                                            text: qsTr("Open Preferences → Wayland Global Shortcuts and click \"Sync Shortcuts with Desktop\" to register your tiles and controls.")
                                            color: "#9CA3AF"
                                            font.pointSize: 8.5
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }

                                // Step 2
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: s2Col.implicitHeight + 22
                                    implicitHeight: s2Col.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1

                                    ColumnLayout {
                                        id: s2Col
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 10
                                        spacing: 6

                                        RowLayout {
                                            spacing: 8
                                            Rectangle {
                                                width: 22; height: 22; radius: 11
                                                color: "#3B82F6"
                                                Text { anchors.centerIn: parent; text: "2"; color: "#FFFFFF"; font.bold: true; font.pointSize: 9 }
                                            }
                                            Text { text: qsTr("Enable Once in System"); color: "#FFFFFF"; font.bold: true; font.pointSize: 9.5; Layout.fillWidth: true; elide: Text.ElideRight }
                                        }
                                        Text {
                                            text: qsTr("For security, new shortcuts start disabled. Tick checkboxes or assign keys (e.g. F13–F24) in the popup or System Settings → Shortcuts → Caster Soundboard.")
                                            color: "#9CA3AF"
                                            font.pointSize: 8.5
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }

                                // Step 3
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: s3Col.implicitHeight + 22
                                    implicitHeight: s3Col.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1

                                    ColumnLayout {
                                        id: s3Col
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 10
                                        spacing: 6

                                        RowLayout {
                                            spacing: 8
                                            Rectangle {
                                                width: 22; height: 22; radius: 11
                                                color: "#10B981"
                                                Text { anchors.centerIn: parent; text: "3"; color: "#FFFFFF"; font.bold: true; font.pointSize: 9 }
                                            }
                                            Text { text: qsTr("Trigger Anywhere"); color: "#FFFFFF"; font.bold: true; font.pointSize: 9.5; Layout.fillWidth: true; elide: Text.ElideRight }
                                        }
                                        Text {
                                            text: qsTr("Your desktop saves those bindings permanently across restarts. Press your bound keys anytime—even while minimized or in fullscreen apps.")
                                            color: "#9CA3AF"
                                            font.pointSize: 8.5
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Card 2: Named Tiles vs. Reusable Active-Tab Bank Slots
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: wlModesCol.implicitHeight + 28
                        Layout.preferredHeight: implicitHeight
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: wlModesCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 12

                            Text {
                                text: qsTr("TWO WAYS TO BIND SOUNDS: NAMED TILES VS. BANK SLOTS")
                                color: "#C084FC"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12

                                // Mode 1: Named Tiles
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: namedCol.implicitHeight + 24
                                    implicitHeight: namedCol.implicitHeight + 24
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#4B306A"
                                    border.width: 1

                                    ColumnLayout {
                                        id: namedCol
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 12
                                        spacing: 8

                                        RowLayout {
                                            spacing: 8
                                            Rectangle {
                                                implicitHeight: 20
                                                implicitWidth: ntTag.implicitWidth + 12
                                                radius: 4
                                                color: "#2F2344"
                                                border.color: "#8E2DE2"
                                                Text { id: ntTag; anchors.centerIn: parent; text: qsTr("DEFAULT"); color: "#D8B4FE"; font.bold: true; font.pointSize: 7.5 }
                                            }
                                            Text { text: qsTr("Named Sound Tiles"); color: "#FFFFFF"; font.bold: true; font.pointSize: 10 }
                                        }

                                        // Visual mapping example
                                        RowLayout {
                                            spacing: 6
                                            Rectangle {
                                                implicitHeight: 22; implicitWidth: 38; radius: 4
                                                color: "#282C32"; border.color: "#8E2DE2"
                                                Text { anchors.centerIn: parent; text: "F13"; color: "#FFFFFF"; font.bold: true; font.family: "Monospace"; font.pointSize: 8.5 }
                                            }
                                            Text { text: "→"; color: "#8E2DE2"; font.bold: true }
                                            Rectangle {
                                                implicitHeight: 22; implicitWidth: ex1Txt.implicitWidth + 14; radius: 4
                                                color: "#222528"; border.color: "#3A3F47"
                                                Text { id: ex1Txt; anchors.centerIn: parent; text: qsTr("Play: Airhorn"); color: "#E5E7EB"; font.pointSize: 8.5 }
                                            }
                                        }

                                        Text {
                                            text: qsTr("• Every loaded or hotkeyed tile appears by name in System Settings.\n• Bound keys always trigger that exact sound, regardless of which tab is open.\n• Best when you want dedicated keys for specific favorite clips.")
                                            color: "#AAAAAA"
                                            font.pointSize: 8.5
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                            lineHeight: 1.3
                                        }
                                    }
                                }

                                // Mode 2: Reusable Active-Tab Bank Slots
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: bankCol.implicitHeight + 24
                                    implicitHeight: bankCol.implicitHeight + 24
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#225343"
                                    border.width: 1

                                    ColumnLayout {
                                        id: bankCol
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 12
                                        spacing: 8

                                        RowLayout {
                                            spacing: 8
                                            Rectangle {
                                                implicitHeight: 20
                                                implicitWidth: bsTag.implicitWidth + 12
                                                radius: 4
                                                color: "#14352A"
                                                border.color: "#10B981"
                                                Text { id: bsTag; anchors.centerIn: parent; text: qsTr("BANK MODE"); color: "#34D399"; font.bold: true; font.pointSize: 7.5 }
                                            }
                                            Text { text: qsTr("12 Reusable Active-Tab Slots"); color: "#FFFFFF"; font.bold: true; font.pointSize: 10 }
                                        }

                                        // Visual bank flow diagram
                                        RowLayout {
                                            spacing: 5
                                            Rectangle {
                                                implicitHeight: 22; implicitWidth: 64; radius: 4
                                                color: "#282C32"; border.color: "#10B981"
                                                Text { anchors.centerIn: parent; text: "F13–F24"; color: "#FFFFFF"; font.bold: true; font.family: "Monospace"; font.pointSize: 8.5 }
                                            }
                                            Text { text: "→"; color: "#10B981"; font.bold: true }
                                            Rectangle {
                                                implicitHeight: 22; implicitWidth: slTxt.implicitWidth + 12; radius: 4
                                                color: "#222528"; border.color: "#3A3F47"
                                                Text { id: slTxt; anchors.centerIn: parent; text: qsTr("Slot 1–12"); color: "#34D399"; font.bold: true; font.pointSize: 8.5 }
                                            }
                                            Text { text: "→"; color: "#10B981"; font.bold: true }
                                            Rectangle {
                                                implicitHeight: 22; implicitWidth: atTxt.implicitWidth + 12; radius: 4
                                                color: "#222528"; border.color: "#3A3F47"
                                                Text { id: atTxt; anchors.centerIn: parent; text: qsTr("Active Tab"); color: "#E5E7EB"; font.pointSize: 8.5 }
                                            }
                                        }

                                        Text {
                                            text: qsTr("• Enable the Bank Slots checkbox and Sync to register 12 position slots (Tile 1–12) plus Tab Switch shortcuts.\n• Bind F13–F24 once in System Settings—switching tabs automatically changes which 12 sounds those keys play.\n• Works across different .caster projects without ever re-binding keys.")
                                            color: "#AAAAAA"
                                            font.pointSize: 8.5
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                            lineHeight: 1.3
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Card 3: Quick Notes (Managing, Removing & PTT Compatibility)
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: wlNotesCol.implicitHeight + 24
                        Layout.preferredHeight: implicitHeight
                        radius: 8
                        color: "#1E2226"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: wlNotesCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: qsTr("MANAGING, REMOVING & PTT COMPATIBILITY")
                                color: "#3B82F6"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            Text {
                                text: qsTr("• Updating or Pruning: After adding tiles or toggling Bank Slots off, click \"Sync Shortcuts with Desktop\" to push the updated list (removed slots are pruned automatically in KDE).")
                                color: "#CCCCCC"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: qsTr("• Removing Completely: Open System Settings → Shortcuts → Applications → Caster Soundboard, remove the entry, then click \"Refresh\" in Caster Soundboard.")
                                color: "#CCCCCC"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: qsTr("• Push-to-Talk (PTT) Safety: Triggering sounds globally automatically keys up PTT. Avoid assigning the same unmodified key (e.g. V) to both a PTT profile and an active Wayland shortcut—the compositor will intercept it before Discord/OBS receives it. Caster detects overlaps automatically and blocks self-trigger loops.")
                                color: "#FDE68A"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // Card: Windows 10/11 Global Hotkeys
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: winHotkeysCol.implicitHeight + 24
                        Layout.preferredHeight: implicitHeight
                        radius: 8
                        color: "#1E2226"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: winHotkeysCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: qsTr("WINDOWS 10/11 GLOBAL HOTKEYS")
                                color: "#3B82F6"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            Text {
                                text: qsTr("• Always-On Hook: Active automatically via a non-blocking Win32 keyboard hook (WH_KEYBOARD_LL) so tile hotkeys, Panic Stop, Ducking, and Mute Hotkeys work while unfocused or in games (toggle anytime in Preferences).")
                                color: "#CCCCCC"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: qsTr("• Loop Prevention: Synthetic Push-to-Talk keystrokes sent by Caster Soundboard are automatically filtered so they never re-trigger hotkeys.")
                                color: "#CCCCCC"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: qsTr("• UIPI / Administrator Games: Windows blocks non-elevated hooks from receiving keys while an Administrator window has focus—run Caster Soundboard as Administrator only if your game runs elevated.")
                                color: "#FDE68A"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }
                }

                // ========================================================
                // SECTION: Open Sound Control (OSC) Reference
                // ========================================================
                ColumnLayout {
                    id: oscSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "osc")

                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#8E2DE2"
                        }
                        Text {
                            text: qsTr("Open Sound Control (OSC) Network API")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: oscCol.implicitHeight + 24
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: oscCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            Text {
                                text: qsTr("Caster Soundboard listens on UDP port 4444 by default (configurable in the OSC view). You can send UDP packets from Bitfocus Companion, TouchOSC, QLab, or Python scripts:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            OscRow { method: "/caster/play <index>"; desc: qsTr("Triggers playback of sound tile index (0 to 11)") }
                            OscRow { method: "/caster/stop <index>"; desc: qsTr("Stops playback of sound tile index") }
                            OscRow { method: "/caster/pause <index>"; desc: qsTr("Pauses or resumes playback of sound tile index") }
                            OscRow { method: "/caster/stopAll"; desc: qsTr("Stops all sounds immediately across all tabs") }
                            OscRow { method: "/caster/duck <0|1>"; desc: qsTr("Sets audio ducking state (1 = ducked, 0 = normal)") }
                            OscRow { method: "/caster/tab <index>"; desc: qsTr("Switches the active soundboard tab") }
                            OscRow { method: "/caster/volume <0.0-1.0>"; desc: qsTr("Sets the master playback volume level") }
                        }
                    }
                }

                // ========================================================
                // SECTION: Audio Routing Architecture
                // ========================================================
                ColumnLayout {
                    id: audioSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "audio")

                    // Section Title
                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#8E2DE2"
                        }
                        Text {
                            text: qsTr("Virtual Mic & Audio Device Architecture")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    // 1. Overview & 3-Step Setup Workflow
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: audioFlowCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: audioFlowCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 14

                            RowLayout {
                                spacing: 8
                                Text { text: "🎛️"; font.pixelSize: 18 }
                                ColumnLayout {
                                    spacing: 2
                                    Text {
                                        text: qsTr("Dual-Path Audio Signal Architecture")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 11
                                    }
                                    Text {
                                        text: qsTr("Plays sounds in your headphones while mixing audio into a virtual microphone for your listeners.")
                                        color: "#9AA0A6"
                                        font.pointSize: 8.5
                                    }
                                }
                            }

                            // 3-Step Setup Workflow Cards
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                // Step 1
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 74
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        Rectangle {
                                            width: 24
                                            height: 24
                                            radius: 12
                                            color: "#2B1B4A"
                                            border.color: "#8E2DE2"
                                            border.width: 1
                                            Text {
                                                anchors.centerIn: parent
                                                text: "1"
                                                color: "#C285FF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                text: qsTr("Set Monitor Output")
                                                color: "#FFFFFF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                            Text {
                                                text: qsTr("Choose physical headphones/speakers in Audio Devices or Preferences.")
                                                color: "#8E95A0"
                                                font.pointSize: 8
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }

                                // Step 2
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 74
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        Rectangle {
                                            width: 24
                                            height: 24
                                            radius: 12
                                            color: "#2B1B4A"
                                            border.color: "#8E2DE2"
                                            border.width: 1
                                            Text {
                                                anchors.centerIn: parent
                                                text: "2"
                                                color: "#C285FF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                text: qsTr("Apply Routing")
                                                color: "#FFFFFF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                            Text {
                                                text: qsTr("In Audio Devices view, select your physical mic and click Apply Routing.")
                                                color: "#8E95A0"
                                                font.pointSize: 8
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }

                                // Step 3
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 74
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        Rectangle {
                                            width: 24
                                            height: 24
                                            radius: 12
                                            color: "#064E3B"
                                            border.color: "#10B981"
                                            border.width: 1
                                            Text {
                                                anchors.centerIn: parent
                                                text: "3"
                                                color: "#6EE7B7"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                text: qsTr("Set Discord Input")
                                                color: "#FFFFFF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                            Text {
                                                text: qsTr("In Discord/OBS, set Input Device to Caster Soundboard Mic (or your Virtual Cable Output on Windows).")
                                                color: "#8E95A0"
                                                font.pointSize: 8
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // 2. Dual Output Pathways (Side-by-Side Cards)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        // Local Headphones Card
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: localHeadphonesCol.implicitHeight + 24
                            radius: 8
                            color: "#222528"
                            border.color: "#33373B"
                            border.width: 1

                            ColumnLayout {
                                id: localHeadphonesCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                RowLayout {
                                    spacing: 8
                                    Text {
                                        text: qsTr("Local Headphones (Your Ears)")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 10
                                    }
                                    Rectangle {
                                        width: 86
                                        height: 18
                                        radius: 9
                                        color: "#2B1B4A"
                                        border.color: "#8E2DE2"
                                        border.width: 1
                                        Text {
                                            anchors.centerIn: parent
                                            text: "MONITORING"
                                            color: "#C285FF"
                                            font.bold: true
                                            font.pointSize: 7.5
                                        }
                                    }
                                }

                                Text {
                                    text: qsTr("Routes soundboard audio straight to your physical headphones/speakers. Does NOT loop your microphone back into your ears, preventing feedback and distracting self-echo.")
                                    color: "#CCCCCC"
                                    font.pointSize: 8.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                    lineHeight: 1.2
                                }
                            }
                        }

                        // Virtual Mic Sink Card
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: virtualMicCol.implicitHeight + 24
                            radius: 8
                            color: "#222528"
                            border.color: "#33373B"
                            border.width: 1

                            ColumnLayout {
                                id: virtualMicCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                RowLayout {
                                    spacing: 8
                                    Text {
                                        text: qsTr("Virtual Mic (Your Listeners)")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 10
                                    }
                                    Rectangle {
                                        width: 82
                                        height: 18
                                        radius: 9
                                        color: "#064E3B"
                                        border.color: "#10B981"
                                        border.width: 1
                                        Text {
                                            anchors.centerIn: parent
                                            text: "BROADCAST"
                                            color: "#A7F3D0"
                                            font.bold: true
                                            font.pointSize: 7.5
                                        }
                                    }
                                }

                                Text {
                                    text: qsTr("Creates a PipeWire/PulseAudio virtual sink (caster_sink.monitor) that combines your hardware microphone and soundboard clips into a single input for Discord, OBS, and games.")
                                    color: "#CCCCCC"
                                    font.pointSize: 8.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                    lineHeight: 1.2
                                }
                            }
                        }
                    }

                    // 2b. 3-Channel Live Mixer & LUFS Loudness Normalization
                    Rectangle {
                        visible: root.searchQuery === "" ||
                                 "mixer meter mic sfx mon monitor lufs normalize loudness slim compact volume mute".indexOf(root.searchQuery) !== -1
                        Layout.fillWidth: true
                        Layout.preferredHeight: mixerLufsCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: mixerLufsCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            Text {
                                text: qsTr("3-CHANNEL LIVE MIXER & LUFS LOUDNESS")
                                color: "#A855F7"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: mxC1.implicitHeight + 22
                                    implicitHeight: mxC1.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: mxC1
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: mxB1.implicitWidth + 12; height: 20; radius: 10
                                            color: "#172554"; border.color: "#3B82F6"; border.width: 1
                                            Text { id: mxB1; anchors.centerIn: parent; text: qsTr("MIC • 0–150%"); color: "#93C5FD"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Hardware mic mix gain + instant mute into Virtual Mic.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: mxC2.implicitHeight + 22
                                    implicitHeight: mxC2.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: mxC2
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: mxB2.implicitWidth + 12; height: 20; radius: 10
                                            color: "#2B1B4A"; border.color: "#A855F7"; border.width: 1
                                            Text { id: mxB2; anchors.centerIn: parent; text: qsTr("SFX • 0–150%"); color: "#E9D5FF"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Soundboard clip level into Virtual Mic (0–100% direct playback).")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: mxC3.implicitHeight + 22
                                    implicitHeight: mxC3.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: mxC3
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: mxB3.implicitWidth + 12; height: 20; radius: 10
                                            color: "#451A03"; border.color: "#F59E0B"; border.width: 1
                                            Text { id: mxB3; anchors.centerIn: parent; text: qsTr("MON • 0–150%"); color: "#FCD34D"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Headphones monitor volume + mute (your own voice excluded).")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: mxFoot1.implicitHeight + 16
                                    implicitHeight: mxFoot1.implicitHeight + 16
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1
                                    RowLayout {
                                        id: mxFoot1
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; anchors.margins: 10
                                        spacing: 8
                                        Text { text: "🎚️"; font.pixelSize: 13 }
                                        Text {
                                            text: qsTr("<b>Bottom Bar Layouts:</b> Switch between <b>Compact 2-Row</b> (default) and <b>Slim 1-Row</b> in Preferences.")
                                            textFormat: Text.RichText
                                            color: "#CCCCCC"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: mxFoot2.implicitHeight + 16
                                    implicitHeight: mxFoot2.implicitHeight + 16
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1
                                    RowLayout {
                                        id: mxFoot2
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; anchors.margins: 10
                                        spacing: 8
                                        Text { text: "⚖️"; font.pixelSize: 13 }
                                        Text {
                                            text: qsTr("<b>LUFS Auto-Normalization:</b> EBU R128 loudness matching (-24 to -6 LUFS, default -14 LUFS) via ffmpeg.")
                                            textFormat: Text.RichText
                                            color: "#CCCCCC"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // 2b. Voice Auto-Ducking, Fades & Library Ergonomics Card
                    Rectangle {
                        visible: root.searchQuery === "" ||
                                 "auto duck voice fade in out missing relocate drag tab compact list view".indexOf(root.searchQuery) !== -1
                        Layout.fillWidth: true
                        Layout.preferredHeight: tier2AudioCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: tier2AudioCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Text {
                                text: qsTr("VOICE AUTO-DUCKING, FADES & LIBRARY ERGONOMICS")
                                color: "#F59E0B"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: 10
                                rowSpacing: 10

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: t2C1.implicitHeight + 22
                                    implicitHeight: t2C1.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: t2C1
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: t2B1.implicitWidth + 12; height: 20; radius: 10
                                            color: "#451A03"; border.color: "#F59E0B"; border.width: 1
                                            Text { id: t2B1; anchors.centerIn: parent; text: qsTr("Voice Auto-Duck"); color: "#FCD34D"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Toggle on/off in Preferences → Audio Ducking; auto-dips SFX when mic crosses threshold (-60 to 0 dB) with configurable release hold and live desktop + Web Remote indicators.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: t2C2.implicitHeight + 22
                                    implicitHeight: t2C2.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: t2C2
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: t2B2.implicitWidth + 12; height: 20; radius: 10
                                            color: "#2B1B4A"; border.color: "#8E2DE2"; border.width: 1
                                            Text { id: t2B2; anchors.centerIn: parent; text: qsTr("Fade-In / Fade-Out"); color: "#E9D5FF"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Non-destructive per-tile fade ramps (0–10s) in Tile Settings → Cue & Waveform, with shaded waveform overlays and Fade tile badges.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: t2C3.implicitHeight + 22
                                    implicitHeight: t2C3.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: t2C3
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: t2B3.implicitWidth + 12; height: 20; radius: 10
                                            color: "#172554"; border.color: "#3B82F6"; border.width: 1
                                            Text { id: t2B3; anchors.centerIn: parent; text: qsTr("Drag-to-Tab & List View"); color: "#93C5FD"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Drag a tile's ⋮⋮ grip onto any tab pill to move (hold Ctrl to copy), or click ☰ List next to Filter for a compact list layout.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: t2C4.implicitHeight + 22
                                    implicitHeight: t2C4.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: t2C4
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: t2B4.implicitWidth + 12; height: 20; radius: 10
                                            color: "#064E3B"; border.color: "#10B981"; border.width: 1
                                            Text { id: t2B4; anchors.centerIn: parent; text: qsTr("Missing File Recovery"); color: "#6EE7B7"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Broken paths show a top recovery banner with batch Relocate Folder… and per-tile Locate… while preserving hotkeys, cues, and fades.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // 2c. Windows 10/11 Audio Routing (WASAPI & Virtual Cable)
                    Rectangle {
                        visible: root.searchQuery === "" ||
                                 "windows wasapi vb-cable voicemeeter vac virtual cable obs direct output".indexOf(root.searchQuery) !== -1
                        Layout.fillWidth: true
                        Layout.preferredHeight: winAudioCol.implicitHeight + 24
                        radius: 8
                        color: "#1E2226"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: winAudioCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: qsTr("WINDOWS 10/11 AUDIO ROUTING (WASAPI & VIRTUAL CABLE)")
                                color: "#3B82F6"
                                font.bold: true
                                font.pointSize: 9
                                font.letterSpacing: 1.0
                            }

                            Text {
                                text: qsTr("• Direct Output & OBS (Zero Extra Drivers): Playback to your headphones or speakers and OBS Application Audio Capture work out of the box.")
                                color: "#CCCCCC"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: qsTr("• Virtual Mic Mixing (Discord / VoIP): Install free VB-Cable (vb-audio.com/Cable/), VoiceMeeter, or VAC. Caster auto-detects paired Input/Output virtual cables, mixes your physical mic + soundboard clips into the cable's Input, and monitors soundboard clips in your headphones simultaneously.")
                                color: "#CCCCCC"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: qsTr("• Copy Device Name: Use the Copy button next to the paired Virtual Cable Output name in Audio Devices to quickly match the exact recording device name in Discord, Zoom, or OBS.")
                                color: "#CCCCCC"
                                font.pointSize: 8.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // 3. Discord & VoIP Configuration Checklist Card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: voipChecklistCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: voipChecklistCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Text {
                                text: qsTr("VoIP & Streaming Configuration Checklist (Discord, OBS, Zoom)")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 10.5
                            }

                            // 3 settings in row
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    RowLayout {
                                        spacing: 6
                                        Text { text: "1️⃣"; font.pixelSize: 12 }
                                        Text {
                                            text: qsTr("Input Device")
                                            color: "#93C5FD"
                                            font.bold: true
                                            font.pointSize: 9
                                        }
                                    }
                                    Text {
                                        text: qsTr("In Discord Settings → Voice & Video, set Input Device to Caster Soundboard Mic (or your Virtual Cable Output on Windows — do not leave on 'Default').")
                                        color: "#CCCCCC"
                                        font.pointSize: 8.5
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    RowLayout {
                                        spacing: 6
                                        Text { text: "2️⃣"; font.pixelSize: 12 }
                                        Text {
                                            text: qsTr("Turn Off Krisp AI")
                                            color: "#F59E0B"
                                            font.bold: true
                                            font.pointSize: 9
                                        }
                                    }
                                    Text {
                                        text: qsTr("Set Noise Suppression to None/Off. Krisp cancels non-vocal audio (music, explosions) making sounds silent to others!")
                                        color: "#CCCCCC"
                                        font.pointSize: 8.5
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    RowLayout {
                                        spacing: 6
                                        Text { text: "3️⃣"; font.pixelSize: 12 }
                                        Text {
                                            text: qsTr("Echo Cancellation")
                                            color: "#93C5FD"
                                            font.bold: true
                                            font.pointSize: 9
                                        }
                                    }
                                    Text {
                                        text: qsTr("Turn off Echo Cancellation and Advanced Voice Activity in Discord if sound clips stutter or cut out prematurely.")
                                        color: "#CCCCCC"
                                        font.pointSize: 8.5
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: "#2C3035"
                            }

                            // Diagnostics Command
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                RowLayout {
                                    spacing: 6
                                    Text { text: "🔍"; font.pixelSize: 12 }
                                    Text {
                                        text: qsTr("Verify PipeWire / PulseAudio Virtual Mic via CLI")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 9
                                    }
                                    Text {
                                        text: qsTr("(Checks if the caster_sink null-sink and loopback source are currently active)")
                                        color: "#7E8590"
                                        font.pointSize: 8
                                    }
                                }

                                TerminalBox {
                                    commandText: "pactl list short sinks | grep caster"
                                }

                                Text {
                                    text: qsTr("Displays caster_sink module ID. You can also view live routing status anytime in Caster Soundboard's Audio Devices and About views.")
                                    color: "#7E8590"
                                    font.pointSize: 8
                                }
                            }
                        }
                    }
                }

                // ========================================================
                // SECTION: Push-to-Talk (PTT) & Mic Automation
                // ========================================================
                ColumnLayout {
                    id: pttSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "ptt")

                    // Section Title
                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#3B82F6"
                        }
                        Text {
                            text: qsTr("Push-to-Talk (PTT) & Mic Automation")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    // 1. Overview & 3-Step Quick Start
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: pttQuickStartCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: pttQuickStartCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 14

                            RowLayout {
                                spacing: 8
                                Text { text: "🎙️"; font.pixelSize: 18 }
                                ColumnLayout {
                                    spacing: 2
                                    Text {
                                        text: qsTr("Auto-Key Voice Chat During Sound Playback")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 11
                                    }
                                    Text {
                                        text: qsTr("Automatically keys up Discord, TeamSpeak, OBS, or in-game voice chat while sound tiles play.")
                                        color: "#9AA0A6"
                                        font.pointSize: 8.5
                                    }
                                }
                            }

                            // 3-Step Cards
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                // Step 1
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 74
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        Rectangle {
                                            width: 24
                                            height: 24
                                            radius: 12
                                            color: "#1E3A8A"
                                            border.color: "#3B82F6"
                                            border.width: 1
                                            Text {
                                                anchors.centerIn: parent
                                                text: "1"
                                                color: "#93C5FD"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                text: qsTr("Capture Key")
                                                color: "#FFFFFF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                            Text {
                                                text: qsTr("Click 🎙️ PTT in top bar and press your key (e.g. V or F24).")
                                                color: "#8E95A0"
                                                font.pointSize: 8
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }

                                // Step 2
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 74
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        Rectangle {
                                            width: 24
                                            height: 24
                                            radius: 12
                                            color: "#1E3A8A"
                                            border.color: "#3B82F6"
                                            border.width: 1
                                            Text {
                                                anchors.centerIn: parent
                                                text: "2"
                                                color: "#93C5FD"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                text: qsTr("Assign to Tab")
                                                color: "#FFFFFF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                            Text {
                                                text: qsTr("Link profile to a tab. The tab displays 🎙️ PTT: KEY.")
                                                color: "#8E95A0"
                                                font.pointSize: 8
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }

                                // Step 3
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 74
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#2C3036"
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        Rectangle {
                                            width: 24
                                            height: 24
                                            radius: 12
                                            color: "#064E3B"
                                            border.color: "#10B981"
                                            border.width: 1
                                            Text {
                                                anchors.centerIn: parent
                                                text: "3"
                                                color: "#6EE7B7"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                text: qsTr("Play Audio")
                                                color: "#FFFFFF"
                                                font.bold: true
                                                font.pointSize: 9
                                            }
                                            Text {
                                                text: qsTr("Play any sound tile. Key holds and tab glows 🟢 TRANSMITTING.")
                                                color: "#8E95A0"
                                                font.pointSize: 8
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // 2. Operating Modes (Side-by-Side Cards)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        // PTT Mode Card
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: pttModeCol.implicitHeight + 24
                            radius: 8
                            color: "#222528"
                            border.color: "#33373B"
                            border.width: 1

                            ColumnLayout {
                                id: pttModeCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                RowLayout {
                                    spacing: 8
                                    Text {
                                        text: qsTr("Push-to-Talk Mode")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 10
                                    }
                                    Rectangle {
                                        width: 52
                                        height: 18
                                        radius: 9
                                        color: "#064E3B"
                                        border.color: "#10B981"
                                        border.width: 1
                                        Text {
                                            anchors.centerIn: parent
                                            text: "HOLD"
                                            color: "#A7F3D0"
                                            font.bold: true
                                            font.pointSize: 7.5
                                        }
                                    }
                                }

                                Text {
                                    text: qsTr("Emulates holding down your PTT key (e.g. KEY_V) while the sound plays, then automatically releases when playback ends. Perfect for Discord or in-game PTT.")
                                    color: "#CCCCCC"
                                    font.pointSize: 8.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                    lineHeight: 1.2
                                }
                            }
                        }

                        // Mute Toggle Mode Card
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: muteModeCol.implicitHeight + 24
                            radius: 8
                            color: "#222528"
                            border.color: "#33373B"
                            border.width: 1

                            ColumnLayout {
                                id: muteModeCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                RowLayout {
                                    spacing: 8
                                    Text {
                                        text: qsTr("Mute Toggle Mode")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 10
                                    }
                                    Rectangle {
                                        width: 48
                                        height: 18
                                        radius: 9
                                        color: "#451A03"
                                        border.color: "#F59E0B"
                                        border.width: 1
                                        Text {
                                            anchors.centerIn: parent
                                            text: "TAP"
                                            color: "#FDE68A"
                                            font.bold: true
                                            font.pointSize: 7.5
                                        }
                                    }
                                }

                                Text {
                                    text: qsTr("Taps your mute key (e.g. KEY_M) once before playing to unmute, and taps it again after playback finishes to re-mute. Ideal for open-mic streamers.")
                                    color: "#CCCCCC"
                                    font.pointSize: 8.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                    lineHeight: 1.2
                                }
                            }
                        }
                    }

                    // 3. Audio Delays & Kernel uinput Card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: pttTechCol.implicitHeight + 28
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: pttTechCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Text {
                                text: qsTr("Timing & OS Driver Settings")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 10.5
                            }

                            // Delays breakdown
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    RowLayout {
                                        spacing: 6
                                        Text { text: "⏱️"; font.pixelSize: 12 }
                                        Text {
                                            text: qsTr("Audio Delay Buffer (Lead-In)")
                                            color: "#93C5FD"
                                            font.bold: true
                                            font.pointSize: 9
                                        }
                                    }
                                    Text {
                                        text: qsTr("Delays audio playback by 50–200 ms after pressing PTT. Gives Discord time to open the mic channel so the first syllable is never chopped.")
                                        color: "#CCCCCC"
                                        font.pointSize: 8.5
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    RowLayout {
                                        spacing: 6
                                        Text { text: "⏱️"; font.pixelSize: 12 }
                                        Text {
                                            text: qsTr("PTT Release Delay (Tail)")
                                            color: "#93C5FD"
                                            font.bold: true
                                            font.pointSize: 9
                                        }
                                    }
                                    Text {
                                        text: qsTr("Holds PTT down for 100–300 ms after the sound finishes. Prevents abrupt cutoff of room reverberations and speech echoes.")
                                        color: "#CCCCCC"
                                        font.pointSize: 8.5
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: "#2C3035"
                            }

                            // Linux /dev/uinput command
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                RowLayout {
                                    spacing: 6
                                    Text { text: "⌨️"; font.pixelSize: 12 }
                                    Text {
                                        text: qsTr("Linux /dev/uinput Hardware Permissions")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 9
                                    }
                                    Text {
                                        text: qsTr("(Enables key injection in full-screen games & Flatpaks without window focus)")
                                        color: "#7E8590"
                                        font.pointSize: 8
                                    }
                                }

                                TerminalBox {
                                    commandText: "sudo usermod -aG input $USER"
                                }

                                Text {
                                    text: qsTr("Run once in terminal, then log out and back in. Check status anytime in the About view (PTT Automation Driver: ✓ Ready).")
                                    color: "#7E8590"
                                    font.pointSize: 8
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: "#2C3035"
                            }

                            // Windows SendInput note
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                RowLayout {
                                    spacing: 6
                                    Text { text: "🪟"; font.pixelSize: 12 }
                                    Text {
                                        text: qsTr("Windows Native SendInput")
                                        color: "#FFFFFF"
                                        font.bold: true
                                        font.pointSize: 9
                                    }
                                    Text {
                                        text: qsTr("(Zero extra driver setup or permissions required)")
                                        color: "#7E8590"
                                        font.pointSize: 8
                                    }
                                }

                                Text {
                                    text: qsTr("On Windows 10/11, Push-to-Talk uses native SendInput virtual keystrokes automatically. To trigger PTT inside a game running as Administrator, run Caster Soundboard as Administrator too (Windows UIPI).")
                                    color: "#CCCCCC"
                                    font.pointSize: 8.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }

                    // 4. Discord Pro-Tip Callout Card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: discordTipCol.implicitHeight + 20
                        radius: 8
                        color: "#231B15"
                        border.color: "#B45309"
                        border.width: 1

                        RowLayout {
                            id: discordTipCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 12

                            Text {
                                text: "⚠️"
                                font.pixelSize: 20
                                Layout.alignment: Qt.AlignVCenter
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    text: qsTr("Critical Discord Voice Setting: Disable Krisp Noise Suppression")
                                    color: "#FDE68A"
                                    font.bold: true
                                    font.pointSize: 9.5
                                }
                                Text {
                                    text: qsTr("In Discord <i>Settings → Voice & Video</i>, set <b>Noise Suppression</b> to <b>None / Off</b>. Discord's Krisp filter detects soundboard music, memes, and sound effects as background noise and completely mutes them for other voice chat participants!")
                                    color: "#D1D5DB"
                                    font.pointSize: 8.5
                                    textFormat: Text.RichText
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }

                // ========================================================
                // SECTION: Web Remote Touch Control & Browser Interface
                // ========================================================
                ColumnLayout {
                    id: webSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "web")

                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#8E2DE2"
                        }
                        Text {
                            text: qsTr("Web Remote Control & Touch Surface")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: webDocCol.implicitHeight + 24
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: webDocCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Text {
                                text: qsTr("Control Caster Soundboard wirelessly from any phone, tablet, or browser on your LAN via HTTP + Server-Sent Events:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            TerminalBox {
                                commandText: "http://<computer-ip>:5052  (Default credentials: caster / caster)"
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: 10
                                rowSpacing: 10

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: webC1.implicitHeight + 22
                                    implicitHeight: webC1.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: webC1
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: webB1.implicitWidth + 12; height: 20; radius: 10
                                            color: "#064E3B"; border.color: "#10B981"; border.width: 1
                                            Text { id: webB1; anchors.centerIn: parent; text: qsTr("Touch Grid & Live SSE"); color: "#6EE7B7"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Authentic tile colors, playing halos, Ducking & Stop All, live AUTO-DUCK & PTT badges, and instant desktop sync.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: webC2.implicitHeight + 22
                                    implicitHeight: webC2.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: webC2
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: webB2.implicitWidth + 12; height: 20; radius: 10
                                            color: "#2B1B4A"; border.color: "#A855F7"; border.width: 1
                                            Text { id: webB2; anchors.centerIn: parent; text: qsTr("3-Channel Mixer Drawer"); color: "#E9D5FF"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Tap Mixer in the header for live MIC, SFX, and MON mute toggles & volume sliders.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: webC3.implicitHeight + 22
                                    implicitHeight: webC3.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: webC3
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: webB3.implicitWidth + 12; height: 20; radius: 10
                                            color: "#172554"; border.color: "#3B82F6"; border.width: 1
                                            Text { id: webB3; anchors.centerIn: parent; text: qsTr("Instant Tile Filter"); color: "#93C5FD"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("Press Ctrl+F or / (or tap the search bar) to filter sound tiles by name or hotkey.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: webC4.implicitHeight + 22
                                    implicitHeight: webC4.implicitHeight + 22
                                    radius: 6
                                    color: "#181A1D"
                                    border.color: "#33383E"
                                    border.width: 1
                                    ColumnLayout {
                                        id: webC4
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                                        spacing: 6
                                        Rectangle {
                                            implicitWidth: webB4.implicitWidth + 12; height: 20; radius: 10
                                            color: "#451A03"; border.color: "#F59E0B"; border.width: 1
                                            Text { id: webB4; anchors.centerIn: parent; text: qsTr("Protected Endpoints"); color: "#FCD34D"; font.bold: true; font.pointSize: 8 }
                                        }
                                        Text {
                                            text: qsTr("HTTP Basic Auth + X-Caster-Remote: 1 CSRF protection on all POST actions.")
                                            color: "#9CA3AF"; font.pointSize: 8.5; wrapMode: Text.WordWrap; Layout.fillWidth: true
                                        }
                                    }
                                }
                            }

                            OscRow { method: "GET /"; desc: qsTr("Serves the single-page responsive touch interface") }
                            OscRow { method: "GET /api/state"; desc: qsTr("Returns JSON snapshot of tabs, tiles, playback states, auto-ducking, and mixer levels") }
                            OscRow { method: "GET /events"; desc: qsTr("Server-Sent Events push stream for instant state synchronization") }
                            OscRow { method: "POST /api/toggle/<tab>/<tile>"; desc: qsTr("Toggles playback on a specific sound tile") }
                            OscRow { method: "POST /api/stopAll"; desc: qsTr("Panic-stops all playing sounds across all tabs") }
                            OscRow { method: "POST /api/duck"; desc: qsTr("Toggles audio ducking attenuation") }
                            OscRow { method: "POST /api/tab/<tab>"; desc: qsTr("Switches the active soundboard tab") }
                            OscRow { method: "POST /api/mixer/<channel>/mute"; desc: qsTr("Toggles mute on mic, sfx, or monitor") }
                            OscRow { method: "POST /api/mixer/<channel>/volume/<0-150>"; desc: qsTr("Sets channel volume percentage (0–100 for direct SFX)") }
                        }
                    }
                }

                // ========================================================
                // SECTION: Model Context Protocol (MCP) AI Server
                // ========================================================
                ColumnLayout {
                    id: mcpSection
                    Layout.fillWidth: true
                    spacing: 14
                    visible: (root.activeCategory === "all" || root.activeCategory === "mcp")

                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 4
                            height: 20
                            radius: 2
                            color: "#8E2DE2"
                        }
                        Text {
                            text: qsTr("Model Context Protocol (MCP) AI Server")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 14
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: "#2C3035"
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: mcpDocCol.implicitHeight + 24
                        radius: 8
                        color: "#222528"
                        border.color: "#33373B"
                        border.width: 1

                        ColumnLayout {
                            id: mcpDocCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Text {
                                text: qsTr("Native JSON-RPC 2.0 <b>Model Context Protocol (MCP)</b> server over HTTP/SSE and stdio for <b>Claude Desktop</b>, <b>Antigravity</b>, and <b>Cursor</b>—supporting state snapshots, tile playback, 3-channel mixer control, ducking, and LUFS loudness normalization:")
                                color: "#AAAAAA"
                                font.pointSize: 9
                                textFormat: Text.RichText
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            TerminalBox {
                                commandText: "http://127.0.0.1:5055/sse  (JSON-RPC POST endpoint: http://127.0.0.1:5055/message)"
                            }

                            Text {
                                text: qsTr("<b>Claude Desktop & Stdio Bridge Configuration:</b><br/>To connect Claude Desktop or command-line MCP clients, add the bundled Node.js stdio bridge (<code>scripts/caster-mcp.js</code>) to your configuration:")
                                color: "#CCCCCC"
                                font.pointSize: 9
                                textFormat: Text.RichText
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            TerminalBox {
                                commandText: "node /path/to/CasterSoundboard/scripts/caster-mcp.js"
                            }

                            Text {
                                text: qsTr("<b>Available Native MCP AI Tools:</b>")
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 10
                                Layout.topMargin: 4
                            }

                            McpToolRow { toolName: "caster_get_state"; desc: qsTr("Returns JSON snapshot of all tabs, tiles, playback states, mute/LUFS/hotkey settings, and ducking") }
                            McpToolRow { toolName: "caster_trigger_sound"; desc: qsTr("Toggles or plays a sound tile by tab/tile index or title search query") }
                            McpToolRow { toolName: "caster_stop_all"; desc: qsTr("Emergency panic stop: silences all active audio channels across all tabs") }
                            McpToolRow { toolName: "caster_set_ducking"; desc: qsTr("Enables or disables audio ducking attenuation for voiceover commentary") }
                            McpToolRow { toolName: "caster_switch_tab"; desc: qsTr("Switches the active sound bank tab by index or tab name") }
                            McpToolRow { toolName: "caster_set_volume"; desc: qsTr("Sets master soundboard playback volume level (0.0 to 1.0)") }
                            McpToolRow { toolName: "caster_get_audio_routing"; desc: qsTr("Inspects PipeWire/PulseAudio endpoints, virtual mic routing status, and MIC/SFX/MON mixer state") }
                            McpToolRow { toolName: "caster_set_mixer"; desc: qsTr("Adjusts volume (0.0 to 1.5) and mute/unmute state independently for mic, sfx, or monitor") }
                            McpToolRow { toolName: "caster_set_normalization"; desc: qsTr("Enables/disables EBU R128 LUFS auto-normalization, sets target LUFS (-24 to -6), or analyzes tiles") }
                        }
                    }
                }
            }
        }
    }

    // --- REUSABLE COMPONENTS ---

    // Category Filter Pill Component
    component FilterPill : Rectangle {
        property string label: ""
        property string catId: ""

        width: pillText.implicitWidth + 24
        height: 36
        radius: 18
        color: root.activeCategory === catId ? "#8E2DE2" : (pillMouse.containsMouse ? "#2E3338" : "#222528")
        border.color: root.activeCategory === catId ? "#A855F7" : "#383E44"
        border.width: 1

        Behavior on color { ColorAnimation { duration: 100 } }

        Text {
            id: pillText
            anchors.centerIn: parent
            text: parent.label
            color: root.activeCategory === catId ? "#FFFFFF" : "#AAAAAA"
            font.bold: root.activeCategory === catId
            font.pointSize: 9
        }

        MouseArea {
            id: pillMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.activeCategory = parent.catId
        }
    }

    // Terminal Code Snippet Box Component
    component TerminalBox : Rectangle {
        id: termItem
        property string commandText: ""

        Layout.fillWidth: true
        Layout.preferredHeight: 38
        radius: 6
        color: "#131518"
        border.color: "#2C3136"
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            spacing: 8

            Text {
                text: "$"
                color: "#4EBA6F"
                font.bold: true
                font.family: "Monospace"
                font.pointSize: 9
            }

            Text {
                Layout.fillWidth: true
                text: termItem.commandText
                color: "#E2E8F0"
                font.family: "Monospace"
                font.pointSize: 9
                elide: Text.ElideRight
            }

            Button {
                Layout.preferredHeight: 26
                Layout.preferredWidth: 64
                flat: true
                onClicked: root.copyText(termItem.commandText)
                background: Rectangle {
                    color: parent.hovered ? "#2D3339" : "#1E2226"
                    radius: 4
                    border.color: "#3A4148"
                    border.width: 1
                }
                contentItem: Text {
                    text: qsTr("Copy")
                    color: parent.hovered ? "#FFFFFF" : "#B0B7C0"
                    font.bold: true
                    font.pointSize: 8
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    // CLI Argument Card Component
    component CliCard : Rectangle {
        id: cardItem
        property string optFlag: ""
        property string optParams: ""
        property string optBadge: ""
        property color badgeColor: "#8E2DE2"
        property string description: ""
        property string exampleCommand: ""

        visible: {
            if (root.searchQuery === "") return true;
            var q = root.searchQuery;
            return optFlag.toLowerCase().indexOf(q) !== -1 ||
                   description.toLowerCase().indexOf(q) !== -1 ||
                   exampleCommand.toLowerCase().indexOf(q) !== -1 ||
                   optBadge.toLowerCase().indexOf(q) !== -1;
        }

        Layout.fillWidth: true
        Layout.preferredHeight: cardCol.implicitHeight + 24
        radius: 8
        color: "#222528"
        border.color: "#33373B"
        border.width: 1

        ColumnLayout {
            id: cardCol
            anchors.fill: parent
            anchors.margins: 14
            spacing: 8

            // Top row: Flag, badge, params
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    text: cardItem.optFlag
                    color: "#00D2FF"
                    font.bold: true
                    font.family: "Monospace"
                    font.pointSize: 11
                }

                Text {
                    text: cardItem.optParams
                    color: "#888888"
                    font.italic: true
                    font.pointSize: 9
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }

                Rectangle {
                    width: badgeText.implicitWidth + 14
                    height: 20
                    radius: 10
                    color: Qt.rgba(cardItem.badgeColor.r, cardItem.badgeColor.g, cardItem.badgeColor.b, 0.2)
                    border.color: cardItem.badgeColor
                    border.width: 1

                    Text {
                        id: badgeText
                        anchors.centerIn: parent
                        text: cardItem.optBadge
                        color: cardItem.badgeColor
                        font.bold: true
                        font.pointSize: 8
                    }
                }
            }

            // Description
            Text {
                text: cardItem.description
                color: "#CCCCCC"
                font.pointSize: 9
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                lineHeight: 1.2
            }

            // Example command
            TerminalBox {
                commandText: cardItem.exampleCommand
            }
        }
    }

    // Shortcut Row Component
    component ShortcutRow : Rectangle {
        id: scRow
        property string key: ""
        property string action: ""

        visible: {
            if (root.searchQuery === "") return true;
            var q = root.searchQuery;
            return key.toLowerCase().indexOf(q) !== -1 || action.toLowerCase().indexOf(q) !== -1;
        }

        Layout.fillWidth: true
        Layout.preferredHeight: 34
        color: "transparent"

        RowLayout {
            anchors.fill: parent
            spacing: 12

            Rectangle {
                Layout.preferredWidth: 100
                Layout.preferredHeight: 26
                radius: 4
                color: "#181A1B"
                border.color: "#4A525D"
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: scRow.key
                    color: "#00D2FF"
                    font.bold: true
                    font.family: "Monospace"
                    font.pointSize: 9
                }
            }

            Text {
                Layout.fillWidth: true
                text: scRow.action
                color: "#E2E8F0"
                font.pointSize: 9
                elide: Text.ElideRight
            }
        }
    }

    // OSC Row Component
    component OscRow : Rectangle {
        id: oscItem
        property string method: ""
        property string desc: ""

        visible: {
            if (root.searchQuery === "") return true;
            var q = root.searchQuery;
            return method.toLowerCase().indexOf(q) !== -1 || desc.toLowerCase().indexOf(q) !== -1;
        }

        Layout.fillWidth: true
        Layout.preferredHeight: 34
        color: "transparent"

        RowLayout {
            anchors.fill: parent
            spacing: 12

            Rectangle {
                Layout.preferredWidth: 200
                Layout.preferredHeight: 26
                radius: 4
                color: "#131518"
                border.color: "#343940"
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: oscItem.method
                    color: "#4EBA6F"
                    font.bold: true
                    font.family: "Monospace"
                    font.pointSize: 9
                }
            }

            Text {
                Layout.fillWidth: true
                text: oscItem.desc
                color: "#CCCCCC"
                font.pointSize: 9
                elide: Text.ElideRight
            }
        }
    }

    // MCP Tool Row Component
    component McpToolRow : Rectangle {
        id: mcpItem
        property string toolName: ""
        property string desc: ""

        visible: {
            if (root.searchQuery === "") return true;
            var q = root.searchQuery;
            return toolName.toLowerCase().indexOf(q) !== -1 || desc.toLowerCase().indexOf(q) !== -1;
        }

        Layout.fillWidth: true
        Layout.preferredHeight: 34
        color: "transparent"

        RowLayout {
            anchors.fill: parent
            spacing: 12

            Rectangle {
                Layout.preferredWidth: 230
                Layout.preferredHeight: 26
                radius: 4
                color: "#1C1728"
                border.color: "#8E2DE2"
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: mcpItem.toolName
                    color: "#C084FC"
                    font.bold: true
                    font.family: "Monospace"
                    font.pointSize: 9
                }
            }

            Text {
                Layout.fillWidth: true
                text: mcpItem.desc
                color: "#CCCCCC"
                font.pointSize: 9
                elide: Text.ElideRight
            }
        }
    }
}
