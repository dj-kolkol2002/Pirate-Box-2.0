# Instalacja Pirate-Box 2.0

[Powrót do README](../README.md)

## Zanim zaczniesz

Ta instrukcja obejmuje:

1. instalację **launchera C++/Qt** na nowym systemie z pulpitem;
2. konfigurację listy aplikacji i opcjonalnego autostartu labwc;
3. różnice względem istniejącego urządzenia z Watchdogiem i Recovery.

Nie instaluje brakujących backendów i nie odtwarza całego obrazu urządzenia.
Przed przenosinami przeczytaj [INTEGRATIONS.md](INTEGRATIONS.md).

**Wszystkie polecenia administracyjne wykonuje użytkownik świadomie.**
Nie uruchamiaj całej sesji budowania ani launchera jako root.
Na działającym urządzeniu zamiast poniższej procedury użyj
[DEPLOYMENT.md](../DEPLOYMENT.md).

## Wymagania

### Sprzęt i system

- Raspberry Pi z systemem ARM64; środowisko projektu: Debian 13 / Raspberry Pi OS,
  labwc i Wayland, z dostępem do systemowego i użytkownikowego D-Bus.
- Działający pulpit, sterownik graficzny, ekran i klawiatura/mysz.
- Połączenie internetowe do pobrania pakietów i aplikacji.
- Konto użytkownika pulpitu; uprawnienia administracyjne potrzebne tylko
  do instalacji pakietów i plików systemowych.

Zweryfikowana konfiguracja kompilacji używa Qt **6.8.2**, C++17 i CMake ≥ 3.21.
CMake deklaruje Qt ≥ 6.2, ale nie jest to potwierdzenie działania na każdej
starszej dystrybucji. Instrukcja nie obejmuje ARM32, X11 jako głównego pulpitu,
Windows ani macOS.

### Zakres zależności

| Cel | Zależności |
|---|---|
| Kompilacja i narzędzia testowe | `build-essential`, `cmake`, `qt6-base-dev`, `python3` |
| Wayland i ikony | `qt6-wayland`, `qt6-qpa-plugins`, `libqt6svg6` |
| Tłumaczenia i czcionki | `qt6-translations-l10n`, `fonts-noto-core` |
| Autoryzacja | `polkitd`, `pkexec` i agent graficzny, np. `lxpolkit` |
| Dźwięk | `pulseaudio-utils` i działający serwer PulseAudio lub PipeWire-Pulse |
| Bluetooth | `bluez`, adapter i systemowy agent parowania |
| Zewnętrzne aplikacje | Instalowane oddzielnie |

Nie instaluj równolegle dwóch konkurencyjnych serwerów audio ani agentów
Polkit. Nie zastępuj działającej konfiguracji sieci/audio samą listą pakietów.

## Instalacja launchera od zera

**Ta sekcja jest przeznaczona wyłącznie dla nowej instalacji.**
Jeżeli masz już `pirate-box.service`, stabilny Recovery lub działający
Pirate-Box, nie wykonuj tutaj `cmake --install`, konfiguratora ani zmian autostartu.

### 1. Przygotuj pulpit i źródła

Zainstaluj system ARM64 z pulpitem labwc i zaloguj się lokalnie.
Sam launcher nie instaluje menedżera logowania ani autologowania.

Jeżeli budujesz urządzenie TV z automatycznym startem po włączeniu, ustaw
autologowanie do pulpitu w konfiguratorze swojej dystrybucji. Pamiętaj, że
autologowanie daje fizycznemu użytkownikowi dostęp do tego konta.

Skopiuj pełny katalog źródeł, np. do `~/Pirate-Box-redesign`.
Publiczny pakiet zawiera testy UI, bez lokalnego historycznego baseline’u. Nie ma tu opublikowanego adresu repozytorium,
z którego można bezpiecznie podać gotowe `git clone`.

```sh
cd ~/Pirate-Box-redesign
```

Jeżeli wybrałeś inną lokalizację, odpowiednio zmień tę ścieżkę.

