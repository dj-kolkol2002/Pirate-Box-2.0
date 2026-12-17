# Installing Pirate-Box 2.0

[Back to README](../README.md)

## Before you start

This guide covers:

1. installing the **C++/Qt launcher** on a new desktop system;
2. configuring the application list and optional labwc autostart;
3. the differences between a new installation and an existing device with Watchdog and Recovery.

It does not install missing backends or recreate the complete device image.
Read [INTEGRATIONS.md](INTEGRATIONS.md) before migrating a device.

**Run every administrative command deliberately.**
Do not run the complete build session or launcher as `root`.
For an operating device, use [DEPLOYMENT.md](../DEPLOYMENT.md) instead of the
procedure below.

## Requirements

### Hardware and system

- A Raspberry Pi running an ARM64 system; the project environment is Debian 13 /
  Raspberry Pi OS, labwc and Wayland, with access to both the system and user D-Bus.
- A working desktop, graphics driver, display and keyboard/mouse.
- Internet access to download packages and applications.
- A desktop user account; administrative privileges are needed only to install
  packages and system files.

The verified build configuration uses Qt **6.8.2**, C++17 and CMake ≥ 3.21.
CMake declares Qt ≥ 6.2, but that does not confirm compatibility with every
older distribution. This guide does not cover ARM32, X11 as the primary desktop,
Windows or macOS.

### Dependency scope

| Purpose | Dependencies |
|---|---|
| Build and test tools | `build-essential`, `cmake`, `qt6-base-dev`, `python3` |
| Wayland and icons | `qt6-wayland`, `qt6-qpa-plugins`, `libqt6svg6` |
| Translations and fonts | `qt6-translations-l10n`, `fonts-noto-core` |
| Authorization | `polkitd`, `pkexec` and a graphical agent, for example `lxpolkit` |
| Audio | `pulseaudio-utils` and a running PulseAudio or PipeWire-Pulse server |
| Bluetooth | `bluez`, an adapter and a system pairing agent |
| External applications | Installed separately |

Do not install two competing audio servers or Polkit agents in parallel.
Do not replace a working network or audio configuration with this package list alone.

## Installing the launcher from scratch

**This section is only for a new installation.**
If you already have `pirate-box.service`, stable Recovery or a working
Pirate-Box, do not run `cmake --install`, the setup tool or autostart changes
described here.

### 1. Prepare the desktop and source tree

Install an ARM64 system with the labwc desktop and log in locally.
The launcher does not install a display manager or configure automatic login.

If you are building a TV device that starts automatically after power-on,
configure desktop autologin using your distribution's configuration tool.
Remember that autologin gives a physical user access to that account.

Copy the complete source directory, for example to `~/Pirate-Box-redesign`.
The public package contains UI tests but no local historical baseline. No public
repository URL is included from which a ready-made `git clone` command could
be safely provided.

```sh
cd ~/Pirate-Box-redesign
```

Adjust the path if you chose a different location.

### 2. Install build and UI dependencies

On a new Debian or Raspberry Pi OS system, as a user with `sudo` access:

```sh
sudo apt-get update
sudo apt-get install build-essential cmake qt6-base-dev python3 \
  qt6-wayland qt6-qpa-plugins libqt6svg6 qt6-translations-l10n \
  fonts-noto-core polkitd pkexec
```

Qt Widgets, XML, D-Bus and Test are included in the base Qt development package.
This implementation does not require Qt Bluetooth or the QtSvg development package.

If the desktop does not provide a Polkit agent:

```sh
sudo apt-get install lxpolkit
```

Installing the package alone does not guarantee that the agent runs in the
session. Check the desktop autostart and do not add a second agent when one is
already active.

### 3. Build and test

```sh
cmake -S . -B build-redesign \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr/local \
  -DPIRATE_BUILD_UI_TESTS=ON
cmake --build build-redesign --parallel 2
ctest --test-dir build-redesign --output-on-failure --timeout 300
```

Do not use the old `build/`, `-j$(nproc)`, or parallel builds that exceed two
jobs in total.
The tests do not require the production launcher or business services to run.

