<p align="center">
  <img src="docs/img/social-preview.png" alt="Caster Soundboard — Touch-first soundboard & live PipeWire virtual mic mixer" width="100%">
</p>

<p align="center">
  <b>A modern, touch-first soundboard designed for podcasters, live streamers, broadcasters, and tabletop gamers.</b>
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-LGPL%20v3.0-blue.svg" alt="License: LGPL-3.0"></a>
  <img src="https://img.shields.io/badge/Qt-6.8%20%7C%20QML-41CD52.svg?logo=qt" alt="Qt 6">
  <img src="https://img.shields.io/badge/Audio-PipeWire%20%2F%20PulseAudio%20%2F%20WASAPI-orange.svg" alt="Audio Backend">
  <img src="https://img.shields.io/badge/Platform-Linux%20%26%20Windows%2010%2F11-informational.svg" alt="Platform">
  <a href="https://covarianttensor.github.io/flatpak-repo/"><img src="https://img.shields.io/badge/Flatpak-CovariantTensor%20Repo-4A90E2.svg?logo=flatpak&logoColor=white" alt="Flatpak Repo"></a>
  <a href="https://copr.fedorainfracloud.org/coprs/covarianttensor/castersoundboard/"><img src="https://copr.fedorainfracloud.org/coprs/covarianttensor/castersoundboard/package/castersoundboard/status_image/last_build.png" alt="Fedora COPR"></a>
  <a href="https://launchpad.net/~covarianttensor/+archive/ubuntu/castersoundboard"><img src="https://img.shields.io/badge/Ubuntu%20PPA-noble%20%26%20resolute-E95420.svg?logo=ubuntu&logoColor=white" alt="Ubuntu PPA"></a>
</p>

---

## Overview

**Caster Soundboard** is a fast, tactile audio playback tool engineered for live broadcast environments. Built with a high-performance **C++ engine** and a fluid **Qt 6 / QML touch interface**, Caster Soundboard allows you to trigger clips, jingles, sound effects, and background music loops instantly.

It features integrated **virtual microphone audio routing**, enabling you to pipe your voice and soundboard clips directly into VoIP applications like **Discord, OBS Studio, Zoom, and Twitch** without needing external mixer hardware or messy patch cables.

---

## Screenshots

### Main Soundboard Grid
> Fluid multi-tab sound banks with `⋮⋮` drag-to-tab reorganization (`Ctrl` to copy), real-time waveform progress, `CUE` and `Fade` badges, dedicated volume sliders, looping controls, customizable hotkey indicators, `☰ List` / `Grid` view switch, instant `Ctrl+F` search bar access, `Ducking AUTO` badge, and the live 3-channel bottom mixer bar (**MIC**, **SFX**, **MON**) with LED activity meters.

![Main Soundboard Grid](docs/img/screenshot_main.png)

### Compact List View & Missing File Recovery
> Switch any tab to **Compact List View** (`☰ List`) for dense libraries with inline playback, volume, and drag-to-tab support. Broken file paths are automatically flagged with a project-wide recovery banner (`Relocate Folder…` / `Re-check`) and per-tile `Locate…` buttons that preserve hotkeys, cues, and fades.

![Compact List View and Missing File Recovery](docs/img/screenshot_compact_list.png)

### Instant Search & Filter (`Ctrl+F`) & Slim Mixer Bar
> Fast live tile filtering across the active sound bank (configurable in Preferences, `Ctrl+F` by default) paired with the optional **Slim 1-Row** bottom mixer layout for compact vertical screen space.

![Instant Search Filter and Slim Mixer Bar](docs/img/screenshot_search_filter.png)

### Push-to-Talk (PTT) & Mic Automation
> Linux kernel-level `/dev/uinput` and Windows native `SendInput` virtual keyboard automation that automatically keys up Discord, OBS, or games during sound playback with configurable pre/post delay buffers.

![Push-to-Talk and Mic Automation Dialog](docs/img/screenshot_ptt_dialog.png)

### Tile Settings, Waveform Cue Trimming & Fades
> Non-destructive intro/outro cue trimming and per-tile fade-in/fade-out ramps (`0–10s`) with interactive drag handles, shaded waveform fade overlays, live scrubbing, per-tile LUFS loudness analysis, color theming, and playback trigger modes.