### 2. Zainstaluj zależności kompilacji i interfejsu

Na nowym Debianie/Raspberry Pi OS, jako użytkownik z prawem do `sudo`:

```sh
sudo apt-get update
sudo apt-get install build-essential cmake qt6-base-dev python3 \
  qt6-wayland qt6-qpa-plugins libqt6svg6 qt6-translations-l10n \
  fonts-noto-core polkitd pkexec
```

Qt Widgets, Xml, DBus i Test są w bazowym pakiecie deweloperskim Qt.
Nie potrzeba Qt Bluetooth ani deweloperskiego QtSvg do tej implementacji.

Jeśli pulpit nie ma agenta Polkit:

```sh
sudo apt-get install lxpolkit
```

Sam zainstalowany pakiet nie gwarantuje uruchomienia agenta w sesji.
Sprawdź autostart pulpitu; nie dodawaj drugiego agenta, jeśli jeden już działa.

### 3. Skompiluj i przetestuj

```sh
cmake -S . -B build-redesign \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr/local \
  -DPIRATE_BUILD_UI_TESTS=ON
cmake --build build-redesign --parallel 2
ctest --test-dir build-redesign --output-on-failure --timeout 90
```

Nie używaj starego `build/`, `-j$(nproc)` ani równoległych kompilacji
przekraczających łącznie dwa zadania.
Testy nie wymagają uruchamiania produkcyjnego launchera ani usług biznesowych.

W publicznym pakiecie uruchamiane są cztery profile UI. Lokalny audyt historycznych kopii nie jest częścią eksportu.

### 4. Sprawdź pliki instalacyjne

Opcjonalna instalacja do katalogu roboczego, bez uprawnień administratora:

```sh
DESTDIR="$PWD/build-redesign/stage" cmake --install build-redesign
```

Przy prefiksie `/usr/local` pakiet obejmuje:

```text
/usr/local/bin/pirate-box
/usr/local/bin/pirate-box-setup-kiosk
/usr/local/libexec/pirate-box/pirate-box-admin
/usr/local/share/pirate-box/apps.json
/usr/local/share/polkit-1/actions/org.piratebox.admin.policy
```

**Helper administracyjny nie jest instalowany do `bin`; właściwa ścieżka to
`/usr/local/libexec/pirate-box/pirate-box-admin`.** Ścieżka wynika z GNUInstallDirs
i jest wpisywana do launchera oraz wygenerowanej polityki Polkit.
Przy innym prefiksie musisz zachować zgodność wszystkich tych ścieżek.

### 5. Zainstaluj launcher i politykę Polkit

Tylko na nowym systemie, bez aktywnej wcześniejszej instalacji:

```sh
sudo cmake --install build-redesign
```

CMake instaluje politykę pod prefiksem `/usr/local`. Aby polityka była dostępna
w standardowym systemowym katalogu Polkit, zainstaluj również wygenerowany plik:

```sh
sudo install -Dm644 build-redesign/org.piratebox.admin.policy \
  /usr/share/polkit-1/actions/org.piratebox.admin.policy
pkaction --action-id org.piratebox.admin
```

Nie zastępuj wygenerowanego pliku polityką ze ścieżką do innego helpera.
Nie ustawiaj setuid i nie zmieniaj helpera na plik zapisywalny przez zwykłych użytkowników.
Polityka dopuszcza określone operacje dopiero po autoryzacji administratora.

Instalacja **nie tworzy** `pirate-box.service`, stabilnej binarki Recovery,
backendów Python, jednostek AdGuard ani reguł sudo dla tych integracji.

### 6. Ustaw bezpieczny pierwszy start

Kod przy braku preferencji próbuje uruchomić WayVNC. Na nowej instalacji
wyłącz tę preferencję, dopóki sam nie skonfigurujesz bezpiecznego VNC:

```sh
mkdir -p "$HOME/.config/pirate-box"
if [ ! -e "$HOME/.config/pirate-box/settings.ini" ]; then
  printf '[appearance]\ndark=true\n\n[remote]\nvncEnabled=false\n' \
    > "$HOME/.config/pirate-box/settings.ini"
fi
```

Jeżeli plik już istnieje, powyższy blok go nie zmienia. Sprawdź i edytuj
tylko klucz `vncEnabled`, nie zastępując pozostałych ustawień.

### 7. Doinstaluj wybrane aplikacje

Przykładowy zestaw z repozytoriów dystrybucji:

```sh
sudo apt-get install firefox-esr chromium kodi retroarch pcmanfm foot
```

Nie musisz instalować aplikacji, których nie chcesz używać — odpowiednio
zmień listę kafelków. Ich dostępność i działanie zależą od dystrybucji,
akceleracji, kodeków i uprawnień użytkownika.

Steam Link instaluj z zaufanego źródła Valve lub obsługiwanego repozytorium
Raspberry Pi OS. Pakiet `steamlink` nie jest gwarantowany w zwykłym Debianie.
Oficjalna informacja: <https://store.steampowered.com/app/353380/Steam_Link/>.
Na komputerze z grami uruchom Steam i włącz Remote Play.
Nie kopiuj danych parowania i nie uruchamiaj przypadkowych skryptów `curl | sudo sh`.

Do dźwięku, Bluetooth i ustawień HDMI, jeśli ich narzędzi brakuje:

```sh
sudo apt-get install pulseaudio-utils bluez wlr-randr
```

Powyższe polecenie nie tworzy działającego serwera audio. Jeśli pulpit używa
PipeWire, potrzebny jest jego interfejs PulseAudio, zwykle `pipewire-pulse`;
dobierz go do istniejącej instalacji zamiast bezwarunkowo wymieniać stos audio.
Parowanie Bluetooth wymaga agenta pulpitu, np. dostarczanego przez Blueman.

Opcjonalny WayVNC:

```sh
sudo apt-get install wayvnc
```

Przed włączeniem go w interfejsie przygotuj własne uwierzytelnianie i szyfrowanie
zgodnie z dokumentacją WayVNC. Projekt nie dostarcza gotowych certyfikatów.
Pozostaw `vncEnabled=false`, dopóki konfiguracja nie jest gotowa.

### 8. Dostosuj kafelki

Przed edycją zachowaj kopię:

```sh
sudo cp -p /usr/local/share/pirate-box/apps.json \
  "/usr/local/share/pirate-box/apps.json.bak-$(date +%Y%m%d-%H%M%S-%N)"
sudoedit /usr/local/share/pirate-box/apps.json
```