The public package runs four UI profiles. The local audit of historical copies
is not part of the export.

### 4. Inspect the installation files

Optional installation into a working directory, without administrative privileges:

```sh
DESTDIR="$PWD/build-redesign/stage" cmake --install build-redesign
```

With the `/usr/local` prefix, the package contains:

```text
/usr/local/bin/pirate-box
/usr/local/bin/pirate-box-setup-kiosk
/usr/local/libexec/pirate-box/pirate-box-admin
/usr/local/share/pirate-box/apps.json
/usr/local/share/polkit-1/actions/org.piratebox.admin.policy
```

**The administrative helper is not installed in `bin`; its correct path is
`/usr/local/libexec/pirate-box/pirate-box-admin`.** The path comes from
GNUInstallDirs and is embedded in both the launcher and generated Polkit policy.
When using another prefix, keep all these paths consistent.

### 5. Install the launcher and Polkit policy

Only on a new system without an active previous installation:

```sh
sudo cmake --install build-redesign
```

CMake installs the policy below the `/usr/local` prefix. To make the policy
available in Polkit's standard system directory, also install the generated file:

```sh
sudo install -Dm644 build-redesign/org.piratebox.admin.policy \
  /usr/share/polkit-1/actions/org.piratebox.admin.policy
pkaction --action-id org.piratebox.admin
```

Do not replace the generated policy with one pointing at a helper in another path.
Do not set setuid or make the helper writable by normal users.
The policy permits specific operations only after administrator authorization.

Installation **does not create** `pirate-box.service`, a stable Recovery binary,
Python backends, AdGuard units or sudo rules for these integrations.

### 6. Set a safe first start

When the preference is absent, the code attempts to start WayVNC.
On a new installation, disable this preference until you configure secure VNC yourself:

```sh
mkdir -p "$HOME/.config/pirate-box"
if [ ! -e "$HOME/.config/pirate-box/settings.ini" ]; then
  printf '[appearance]\ndark=true\n\n[remote]\nvncEnabled=false\n' \
    > "$HOME/.config/pirate-box/settings.ini"
fi
```

If the file already exists, this block does not modify it. Check and edit only
the `vncEnabled` key instead of overwriting other settings.

### 7. Install selected applications

An example set from distribution repositories:

```sh
sudo apt-get install firefox-esr chromium kodi retroarch pcmanfm foot
```

You do not need to install applications you do not plan to use; update the tile
list accordingly. Their availability and behavior depend on the distribution,
acceleration, codecs and user permissions.

Install Steam Link from a trusted Valve source or supported Raspberry Pi OS
repository. The `steamlink` package is not guaranteed in standard Debian.
Official information: <https://store.steampowered.com/app/353380/Steam_Link/>.
Start Steam on the gaming computer and enable Remote Play.
Do not copy pairing data or run arbitrary `curl | sudo sh` scripts.

If the tools are missing, install support for audio, Bluetooth and HDMI settings:

```sh
sudo apt-get install pulseaudio-utils bluez wlr-randr
```

This command does not create a working audio server. If the desktop uses
PipeWire, it needs its PulseAudio interface, usually `pipewire-pulse`; add it to
the existing setup instead of unconditionally replacing the audio stack.
Bluetooth pairing requires a desktop agent, such as one provided by Blueman.

Optional WayVNC:

```sh
sudo apt-get install wayvnc
```

Before enabling it in the interface, create your own authentication and
encryption configuration according to the WayVNC documentation.
Keep `vncEnabled=false` until that configuration is ready.

### 8. Customize tiles

Keep a backup before editing:

```sh
sudo cp -p /usr/local/share/pirate-box/apps.json \
  "/usr/local/share/pirate-box/apps.json.bak-$(date +%Y%m%d-%H%M%S-%N)"
sudoedit /usr/local/share/pirate-box/apps.json
```