![Tile Settings and Cue Waveform Editor](docs/img/screenshot_tile_drawer.png)

### Virtual Audio Routing & Signal Flow
> Interactive orthogonal circuit diagram visualizing your physical mic, soundboard audio mix node, virtual microphone endpoints, and monitor output—complete with independent channel mute toggles, `0%–150%` level sliders, and live LED voice/SFX/monitor activity meters.

![Audio Devices and Virtual Microphone Flow](docs/img/screenshot_audio_routing.png)

### Touch-Friendly Web Remote Surface
> Responsive local HTTP/SSE control surface for triggering sounds, filtering clips (`Ctrl+F`), adjusting the collapsible **3-channel mixer drawer** (`MIC` / `SFX` / `MON`), monitoring live **Voice Auto-Ducking** (`AUTO-DUCK`) & **PTT** indicators, panic-stopping, and ducking audio from any phone, tablet, or browser.

<p align="center">
  <img src="docs/img/screenshot_web_remote.png" alt="Local Web Remote Control Surface" width="600">
</p>

### Interactive Documentation & CLI Guide
> Comprehensive in-app guide covering CLI automation flags, global keyboard shortcut scopes, 3-channel mixer & LUFS audio, voice auto-ducking & fades, OSC endpoints, Web Remote, and MCP AI integration.

![Embedded Documentation and CLI Guide](docs/img/screenshot_docs.png)

### Preferences & Workspace Settings
> Manual & voice-activated **Auto-Ducking** controls (threshold in dB with live mic readout, release hold, and on/off toggle), EBU R128 LUFS auto-loudness normalization, Audio Activity Meter & Bottom Mixer layout selector (**Compact 2-Row** vs. **Slim 1-Row**), sound tile hotkey scoping, configurable search shortcut, and Shared Hotkey Modes.

![Preferences and Settings](docs/img/screenshot_preferences.png)

### Desktop System Tray & Background Servers
> Native Linux D-Bus (`StatusNotifierItem`) and Windows system tray (`Shell_NotifyIconW`) integration with minimize/close-to-tray behavior alongside configurable Web Remote and MCP server controls.

![Desktop System Tray and Background Servers](docs/img/screenshot_preferences_tray.png)

### About & System Diagnostics
> Real-time project persistence tracking, audio subsystem health, system diagnostics, and community issue reporting.

![About and System Information](docs/img/screenshot_about.png)

---

## Key Features

