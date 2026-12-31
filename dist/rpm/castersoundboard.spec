Name:           castersoundboard
Version:        2.4.0
Release:        1%{?dist}
Summary:        Touch-first live soundboard and audio routing tool for Linux

License:        LGPL-3.0-or-later
URL:            https://github.com/covarianttensor/CasterSoundboard
Source0:        https://github.com/covarianttensor/CasterSoundboard/archive/refs/tags/v%{version}.tar.gz#/CasterSoundboard-%{version}.tar.gz

BuildRequires:  cmake >= 3.16
BuildRequires:  gcc-c++
BuildRequires:  ninja-build
BuildRequires:  desktop-file-utils
BuildRequires:  libappstream-glib

# Qt6 build dependencies
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtmultimedia-devel
BuildRequires:  qt6-qtwayland-devel
BuildRequires:  mesa-libGL-devel
BuildRequires:  libxkbcommon-devel

# Runtime dependencies
Requires:       qt6-qtdeclarative%{?_isa}
Requires:       qt6-qtmultimedia%{?_isa}
Requires:       ffmpeg
Requires:       (pulseaudio-utils or pipewire-pulseaudio)
Requires:       hicolor-icon-theme

%description
Caster Soundboard is a high-performance, touch-first soundboard and live
audio routing application designed for podcasters, streamers, and live
broadcasters on Linux (Wayland and X11).

Key features include:
* Responsive touch-first soundboard tile grid with multi-tab bank switching
* Seamless virtual audio routing with zero configuration via PipeWire & PulseAudio
* Push-to-Talk (PTT) automation with custom hotkeys and microphone mute integration
* Interactive audio waveform visualizer with trim handles, looping, and cue points
* Local Web Remote control surface accessible from smartphones and tablets
* Multi-track audio ducking with configurable attenuation and smooth release timing
* Open Sound Control (OSC) and Model Context Protocol (MCP) AI remote integration

%prep
%autosetup -n CasterSoundboard-%{version} -p1

%build
%cmake -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCASTER_VERSION=%{version}
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/io.github.covarianttensor.CasterSoundboard.desktop
appstream-util validate-relax --nonet %{buildroot}%{_datadir}/metainfo/io.github.covarianttensor.CasterSoundboard.metainfo.xml

%files
%license LICENSE
%doc README.md
%{_bindir}/CasterSoundboard
%{_datadir}/applications/io.github.covarianttensor.CasterSoundboard.desktop
%{_datadir}/metainfo/io.github.covarianttensor.CasterSoundboard.metainfo.xml
%{_datadir}/icons/hicolor/256x256/apps/io.github.covarianttensor.CasterSoundboard.png
%{_datadir}/icons/hicolor/scalable/apps/io.github.covarianttensor.CasterSoundboard.svg

%changelog
* Thu Dec 31 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.4.0-1
- Release v2.4.0: full Windows 10/11 port (WASAPI, virtual cable auto-detection, mic passthrough, dual-output monitoring, Win32 global hotkeys, SendInput PTT, native tray, GPU/software video decode toggle), fade waveform ramp fix, cross-platform docs, and LGPL/third-party notices

* Thu Dec 24 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.3.5-1
- Release v2.3.5 (maintenance): fix end-of-track replay regression so completed sound tiles automatically rewind and replay cleanly

* Tue Dec 22 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.3.4-1
- Release v2.3.4 (maintenance): Qt 6.8 AppImage + 8-bit RGBA surface fix for NVIDIA/Wayland, lazy tile media players to prevent EMFILE crashes, Hyprland global shortcut auto-sync, portable hotkey serialization, and lighter verbose logs

* Sun Dec 20 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.3.3-1
- Release v2.3.3 (maintenance): unify configuration and log directories under CasterSoundboard and clean up legacy About text

* Sun Dec 20 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.3.2-1
- Release v2.3.2 (maintenance): daily-rotating diagnostic file logger, verbose logging toggle/--verbose flag, About view log export tools, and PPA upload retry hardening

* Mon Dec 14 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.3.1-1
- Release v2.3.1 (maintenance): Flatpak save & file URL fixes, reopen last project on startup, app-level defaults toggle (#33), and AppImage/Qt 6.4 runtime packaging fixes (#32)

* Sun Dec 13 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.3.0-1
- Release v2.3.0: 3-channel live mixer & LED meters, voice-activated auto-ducking, per-tile fades, LUFS auto-normalization, library ergonomics, system tray, and Web Remote/MCP upgrades

* Tue Dec 01 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.2.0-1
- Release v2.2.0: Wayland Global Shortcuts (XDG Portal), rich System Diagnostics, multi-distro packaging, and Ubuntu 26.04 support

* Mon Oct 19 2026 Oscar Cerna <covarianttensor@gmail.com> - 2.1.2-1
- Release v2.1.2: Maintenance release with Flatpak routing, dropdown fixes, and window size adjustment