Check the Chromium profile path, your AdGuard address and unneeded tiles.
The format is described in the [README](../README.md#quick-start).

Validate the JSON syntax without starting the application:

```sh
python3 -m json.tool /usr/local/share/pirate-box/apps.json > /dev/null
```

This validates syntax, not security or command availability.
Python 3 must be available to use this check and the Python tools.

### 9. Start from the graphical session

In a terminal opened on the labwc desktop, as a normal user:

```sh
/usr/local/bin/pirate-box
```

Do not start a second instance at the same time. A normal SSH session without
Wayland access is not equivalent to a terminal on the desktop.

Check on screen:

- navigation, focus and return from applications;
- light/dark theme and confirmations that default to refusal;
- a single **Audio** panel and a separate Bluetooth panel;
- availability of the required programs.

Panels whose backends are absent can show an error or no data.
Do not run the Watchdog test or Recovery operations unless the complete
supervision mechanism is installed and verified.

### 10. Optional labwc setup tool

Only after closing the manual test and checking the current configuration:

```sh
/usr/local/bin/pirate-box-setup-kiosk
```

The program backs up the existing `~/.config/labwc/rc.xml`, merges rules and
sets Alt+F4, Super+F11 and Super+T. It can replace existing bindings for these
keys and removes selected old, broad fullscreen rules.
It is not read-only and should not be run merely to inspect the system.
The changes take effect after restarting the labwc session.

### 11. Autostart without a supervisor service

This variant is for a new, simple launcher installation:

```sh
mkdir -p "$HOME/.config/labwc"
if [ -f "$HOME/.config/labwc/autostart" ]; then
  cp -p "$HOME/.config/labwc/autostart" \
    "$HOME/.config/labwc/autostart.bak-$(date +%Y%m%d-%H%M%S-%N)"
fi
if ! grep -Fqx '/usr/local/bin/pirate-box &' "$HOME/.config/labwc/autostart" 2>/dev/null; then
  printf '\n# Pirate-Box launcher\n/usr/local/bin/pirate-box &\n' \
    >> "$HOME/.config/labwc/autostart"
fi
```

This entry does not provide Watchdog or Recovery. Do not add it when another
entry or service already starts Pirate-Box; the simple check does not detect all
possible custom autostart mechanisms.

If a Polkit agent is needed, configure its autostart for the desktop.
Do not add a second agent or a second WayVNC instance.

Log out, restart the session or restart the device only after saving work and
ensuring that you still have access to the system. This guide does not require
an automatic reboot.

## Installing the complete device

To recreate all functionality, you also need the components listed in
[INTEGRATIONS.md](INTEGRATIONS.md), their verified installers, authorization
policies, service configuration and data backups.

This directory does not contain enough source code to honestly provide one
command that installs a complete system identical to the working device.
Do not create empty replacement backends, status files or a "new Recovery" just
to stop the interface reporting a missing component.

## Updating and restoring

[DEPLOYMENT.md](../DEPLOYMENT.md) describes the general procedure.
The deployment script for a specific workstation, its checksums, backups and
paths are not part of the public package.

## Why not `install.sh`?

The historical script is not included in the public package. In an older version,
it:

- used the old `build/` directory;
- could remove its contents when the CMake cache was incompatible;
- compiled on every CPU core;
- installed system files and changed autostart/labwc and selected WayVNC entries;
- did not recreate the current device's backends and services.

For that reason, it is neither the recommended procedure nor an update path for
this version.

## Removing your own new installation

First disable only the autostart entry you added and preserve your data.
The CMake installation-file list is in `build-redesign/install_manifest.txt`;
the additional system Polkit policy from step 5 is a separate file.

Do not run a bulk `rm` from the manifest on a working device:
a file could have been replaced by a newer version or be used by Recovery.
Do not remove shared packages, certificates, network settings or backups.
This documentation does not provide a destructive uninstaller.

## Scope of verification

Commands and paths were checked against the project's CMake configuration and code.
Package names were checked against local Debian 13 APT metadata.
No fresh installation, package installation, Polkit change, autostart change,
network change, VNC change or service operation was performed while preparing
this documentation.