- **Touch-First Grid & Compact List View**: Resizable tile grid with zoom slider, horizontal & vertical touch scrolling, `⋮⋮` drag-to-tab tile moving (`Ctrl` to copy), optional dense **Compact List View** (`☰ List`), and seamless file drag-and-drop.
- **Missing File Recovery**: Automatically flags broken audio paths with a top recovery banner, batch **Relocate Folder…** scanning, and per-tile **Locate…** buttons while keeping hotkeys, cues, and fades intact.
- **Instant Search & Filter (`Ctrl+F`)**: Configurable search shortcut (`Ctrl+F` by default) to filter tiles in real time by name, hotkey, or filename within the active sound bank without interrupting playback.
- **3-Channel Live Mixer & LED Audio Meters**: Independent `0%–150%` volume sliders, quick mute toggles, and responsive peak LED meters for **MIC**, **SFX**, and **MON** channels—both in the Audio Routing view and a persistent bottom mixer bar (**Compact 2-Row** or **Slim 1-Row** layout).
- **Virtual Microphone (PipeWire / PulseAudio / WASAPI)**: On **Linux**, automatically merges your hardware microphone with soundboard clips into a first-class virtual audio input recognized by Discord, OBS, Zoom, and WebRTC browsers. On **Windows 10/11**, supports Direct Output and **OBS Application Audio Capture** out of the box, plus automatic pairing with **VB-Cable**, **VoiceMeeter**, or **Virtual Audio Cable (VAC)** for dual-output headphone monitoring and software mic/SFX mixing.
- **LUFS Auto-Loudness Normalization**: EBU R128 loudness measurement via `ffmpeg` and automatic gain normalization so clips play at consistent perceived volume across your project.
- **Hardware & Software Video Decoding**: Automatic startup GPU video-decode probe with safe software fallback and a Preferences toggle for reliable video tile previews across GPUs and VMs.
- **Waveform Sweeper, Cue Editing & Fades**: Visual audio waveform rendering with dual interactive drag handles for non-destructive intro/outro cue trimming, loop playback, and per-tile **Fade-In / Fade-Out** ramps (`0–10s`) with shaded waveform overlays.
- **Sound Banks, Flexible Hotkeys & Shared Hotkey Modes**: Support for multiple tabs with customizable hotkey scopes (**Bank Mode** to reuse keys across tabs, or **All Tabs** mode), plus configurable **Shared Hotkey Behavior** (**First Match**, **Cycle Next**, **Play Random**, or **Play All**) when multiple tiles share one key.
- **Global Shortcuts (Wayland XDG Portal & Windows 10/11)**: Native `org.freedesktop.portal.GlobalShortcuts` support on Linux (KDE Plasma, GNOME 48+, Hyprland) — including 12 reusable Active-Tab Bank Slots for `F13`–`F24` macro pads and automatic PTT key-conflict detection — plus non-blocking Windows Global Hotkeys (`WH_KEYBOARD_LL`) active while unfocused or minimized (with a Preferences toggle; games running as Administrator require Caster to run elevated due to Windows UIPI).
- **Native System Tray & Close-to-Tray**: Persistent desktop tray icon via Linux D-Bus (`StatusNotifierItem`) and native Windows system tray (`Shell_NotifyIconW`) for quick show/hide, status visibility, and optional minimize-to-tray on window close.
- **Push-to-Talk (PTT) & Mic Automation**: Linux kernel-level `/dev/uinput` and Windows native `SendInput` virtual keyboard automation that automatically keys up Discord, OBS, or in-game PTT (or toggles mic mute) during sound playback with customizable pre/post delay buffers.
- **Manual & Voice-Activated Audio Ducking**: Toggle manual ducking (`Ctrl+D`) or enable **Voice-Activated Auto-Ducking** in Preferences with a tunable microphone threshold (`-60` to `0 dB`), live mic dB readout, configurable release hold, smooth gain ramps, and live status indicators across the desktop app and Web Remote.
- **Panic Button**: Instant stop-all shortcut (`Ctrl+Space`) to silence all active audio channels immediately and release any active PTT transmissions.
- **Web Remote Control Surface**: Built-in HTTP/SSE server (`port 5052`) with live tile search (`Ctrl+F`), real-time playback halos, live **Voice Auto-Ducking** (`AUTO-DUCK`) & **PTT** indicators, and a collapsible 3-channel mixer drawer (**MIC**, **SFX**, **MON** mute & volume sliders) accessible from any smartphone or browser on your local network.
- **Model Context Protocol (MCP)**: Native JSON-RPC 2.0 MCP server (`port 5055` / stdio) with 9 tools allowing AI assistants (Claude Desktop, Antigravity, Cursor) to inspect soundboard state, trigger clips, control ducking, adjust the 3-channel mixer (`caster_set_mixer`), and configure EBU R128 LUFS auto-normalization (`caster_set_normalization`).
- **Open Sound Control (OSC)**: Two-way OSC UDP server (`port 8000`) compatible with TouchOSC (includes bundled layouts in [`TouchOSC-Layouts/`](TouchOSC-Layouts/)).
- **Headless Mode & Tray Autostart**: Run as a zero-GUI background audio server (`--headless`), or launch tucked silently into your system tray (`--start-minimized`).

---

## Installation & Distribution

Caster Soundboard supports Windows 10/11 and multiple universal Linux packaging formats:

### 1. Windows 10/11 (Portable `.zip`)
Download `CasterSoundboard-*-win64-portable.zip` from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest), extract it to a folder of your choice, and launch `CasterSoundboard.exe` (includes the Qt 6.8 runtime and bundled `ffmpeg.exe`).

