<div align="center">

# ☠️ Pirate-Box 2.0

**A local-first Smart TV launcher for Raspberry Pi, built with C++17 and Qt 6 Widgets.**

![Platform](https://img.shields.io/badge/Platform-Raspberry_Pi_5-C51A4A?style=flat-square&logo=raspberrypi&logoColor=white)
![Language](https://img.shields.io/badge/Language-C%2B%2B17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![UI](https://img.shields.io/badge/UI-Qt_6_Widgets-41CD52?style=flat-square&logo=qt&logoColor=white)
![Session](https://img.shields.io/badge/Session-Wayland_%2F_labwc-52525B?style=flat-square)
![Docs](https://img.shields.io/badge/Docs-Public_export-10B981?style=flat-square)

<img src="docs/images/pirate-box-setup.jpg" width="680" alt="Pirate-Box running on a television with a wireless touchpad keyboard">

*A self-hosted entertainment and device-management interface for a Raspberry Pi TV setup.*

[**Installation**](docs/INSTALLATION.md) · [**Integrations**](docs/INTEGRATIONS.md) · [**Deployment**](DEPLOYMENT.md) · [**Images**](docs/images/README.md)

</div>

## 📖 Project overview

Pirate-Box turns a Raspberry Pi into a television-friendly entertainment hub.
The fullscreen launcher presents apps as large tiles and provides settings for
display, audio, Bluetooth, network access, storage and system maintenance.
It is operated with a keyboard, mouse or a remote that exposes standard key
events to Linux.

The launcher is a native **C++ / Qt 6 Widgets** application. It does not use
Electron, QML or a web UI. It opens locally installed applications such as Kodi,
Firefox, Chromium, RetroArch and Steam Link, and it can open locally configured
web services such as AdGuard Home.

> **Public-export scope:** This repository contains the launcher, UI resources,
> tile configuration, tests and documentation. It is not a complete device image
> or a one-command installer for every service used on the reference system.
> Recovery, Watchdog, AdGuard, network, USB and diagnostics backends have their
> own deployment requirements.

## ✨ Key capabilities

| Area | Implemented approach |
| --- | --- |
| TV launcher | Responsive application tiles for Full HD and 4K displays |
| Input | Keyboard, mouse and remote-friendly directional navigation |
| Display | HDMI settings, refresh rate, scaling, theme and screensaver controls |
| Audio | PulseAudio/PipeWire-compatible output selection, volume, mute and stereo test |
| Bluetooth | BlueZ over D-Bus for discovery, pairing, trust and connection management |
| Network and storage | Network, USB and disk-management entry points backed by external services |
| System controls | Language, time zone, hostname, selected services, restart and shutdown |
| Protection | Watchdog, Recovery and AdGuard backup entry points when their backends are installed |
| Localization | Polish source strings and an embedded English catalog for `en_US` and `en_GB` |

## 🧰 Reference hardware

The reference Smart TV setup uses the following hardware:

| Component | Role |
| --- | --- |
| Raspberry Pi 5, 4 GB RAM | Runs the Pirate-Box launcher and the local services |
| microSD card | Holds the operating system and boot configuration |
| Argon NEO 5 M.2 NVMe PCIe enclosure | Enclosure and cooling for the Raspberry Pi and NVMe storage |
| XPG NVMe drive | Stores user files and backup data; it is not the system disk in this setup |
| microHDMI-to-HDMI cable | Connects the Raspberry Pi to the television |
| Official Raspberry Pi 27 W USB-C power supply | Powers the Raspberry Pi |
| Mini Key wireless keyboard with touchpad | Local control and maintenance |
| HDMI television or monitor | Displays the Pirate-Box interface |

The NVMe capacity and model are not encoded in this repository. Backups must be
verified separately and kept on more than one physical device.

## 🖼️ Project gallery

The screenshots below use the English interface locale.

### Home screen

![Pirate-Box home screen](docs/images/pirate-box-home.png)

### Display and appearance settings

![Pirate-Box display and appearance settings](docs/images/pirate-box-settings.png)

### AdGuard Home

![AdGuard Home dashboard opened from Pirate-Box](docs/images/pirate-box-adguard.png)

## 🛠️ Technology stack

| Layer | Technology |
| --- | --- |
| Hardware | Raspberry Pi 5, microSD system disk, XPG NVMe data and backup disk |
| Operating system | Debian 13 or Raspberry Pi OS on ARM64 |
| UI | C++17, Qt 6 Widgets, Qt XML and Qt D-Bus |
| Session | Wayland with labwc |
| Display | HDMI and `wlr-randr` integration |
| Audio | PulseAudio or PipeWire-Pulse through `pactl` and `paplay` |
| Bluetooth | BlueZ system D-Bus API |
| Privileged operations | Polkit and a constrained C++ admin helper |
| External applications | Kodi, Firefox ESR, Chromium, RetroArch, Steam Link, PCManFM and foot |
| Testing | Qt Test, CTest and a Python translation-catalog audit |

## 🏗️ Architecture

```mermaid
flowchart TD
    A[Raspberry Pi 5] --> B[Debian / Raspberry Pi OS ARM64]
    B --> C[labwc Wayland session]
    C --> D[Pirate-Box Qt launcher]
    D --> E[apps.json tile configuration]
    D --> F[Settings and system panels]
    E --> G[Kodi / browsers / games / tools]
    F --> H[BlueZ, audio server, Polkit helper]
    F --> I[Optional external backends]
    I --> J[Network, USB, diagnostics, Recovery, Watchdog, AdGuard]
    K[microSD] --> B
    L[XPG NVMe] --> M[Files and backups]
```

The launcher intentionally separates the presentation layer from device-specific
backends. A UI module can show an unavailable state when its backend is absent;
the project does not create placeholder services just to make a screen appear
functional. See [integrations](docs/INTEGRATIONS.md) for the external contracts.

## 🚀 Quick start

### Prerequisites

- Raspberry Pi running a supported ARM64 system with a working Wayland/labwc session.
- Local display and an alternative input method before changing Bluetooth or network settings.
- CMake 3.21+, a C++17 compiler and Qt 6 Widgets, XML and D-Bus development packages.
- A desktop user; do not run the launcher itself as `root`.

### 1. Install build dependencies

On a new Debian or Raspberry Pi OS installation:

```bash
sudo apt-get update
sudo apt-get install build-essential cmake qt6-base-dev python3 \
  qt6-wayland qt6-qpa-plugins libqt6svg6 qt6-translations-l10n \
  fonts-noto-core polkitd pkexec
```

### 2. Build and test

```bash
cmake -S . -B build-redesign \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr/local \
  -DPIRATE_BUILD_UI_TESTS=ON
cmake --build build-redesign --parallel 2
ctest --test-dir build-redesign --output-on-failure --timeout 300
```

Use at most two parallel build jobs on the reference device. The commands above
build and test the project; they do not install system files.

### 3. Install only on a new system

Read the complete [installation guide](docs/INSTALLATION.md) before running
`cmake --install`. Existing Pirate-Box devices with a service, Recovery or
Watchdog must use the [deployment procedure](DEPLOYMENT.md) instead.

On a new system, disable VNC before the first start unless you have independently
configured WayVNC authentication and encryption:

```ini
[remote]
vncEnabled=false
```

### 4. Configure tiles

`apps.json` is searched next to the binary, in the installed data directory and
then in the current directory. A tile uses an executable plus separate arguments:

```json
{
  "name": "My app",
  "desc": "Description shown below the tile",
  "icon": "play",
  "color": "#176a89",
  "command": ["program", "--fullscreen"]
}
```

Treat `apps.json` as trusted code: it controls which local programs Pirate-Box
can launch. Make a backup before replacing the installed file.

## ✅ Verification

After building with `PIRATE_BUILD_UI_TESTS=ON`, run:

```bash
ctest --test-dir build-redesign --output-on-failure --timeout 300
python3 tools/check-i18n.py
sha256sum -c SHA256SUMS
```

The UI tests use isolated test state and simulated audio/Bluetooth services.
Optional read-only checks can query the real audio and Bluetooth services:

```bash
build-redesign/pirate-ui-tests --audio-readonly-check
build-redesign/pirate-ui-tests --bluetooth-readonly-check
```

The preview mode runs in a graphical Wayland session and does not start tile
applications or production backends:

```bash
build-redesign/pirate-ui-tests --tv-preview
```

## 🧩 Project structure

```text
.
├── README.md                     English project overview
├── apps.json                     Application-tile configuration
├── main.cpp                      Launcher, settings and app start logic
├── admin.cpp                     Constrained privileged helper
├── setup-kiosk.cpp               labwc keybinding and rule configurator
├── modules/                      Device-specific UI modules and integration panels
├── ui/                           Shared components, navigation, theme, audio and Bluetooth
├── resources/                    QSS, embedded translation catalog and SVG icons
├── docs/
│   ├── INSTALLATION.md           Installation guide
│   ├── INTEGRATIONS.md           External-service requirements
│   └── images/                   README screenshots and image notes
├── tests/                        Isolated UI and contract tests
├── tools/                        Translation-catalog audit
├── DEPLOYMENT.md                 Existing-device deployment guidance
└── SHA256SUMS                    File-integrity manifest
```

`modules/audio-ui.h` is a retired screen kept only for historical test coverage. It is
not a second active audio panel.

## 🔐 Security and deployment

- Run the launcher as a normal desktop user, never as `root`.
- Do not make the launcher or helper setuid, and do not add broad `NOPASSWD` rules.
- Keep VNC, AdGuard and SSH off the public internet; configure authentication and
  encryption independently.
- Do not publish browser profiles, WayVNC configuration, keys, passwords, tokens,
  pairing data or backup archives.
- Changing SSH, Bluetooth, network settings, locale or services can remove your
  current access path. Ensure an independent recovery method first.
- The supplied UI is not a public-security kiosk or a replacement for system-level
  access controls.

## 🧪 Testing status

The exported project provides Full HD and 4K UI profiles, an embedded English
catalog audit and isolated audio/Bluetooth fakes. It does not include the local
device image, production backends, historical baselines or an installer for the
complete reference system.

Hardware-dependent behavior, DRM support, audio routing, pairing and third-party
applications must be verified on the actual device and display.

## 💡 Skills demonstrated

- Building responsive, remote-friendly Qt 6 Widgets interfaces for television displays.
- Integrating Linux desktop applications without shell-string command execution.
- Using D-Bus, Polkit, BlueZ, PulseAudio/PipeWire-compatible tooling and systemd.
- Designing isolated UI tests across Full HD and 4K scale profiles.
- Documenting a public-safe export without publishing device-specific secrets.

## 🗺️ Potential improvements

- Package the verified external backends with versioned deployment documentation.
- Add a supported systemd user service and health policy for the launcher.
- Provide a repeatable full-device backup and restore test for the microSD and NVMe data.
- Add hardware-in-the-loop testing for HDMI, audio and Bluetooth controllers.
- Expand localization beyond Polish and English.

---

<div align="center">

**Documentation-first Smart TV project — built for a local Raspberry Pi media and device-management setup.**

</div>