Sprawdź ścieżkę profilu Chromium, adres własnego AdGuard i niepotrzebne kafelki. Format opisuje [README](../README.md#kafelki-i-appsjson).

Sprawdź składnię JSON bez uruchamiania aplikacji:

```sh
python3 -m json.tool /usr/local/share/pirate-box/apps.json > /dev/null
```

To sprawdza składnię, nie bezpieczeństwo lub dostępność poleceń.
Python 3 musi być dostępny, jeśli używasz powyższego sprawdzenia oraz narzędzi Python.

### 9. Uruchom w sesji graficznej

W terminalu otwartym na pulpicie labwc, jako zwykły użytkownik:

```sh
/usr/local/bin/pirate-box
```

Nie uruchamiaj równocześnie drugiej instancji. Zwykła sesja SSH bez dostępu
do Waylanda nie jest równoważna terminalowi pulpitu.

Sprawdź na ekranie:

- nawigację, fokus i powrót z aplikacji;
- jasny/ciemny motyw oraz potwierdzenia z domyślną odmową;
- jeden panel „Dźwięk” i osobny Bluetooth;
- dostępność potrzebnych programów.

Panele wymagające nieobecnych backendów mogą pokazywać błąd lub brak danych.
Nie uruchamiaj testu Watchdoga ani operacji Recovery, jeśli nie masz
zainstalowanego i sprawdzonego całego mechanizmu nadzorującego.

### 10. Opcjonalny konfigurator labwc

Tylko po zamknięciu ręcznej próby i po sprawdzeniu obecnej konfiguracji:

```sh
/usr/local/bin/pirate-box-setup-kiosk
```

Program wykonuje kopię istniejącego `~/.config/labwc/rc.xml`, scala reguły
i ustawia Alt+F4, Super+F11 oraz Super+T. Może zastąpić istniejące przypisania
tych klawiszy i usuwa wybrane stare, szerokie reguły pełnego ekranu.
Nie jest więc wyłącznie odczytem i nie należy go uruchamiać „dla sprawdzenia”.
Zmiany działają po ponownym uruchomieniu sesji labwc.

### 11. Autostart bez usługi nadzorującej

Wariant dla nowej, prostej instalacji launchera:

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

Ten wpis nie zapewnia Watchdoga ani Recovery. Nie dodawaj go, jeśli inny
wpis lub usługa już uruchamia Pirate-Box — prosty test nie wykrywa wszystkich
możliwych niestandardowych autostartów.

Jeśli potrzebny jest agent Polkit, skonfiguruj jego autostart zgodnie z pulpitem.
Nie dodawaj drugiego agenta i drugiej instancji WayVNC.

Wylogowanie, restart sesji lub urządzenia wykonaj dopiero po zapisaniu pracy
i zapewnieniu sobie dostępu do systemu. Nie jest wymagany automatyczny reboot w tej instrukcji.

## Instalacja pełnego urządzenia

Do odtworzenia wszystkich funkcji potrzebujesz także komponentów wymienionych
w [INTEGRATIONS.md](INTEGRATIONS.md), ich sprawdzonych instalatorów, polityk
uprawnień, konfiguracji usług oraz kopii danych.

Nie ma w tym katalogu wystarczających źródeł, by uczciwie podać jedno polecenie
instalujące kompletny system identyczny z działającym urządzeniem.
Nie twórz pustych zastępników backendów, plików statusu ani „nowego Recovery”
tylko po to, aby interfejs przestał zgłaszać ich brak.

## Aktualizacja i przywracanie

Procedurę ogólną opisuje [DEPLOYMENT.md](../DEPLOYMENT.md). Skrypt wdrożenia konkretnego stanowiska, jego sumy, kopie i ścieżki nie są częścią publicznego pakietu.

## Dlaczego nie install.sh?

Historyczny skrypt nie jest dołączony do publicznego pakietu. W starszej wersji:

- używa starego katalogu `build/`;
- może usuwać jego zawartość przy niezgodnym cache CMake;
- uruchamia kompilację na wszystkich rdzeniach;
- instaluje pliki systemowe i zmienia autostart/labwc oraz wybrane wpisy WayVNC;
- nie odtwarza backendów i usług obecnego urządzenia.

Dlatego nie jest zalecaną procedurą ani aktualizacją tej wersji.

## Usunięcie własnej, nowej instalacji

Najpierw wyłącz wyłącznie dodany przez siebie autostart i zachowaj dane.
Lista plików zainstalowanych przez CMake jest w
`build-redesign/install_manifest.txt`; dodatkowa systemowa polityka Polkit
z kroku 5 jest osobnym plikiem.

Nie wykonuj zbiorczego `rm` z manifestu na działającym urządzeniu:
plik mógł zostać zastąpiony nowszą wersją lub być używany przez Recovery.
Nie usuwaj współdzielonych pakietów, certyfikatów, ustawień sieci ani backupów.
Ta dokumentacja nie dostarcza destrukcyjnego deinstalatora.

## Zakres weryfikacji instrukcji

Polecenia i ścieżki sprawdzono względem CMake oraz kodu projektu.
Nazwy pakietów sprawdzono w lokalnych metadanych APT Debian 13.
Nie wykonywano świeżej instalacji, instalacji pakietów, zmian Polkit,
autostartu, sieci, VNC ani usług w trakcie przygotowywania dokumentacji.