- **SmartScreen Notice:** Unsigned community builds may trigger a Windows SmartScreen prompt on first launch — click **More info → Run anyway**.
- **Virtual Mic Routing (Optional):** Direct Output and **OBS Application Audio Capture** work immediately with no extra drivers. For **Discord, Zoom, or VoIP** virtual microphone mixing with simultaneous headphone monitoring, install the free [VB-Cable](https://vb-audio.com/Cable/) (or VoiceMeeter / VAC), select it in **Audio Devices**, and choose `CABLE Output` as your input device in Discord/OBS.
- **Build from Source on Windows:** With Visual Studio 2022 (MSVC), Qt 6.8+, CMake, and Ninja installed, run:
  ```powershell
  .\scripts\build-windows.ps1
  ```

### 2. AppImage (Standalone Portable)
No installation required. Download the pre-built `.AppImage` from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest), make it executable, and run:
```bash
chmod +x CasterSoundboard-*-x86_64.AppImage
./CasterSoundboard-*-x86_64.AppImage
```

To compile a standalone AppImage locally:
```bash
./scripts/build-appimage.sh
```

### 3. Flatpak (Universal Linux — KDE Discover & GNOME Software)

#### Option A: Official CovariantTensor Flatpak Repository (Recommended — Automatic Updates)
Add the independent **CovariantTensor Apps** Flatpak repository once to install and receive automatic updates directly inside **KDE Discover**, **GNOME Software**, or the terminal:

- **Graphical (KDE Discover / GNOME Software):** Download and open [`covarianttensor.flatpakrepo`](https://covarianttensor.github.io/flatpak-repo/covarianttensor.flatpakrepo) (or visit the [Repository Page](https://covarianttensor.github.io/flatpak-repo/)).
- **Command Line:**
```bash
flatpak remote-add --if-not-exists covarianttensor \
  https://covarianttensor.github.io/flatpak-repo/covarianttensor.flatpakrepo
flatpak install covarianttensor io.github.covarianttensor.CasterSoundboard
flatpak run io.github.covarianttensor.CasterSoundboard
```

#### Option B: Standalone `.flatpak` Bundle
Download the `.flatpak` bundle from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest):
```bash
flatpak install --user CasterSoundboard-*-x86_64.flatpak
flatpak run io.github.covarianttensor.CasterSoundboard
```

Or build from source using `flatpak-builder`:
```bash
./scripts/build-flatpak.sh
```

### 4. Debian / Ubuntu (.deb & PPA)

#### Option A: Ubuntu PPA (Automatic updates on Ubuntu 24.04 LTS+)
```bash
sudo add-apt-repository ppa:covarianttensor/castersoundboard
sudo apt update
sudo apt install castersoundboard
```

#### Option B: Standalone `.deb` Package
Download the pre-built `.deb` package from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest) and install via `apt`:
```bash
sudo apt install ./castersoundboard_*.deb
```

To compile and package a `.deb` locally with CPack:
```bash
./scripts/build-deb.sh
```

### 5. Fedora / RHEL / openSUSE (.rpm & COPR)

#### Option A: Fedora COPR (Automatic updates on Fedora 40+)
```bash
sudo dnf copr enable covarianttensor/castersoundboard
sudo dnf install castersoundboard
```

#### Option B: Standalone `.rpm` Package
Download the pre-built `.rpm` package from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest) and install via `dnf` or `zypper`:
```bash
# Fedora / RHEL
sudo dnf install ./castersoundboard-*.rpm

# openSUSE
sudo zypper install ./castersoundboard-*.rpm
```

To compile and package an `.rpm` or Source RPM (`.src.rpm`) locally:
```bash
./scripts/build-rpm.sh
./scripts/build-srpm.sh
```

### 6. Snap (Universal Linux / Ubuntu App Center)
Download the pre-built `.snap` package from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest) and install via `snap`:
```bash
sudo snap install --dangerous castersoundboard_*.snap
```

To compile a Snap package locally with Snapcraft:
```bash
./scripts/build-snap.sh
```

### 7. Arch Linux / Manjaro / CachyOS (.pkg.tar.zst)

#### Option A: Pre-built Native Package
Download the pre-built `.pkg.tar.zst` package from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest) and install via `pacman`:
```bash
sudo pacman -U castersoundboard-*.pkg.tar.zst
```

#### Option B: Build and install locally
```bash
./scripts/build-arch.sh
sudo pacman -U castersoundboard-*.pkg.tar.zst
```

