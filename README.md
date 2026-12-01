> [!WARNING]
> **This fork (`JupiterBroadcasting/CasterSoundboard`) and the `master` branch are outdated (legacy v1) and no longer maintained.**
>
> **Caster Soundboard v2+** — a modern Qt 6 / QML rewrite with PipeWire & PulseAudio virtual microphone routing, Push-to-Talk, Web Remote, OSC, and MCP support — is actively developed on the **`main` branch** of the upstream repository:
>
> 👉 **Upstream Repository (v2+):** https://github.com/covarianttensor/CasterSoundboard  
> 📦 **Latest Releases (`.pkg.tar.zst`, `.deb`, `.rpm`, `.xbps`, Flatpak, AppImage, Snap):** https://github.com/covarianttensor/CasterSoundboard/releases/latest  
> 🐛 **Issues & Discussions:** [Issues](https://github.com/covarianttensor/CasterSoundboard/issues) · [Discussions](https://github.com/covarianttensor/CasterSoundboard/discussions)

---

## Notice for Arch Linux / AUR (`castersoundboard-git`) Users

If you landed here because [`castersoundboard-git`](https://aur.archlinux.org/packages/castersoundboard-git) failed to build:

- The `castersoundboard-git` AUR package points to this outdated fork/branch (`master`) and still uses an old **Qt 5** `PKGBUILD` from 2017, which is why compilation fails.
- The original AUR package maintainer appears to be inactive/MIA, and I (the original author, `@covarianttensor`) am currently **unable to claim the orphaned package or publish a new AUR package** because new Arch AUR account registrations are closed.
- *(If you already have an AUR account, you are welcome to leave a comment on `castersoundboard-git` pointing other users to the upstream repo, or adopt/update it using the official `dist/aur/PKGBUILD` from the upstream `main` branch.)*

### How to Install Caster Soundboard v2 on Arch Linux (Manjaro / EndeavourOS / CachyOS)

**Option 1: Pre-built Native Arch Package (`.pkg.tar.zst`) — Easiest**  
Download the latest `castersoundboard-*-x86_64.pkg.tar.zst` from [GitHub Releases](https://github.com/covarianttensor/CasterSoundboard/releases/latest) and install it with `pacman`:
```bash
sudo pacman -U castersoundboard-*.pkg.tar.zst
```

**Option 2: Build from Source Using the Official Upstream `PKGBUILD`**
```bash
git clone --branch main https://github.com/covarianttensor/CasterSoundboard.git
cd CasterSoundboard/dist/aur
makepkg -si
```

---

CasterSoundboard (Legacy v1)
============================
[![License](https://img.shields.io/github/license/covarianttensor/CasterSoundboard.svg)](https://github.com/covarianttensor/CasterSoundboard/blob/master/LICENSE)

A soundboard for hot-keying and playing back sounds. (For podcasting)

CasterSoundboard is written in C++ Qt6.
---

## Guides
+ [OSC colour and grid metadata API](docs/osc-metadata.md)
+ [Control CasterSoundboard with your phone or tablet via a network](https://github.com/covarianttensor/CasterSoundboard/wiki/Guide:-How-to-Control-CasterSoundboard-Using-Your-Phone-or-Tablet "CasterSoundboard's Wiki")
---

## Libraries Used
+ [osc-cpp-qt](https://github.com/MugenSAS/osc-cpp-qt)
---

## How to Install

### Flatpak (Universal Linux)
Download the pre-built `CasterSoundboard.flatpak` bundle from the [Releases page](https://github.com/covarianttensor/CasterSoundboard/releases/latest), then install and run:
```bash
flatpak install --user CasterSoundboard.flatpak
flatpak run io.github.covarianttensor.CasterSoundboard
```

Or build and install locally from source:
```bash
flatpak install flathub org.kde.Platform//6.8 org.kde.Sdk//6.8
flatpak-builder --user --install --force-clean build-flatpak io.github.covarianttensor.CasterSoundboard.yml
```

### AppImage (Standalone Portable)
Download the pre-built `CasterSoundboard-x86_64.AppImage` from the [Releases page](https://github.com/covarianttensor/CasterSoundboard/releases/latest), then make it executable and run:
```bash
chmod +x CasterSoundboard-x86_64.AppImage
./CasterSoundboard-x86_64.AppImage
```

Or build a standalone AppImage locally:
```bash
./scripts/build-appimage.sh
```

### Nix
Build and run using `default.nix`:
```bash
nix-build
./result/bin/CasterSoundboard
```

### Screenshot ###
![Alt text](/docs/img/screenshot.png?raw=true "Running on Ubuntu")
