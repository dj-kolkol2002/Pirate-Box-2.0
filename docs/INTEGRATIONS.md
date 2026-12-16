# Integracje urządzenia

[README](../README.md) · [Instalacja](INSTALLATION.md)

## Co instaluje CMake

Launcher, helper administracyjny, konfigurator labwc, listę aplikacji
i wygenerowaną politykę Polkit. Nie instaluje poniższych backendów,
jednostek systemd ani ich konfiguracji.

Wiersze tabeli pochodzą z odwołań w źródłach UI. Są wymaganiami integracyjnymi,
**nie potwierdzeniem**, że dany składnik jest zainstalowany lub sprawny na nowym systemie.
Nie należy tworzyć pustych plików statusu, aby pozorować działającą integrację.

## Wymagane składniki według funkcji

| Funkcja | Program / dane oczekiwane przez UI | Uwagi |
|---|---|---|
| Wi-Fi i podstawowe ustawienia sieci | `nmcli`, NetworkManager, helper C++ przez Polkit | Nie zastępuj zdalnie działającego zarządcy sieci bez planu odzyskania dostępu |
| Rozbudowany menedżer sieci | `~/.local/bin/pirate-network.py`, uruchamiany przez Python 3 | Obsługuje m.in. checkpointy i rollback |
| USB | `~/.local/bin/pirate-usb.py`, Python 3 | Montowanie i odłączanie urządzeń |
| Informacje o systemie | `~/.local/bin/pirate-system-info.py`, Python 3 | Dane i raporty modułu |
| Diagnostyka | `~/.local/bin/pirate-diagnostics` | Osobny backend |
| Powiadomienia | `~/.local/bin/pirate-notification-center.py`, Python 3 | Historia: `~/.local/state/pirate-box/notifications/history.json` |
| Wygaszacz | `~/.local/bin/pirate-screensaver-settings` | Polecenia get/set/preview; potrzebny właściwy mechanizm wygaszania |
| Stan dysków / SMART | `/run/pirate-disk-monitor/status.json` | Potrzebny zewnętrzny producent danych i dostęp do odpowiedniego sprzętu |
| Statystyki AdGuard | `/run/pirate-adguard-stats/stats.json` | Potrzebny działający AdGuard oraz producent danych |
| Backup AdGuard | `pirate-adguard-backup.service`, `pirate-adguard-backup.timer` w systemowym systemd | UI uruchamia istniejącą usługę przez `sudo -n`; potrzebna uprzednio ograniczona autoryzacja |
| Status backupu | `/var/lib/pirate-adguard-backup-status/status.json` | Archiwum: `/var/backups/pirate-box/adguard/adguard-home.tar.gz` |
| DNS Watchdog | `/run/pirate-dns-watchdog/status` | Producent statusu i usługi poza instalacją CMake |
| Watchdog launchera | użytkownikowa `pirate-box.service`, skonfigurowane powiadomienia systemd | Kod UI oczekuje tej nazwy usługi |
| Recovery | `~/.local/bin/pirate-recovery-manager`, Python 3 | Manager, stan i stabilna binarka muszą pochodzić ze sprawdzonego wdrożenia |
| Supervisor Recovery na obecnym stanowisku | `~/.local/bin/pirate-recovery` | Nie jest dostarczony w tym katalogu |
| Stabilna aplikacja ratunkowa | `/usr/local/bin/pirate-box.recovery` | Nie nadpisywać przy aktualizacji GUI |
| Aktualizacje systemu | `/usr/local/sbin/pirate-update` przez `pkexec` | Osobna autoryzacja; polityka helpera C++ nie autoryzuje automatycznie tego programu |
| Przebieg aktualizacji | `/var/log/pirate-update/task.log` | Nie publikuj bez sprawdzenia danych |
| Speedtest | `librespeed-cli` | UI używa `--simple --no-icmp --secure --telemetry-level disabled`; test generuje ruch sieciowy |
| Wyjścia audio | `pactl`, `paplay`, działający PulseAudio/PipeWire-Pulse | Usługa i uprawnienia użytkownika muszą być gotowe |
| Test stereo | `~/.local/share/pirate-box/audio-test.wav` | Własny, zaufany plik WAV; nie jest częścią instalacji CMake |
| Bluetooth | BlueZ `org.bluez`, systemowy D-Bus i agent parowania | Bez nowego agenta PIN w launcherze |
| Ustawienia obrazu | `wlr-randr`, `systemd-run`, `systemctl --user` | Zabezpieczenie zmiany obrazu używa czasowego rollbacku |
| Zdalny pulpit | `wayvnc` i istniejąca bezpieczna konfiguracja użytkownika | Serwer jest procesem launchera, nie nową jednostką instalowaną przez CMake |

Dokładna ścieżka statusu DNS jest określona przez `modules/dns-watchdog-ui.h`;
przy zmianach backendu porównaj jego kontrakt ze źródłem.
Sama obecność ścieżki w tabeli nie zastępuje specyfikacji formatu danych backendu.

## Uprawnienia i dane

- Nie dodawaj globalnego `NOPASSWD`, nie wyłączaj Polkit i nie uruchamiaj całego
  launchera jako root w celu „naprawienia” brakujących uprawnień.
- Szczegółowe reguły dla AdGuard, aktualizacji i backendów muszą pochodzić
  z ich własnego, zweryfikowanego instalatora.
- Nie przenoś w ciemno identyfikatorów dysków, adresów sieciowych, uprawnień
  kont użytkowników i ścieżek z innego urządzenia.
- Sekrety AdGuard, konfiguracja VNC, profile WWW oraz dane parowania Bluetooth/Steam
  nie są dokumentacją projektu i nie powinny trafić do publicznego archiwum źródeł.
- Status „backup poprawny” nie potwierdza samodzielnie odtwarzalności archiwum.

## Jak planować odtworzenie całego urządzenia

1. Przygotuj i sprawdź kopię całego systemu oraz osobną kopię ważnych danych.
2. Zachowaj źródła/wersje backendów, manifest jednostek usług i polityk,
   bez umieszczania sekretów w dokumentacji.
3. Na nowym urządzeniu zainstaluj i przetestuj backendy według ich instrukcji.
4. Uruchom usługi produkujące statusy; sprawdź ich format i prawa dostępu.
5. Zainstaluj launcher według [INSTALLATION.md](INSTALLATION.md).
6. Wybierz jeden sposób startu: istniejący supervisor z usługą **albo** prosty
   autostart pulpitu. Nie uruchamiaj obu wariantów równolegle.
7. Sprawdź lokalną obsługę i dostęp administracyjny, zanim włączysz ryzykowne akcje.
8. Dla Recovery i backupów wykonaj zaplanowany test odtwarzania na osobnym nośniku,
   nie przez nadpisanie jedynej działającej kopii.

Brakujące instalatory nie zostały dopisane na podstawie domysłów. Pełne,
powtarzalne odtworzenie urządzenia wymaga ich dostarczenia lub sprawdzonego
obrazu systemu; samo README nie uzupełnia brakujących źródeł.