Or build via `dist/aur/PKGBUILD`:
```bash
cd dist/aur
makepkg -si
```

### 8. Void Linux (XBPS)

#### Option A: Pre-built Native Package
Download the pre-built `.xbps` package (`castersoundboard-*.xbps`) from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest).

**Using `xbps-rindex` (Standard):**
```bash
# Index the directory containing the downloaded package:
xbps-rindex -a castersoundboard-*.xbps

# Install from the local directory repository:
sudo xbps-install -R . castersoundboard
```

**Or using `xdowngrade` (from `xtools`):**
```bash
sudo xdowngrade castersoundboard-*.xbps
```

#### Option B: Build via xbps-src
```bash
# Automated local build:
./scripts/build-void.sh
xbps-rindex -a castersoundboard-*.xbps
sudo xbps-install -R . castersoundboard
```

Or using an existing `void-packages` tree:
```bash
# 1. Copy the template into your void-packages clone:
mkdir -p srcpkgs/castersoundboard
cp dist/void/template srcpkgs/castersoundboard/

# 2. Build the binary package:
./xbps-src pkg castersoundboard

# 3. Install the generated package:
sudo xbps-install -R hostdir/binpkgs castersoundboard
# Or using the xbps-src shortcut:
./xbps-src xi castersoundboard
```

### 9. NixOS / Nix Flakes

#### Option A: Try Without Installing
Run directly via Nix Flakes:
```bash
nix run github:covarianttensor/CasterSoundboard
```

#### Option B: Imperative User Install
Install into your user Nix profile:
```bash
nix profile install github:covarianttensor/CasterSoundboard
```

#### Option C: Declarative NixOS Configuration (`flake.nix`)
Add Caster Soundboard as a flake input (following your system `nixpkgs` to avoid duplicate Qt 6 downloads) and install either via `packages.${pkgs.stdenv.hostPlatform.system}.default` or `overlays.default`:
```nix
# flake.nix
{
  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    castersoundboard = {
      url = "github:covarianttensor/CasterSoundboard";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };

  outputs = { nixpkgs, castersoundboard, ... }: {
    nixosConfigurations.myhost = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        ({ pkgs, ... }: {
          # Option 1: Install package directly from flake output
          environment.systemPackages = [
            castersoundboard.packages.${pkgs.stdenv.hostPlatform.system}.default
          ];

          # Option 2: Or use the overlay and install `pkgs.castersoundboard`
          # nixpkgs.overlays = [ castersoundboard.overlays.default ];
          # environment.systemPackages = [ pkgs.castersoundboard ];

          # Optional: Required only for kernel-level Push-to-Talk (/dev/uinput)
          hardware.uinput.enable = true;
          users.users.<your-username>.extraGroups = [ "uinput" ];
        })
      ];
    };
  };
}
```

### 10. Native Build from Source (CMake)
Build and install natively on any Linux distribution (Ubuntu, Debian, Fedora, Arch):

#### Prerequisites
- C++17 compiler (GCC 9+ or Clang 10+)
- CMake 3.16+
- Qt 6.5+ (`qt6-base`, `qt6-declarative`, `qt6-quickcontrols2`, `qt6-multimedia`, `qt6-network`)
- FFmpeg (for waveform extraction and multi-codec playback)
- PulseAudio / PipeWire (`pulseaudio-utils`)

```bash
# Clone the repository
git clone https://github.com/covarianttensor/CasterSoundboard.git
cd CasterSoundboard

# Configure and compile
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# Run tests
ctest --test-dir build --output-on-failure

# Install to system (optional)
sudo cmake --install build
```

---

## Command Line Usage

```bash
CasterSoundboard [options] [project.caster]
```

