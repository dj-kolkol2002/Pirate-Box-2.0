# Device integrations

[README](../README.md) · [Installation](INSTALLATION.md)

## What CMake installs

The launcher, administrative helper, labwc setup tool, application list and
generated Polkit policy. It does not install the backends, systemd units or
configuration listed below.

The table rows come from references in the UI source. They are integration
requirements, **not confirmation** that a component is installed or working on
a new system. Do not create empty status files to pretend that an integration works.

## Required components by feature

| Feature | Program / data expected by the UI | Notes |
|---|---|---|
| Wi-Fi and basic network settings | `nmcli`, NetworkManager, C++ helper through Polkit | Do not replace a remotely managed network service without an access-recovery plan |
| Advanced network manager | `~/.local/bin/pirate-network.py`, run by Python 3 | Handles checkpoints and rollback among other tasks |
| USB | `~/.local/bin/pirate-usb.py`, Python 3 | Mounting and safely ejecting devices |
| System information | `~/.local/bin/pirate-system-info.py`, Python 3 | Module data and reports |
| Diagnostics | `~/.local/bin/pirate-diagnostics` | Separate backend |
| Notifications | `~/.local/bin/pirate-notification-center.py`, Python 3 | History: `~/.local/state/pirate-box/notifications/history.json` |
| Screensaver | `~/.local/bin/pirate-screensaver-settings` | `get`/`set`/`preview` commands; requires a real screensaver mechanism |
| Disk status / SMART | `/run/pirate-disk-monitor/status.json` | Requires an external data producer and access to the appropriate hardware |
| AdGuard statistics | `/run/pirate-adguard-stats/stats.json` | Requires a running AdGuard instance and data producer |
| AdGuard backup | `pirate-adguard-backup.service`, `pirate-adguard-backup.timer` in the system systemd | The UI starts the existing service through `sudo -n`; limited authorization must be configured beforehand |
| Backup status | `/var/lib/pirate-adguard-backup-status/status.json` | Archive: `/var/backups/pirate-box/adguard/adguard-home.tar.gz` |
| DNS Watchdog | `/run/pirate-dns-watchdog/status` | Status producer and service are outside the CMake installation |
| Launcher Watchdog | User `pirate-box.service`, configured systemd notifications | The UI expects this exact service name |
| Recovery | `~/.local/bin/pirate-recovery-manager`, Python 3 | Manager, state and stable binary must come from a verified deployment |
| Recovery supervisor on the current workstation | `~/.local/bin/pirate-recovery` | Not supplied in this directory |
| Stable recovery application | `/usr/local/bin/pirate-box.recovery` | Do not overwrite it during a GUI update |
| System updates | `/usr/local/sbin/pirate-update` through `pkexec` | Separate authorization; the C++ helper's policy does not automatically authorize this program |
| Update progress | `/var/log/pirate-update/task.log` | Do not publish it without checking for sensitive data |
| Speedtest | `librespeed-cli` | The UI uses `--simple --no-icmp --secure --telemetry-level disabled`; the test generates network traffic |
| Audio outputs | `pactl`, `paplay`, running PulseAudio/PipeWire-Pulse | The user service and permissions must be ready |
| Stereo test | `~/.local/share/pirate-box/audio-test.wav` | Your own trusted WAV file; not included in the CMake installation |
| Bluetooth | BlueZ `org.bluez`, system D-Bus and a pairing agent | No new PIN agent in the launcher |
| Display settings | `wlr-randr`, `systemd-run`, `systemctl --user` | A timed rollback protects display changes |
| Remote desktop | `wayvnc` and existing secure user configuration | The server is a launcher process, not a new CMake-installed unit |

The exact DNS status path is defined in `modules/dns-watchdog-ui.h`;
when changing the backend, compare its contract with the source.
The presence of a path in this table does not replace a specification for the
backend data format.

## Permissions and data

- Do not add global `NOPASSWD`, disable Polkit or run the entire launcher as
  `root` to "fix" missing permissions.
- Detailed rules for AdGuard, updates and backends must come from their own
  verified installers.
- Do not blindly transfer disk identifiers, network addresses, account
  permissions or paths from another device.
- AdGuard secrets, VNC configuration, web profiles and Bluetooth/Steam pairing
  data are not project documentation and must not enter a public source archive.
- A "backup successful" status does not independently prove that an archive is restorable.

## Planning a complete device restore

1. Prepare and verify a full system backup plus a separate backup of important data.
2. Preserve backend sources/versions and a manifest of service units and policies,
   without putting secrets in documentation.
3. Install and test the backends on the new device according to their instructions.
4. Start services that produce status data; verify their format and access rights.
5. Install the launcher using [INSTALLATION.md](INSTALLATION.md).
6. Choose one startup method: the existing service supervisor **or** simple
   desktop autostart. Do not run both variants in parallel.
7. Verify local control and administrative access before enabling risky actions.
8. For Recovery and backups, perform a planned restoration test on separate
   media instead of overwriting the only working copy.

Missing installers were not recreated from assumptions. A complete, reproducible
device restoration requires supplying them or using a verified system image;
README documentation alone does not fill in missing source code.