| Option | Description |
| :--- | :--- |
| `[project.caster]` | Load a specific `.caster` project file on launch. |
| `-f, --fullscreen` | Launch application directly in fullscreen mode (toggle with `F11`). |
| `--window-width <px>` | Set initial window width in pixels (minimum: 640). |
| `--window-height <px>` | Set initial window height in pixels (minimum: 480). |
| `--headless` | Run without a graphical window (ideal for studio servers and OSC/Web controllers). |
| `--start-minimized` | Launch minimized directly to the desktop system tray (or taskbar if no tray is available). |
| `--auto-start-web` | Automatically start the Web Remote server on launch. |
| `--web-port <port>` | Specify custom TCP port for Web Remote (default: `5052`). |
| `--web-user <user>` | Username for Web Remote authentication (default: `caster`). |
| `--web-pass <pass>` | Password for Web Remote authentication (default: `caster`). |
| `--auto-start-mcp` | Automatically start the Model Context Protocol (MCP) server on launch. |
| `--mcp-port <port>` | Specify custom TCP port for MCP server (default: `5055`). |
| `--mcp-stdio` | Run MCP server directly over standard I/O (stdio) in headless mode. |
| `--auto-start-osc` | Automatically start the UDP Open Sound Control (OSC) server. |
| `--view <0-5>` | Start directly on a specific view (`0`: Soundboard, `1`: Audio Devices, `2`: OSC, `3`: Settings, `4`: Docs, `5`: About). |
| `-s, --screenshot <path>` | Capture high-resolution window screenshot to path and exit immediately. |

---

## Remote Control & AI Automation

Caster Soundboard provides three distinct integration protocols for touch surfaces, studio controllers, and AI assistants:

### 1. Web Remote (Touch Surface)
Open `http://<your-computer-ip>:5052` in any web browser on your smartphone, tablet (iPad/Android), or laptop on your local network.
- **Real-Time Sync**: Server-Sent Events (SSE) provide live status feedback with glowing halos for playing tiles plus active `PTT ACTIVE` and `AUTO-DUCK` badges.
- **Studio Controls**: Dedicated Panic Stop All button, manual/auto ducking status & toggle, tab switching, live tile search/filter (`Ctrl+F`), and collapsible 3-channel mixer drawer (**MIC**, **SFX**, **MON** mute & volume sliders).
- **Security**: Protected with HTTP Basic authentication (default: `caster` / `caster`).

### 2. TouchOSC & Open Sound Control (OSC)
Connect your tablet or modular studio controller (TouchOSC, Bitfocus Companion, QLab, Stream Deck) to UDP port `8000`. Bundled layouts are available in [`TouchOSC-Layouts/`](TouchOSC-Layouts/).

### 3. Model Context Protocol (MCP) AI Server
Caster Soundboard embeds a native Model Context Protocol (MCP) server on TCP port `5055` (SSE endpoint `/sse`, JSON-RPC endpoint `/message`), along with a zero-dependency Node.js stdio bridge (`scripts/caster-mcp.js`). AI desktop assistants such as **Claude Desktop**, **Antigravity**, or **Cursor** can query soundboard state and orchestrate live audio.

#### Claude Desktop Configuration (`claude_desktop_config.json`)
```json
{
  "mcpServers": {
    "caster": {
      "command": "node",
      "args": ["/absolute/path/to/CasterSoundboard/scripts/caster-mcp.js"]
    }
  }
}
```

#### Available Native MCP Tools
| Tool | Description |
| :--- | :--- |
| `caster_get_state` | Full JSON state snapshot of tabs, sound tiles, volume/mute levels, LUFS settings, shared hotkey mode, ducking, and active playback. |
| `caster_trigger_sound` | Plays or stops a sound tile by tab/tile index or title search query. |
| `caster_stop_all` | Emergency panic stop: silences all active audio channels across all tabs. |
| `caster_set_ducking` | Enables or disables audio ducking attenuation for voiceover commentary. |
| `caster_switch_tab` | Switches the active sound bank tab by index or tab name. |
| `caster_set_volume` | Sets master soundboard playback volume (0.0 to 1.0). |
| `caster_get_audio_routing` | Queries active PipeWire/PulseAudio/WASAPI endpoints, virtual mic status, and MIC/SFX/MON mixer levels & mute states. |
| `caster_set_mixer` | Controls volume (0.0 to 1.5) and mute/unmute state independently for `mic`, `sfx`, or `monitor`. |
| `caster_set_normalization` | Configures EBU R128 LUFS auto-normalization (`enabled`, `targetLufs` `-24` to `-6`) or triggers tile loudness analysis. |

---

## License

Caster Soundboard is free and open-source software licensed under the **GNU Lesser General Public License v3.0 or later** ([LGPL-3.0-or-later](LICENSE)).
