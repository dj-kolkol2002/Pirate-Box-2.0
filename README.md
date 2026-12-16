# Pirate-Box 2.0

Interfejs telewizyjny dla Raspberry Pi: kafelki aplikacji, ustawienia urządzenia
i wspólny motyw w **C++ / Qt 6 Widgets**. Obsługa pilotem, klawiaturą i myszą,
ciemny/jasny motyw oraz skalowanie Full HD i 4K. Bez Electron, QML i interfejsu WWW.

> Własne centrum multimedialne działające lokalnie na Raspberry Pi — do filmów,
> muzyki, gier, plików i podstawowego zarządzania urządzeniem z poziomu telewizora.

![Gotowe stanowisko Pirate-Box: telewizor, Raspberry Pi i klawiatura z touchpadem](docs/images/pirate-box-setup.jpg)

> **Masz już działający Pirate-Box?** Korzystaj z
> [aktualizacji istniejącej instalacji](DEPLOYMENT.md), nie z instalacji od zera.
> Nie uruchamiaj historycznego `install.sh` na obecnym urządzeniu.

## Spis treści

- [Zakres projektu](#zakres-projektu)
- [Sprzęt referencyjny](#sprzęt-referencyjny)
- [Galeria projektu](#galeria-projektu)
- [Instalacja](#instalacja)
- [Funkcje i ustawienia](#funkcje-i-ustawienia)
- [Sterowanie](#sterowanie)
- [Język interfejsu](#język-interfejsu)
- [Kafelki i apps.json](#kafelki-i-appsjson)
- [Dźwięk i Bluetooth](#dźwięk-i-bluetooth)
- [VNC i dostęp administracyjny](#vnc-i-dostęp-administracyjny)
- [Watchdog, Recovery i kopie](#watchdog-recovery-i-kopie)
- [Konfiguracja i dane](#konfiguracja-i-dane)
- [Testy i rozwój](#testy-i-rozwój)
- [Rozwiązywanie problemów](#rozwiązywanie-problemów)
- [Bezpieczeństwo](#bezpieczeństwo)
- [Struktura projektu](#struktura-projektu)
- [Pozostała dokumentacja](#pozostała-dokumentacja)

## Zakres projektu

Należy rozróżnić trzy warstwy:

| Warstwa | Co obejmuje | Dostępność w tym katalogu |
|---|---|---|
| Launcher | Kafelki, ustawienia, motyw, audio, Bluetooth, potwierdzenia | Źródła C++ i zasoby |
| Narzędzia instalowane przez CMake | `pirate-box`, `pirate-box-admin`, `pirate-box-setup-kiosk`, `apps.json`, polityka Polkit | Źródła i reguły instalacji |
| Integracje urządzenia | Backend sieci/USB/diagnostyki, Recovery, jednostki systemd, AdGuard i ich uprawnienia | Wiele z nich jest zewnętrznych; ich instalatorów tu nie ma |

**To nie jest kompletny obraz systemu ani samowystarczalny instalator wszystkich
usług.** Instalacja launchera na czystym systemie nie odtworzy automatycznie
Watchdoga, Recovery, AdGuard, backendów Python czy konfiguracji VNC.
Ich wymagania opisuje [lista integracji](docs/INTEGRATIONS.md).

Interfejs i helper administracyjny są napisane w C++. Część modułów nadal
korzysta z istniejących programów Python i usług systemowych. Python 3 jest też
używany przez narzędzia wdrożeniowe i testowe.

Nazwa interfejsu to **2.0**; techniczna wersja w `CMakeLists.txt` pozostaje **3.0**.

## Sprzęt referencyjny

Projekt rozwijany jest dla zestawu Smart TV opartego na Raspberry Pi:

| Element | Rola w zestawie |
|---|---|
| Raspberry Pi 5, 4 GB RAM | Komputer uruchamiający Pirate-Box |
| Obudowa Argon NEO 5 M.2 NVMe PCIe | Chłodzenie i obudowa dla Raspberry Pi oraz dysku NVMe |
| Dysk NVMe XPG | System, konfiguracja i biblioteka multimediów |
| Przewód microHDMI–HDMI, 1 m | Połączenie Raspberry Pi z telewizorem |
| Oficjalny zasilacz Raspberry Pi 27 W USB-C (5,1 V / 5 A) | Zasilanie urządzenia |
| Bezprzewodowa klawiatura z touchpadem Mini Key | Lokalna obsługa i administracja |
| Telewizor / monitor HDMI | Ekran interfejsu Pirate-Box |

Pojemność, model i stan dysku NVMe nie są zapisane w tym repozytorium. Przed
instalacją systemu na nowym nośniku sprawdź je lokalnie.

## Galeria projektu

Zrzuty poniżej przedstawiają interfejs uruchomiony z angielskim locale. Obrazy
źródłowe są w [`docs/images/`](docs/images/README.md).

### Ekran główny

![Ekran główny Pirate-Box](docs/images/pirate-box-home.png)

### Ustawienia urządzenia

![Ustawienia obrazu i wyglądu](docs/images/pirate-box-settings.png)

### Panel AdGuard Home

![Działający panel AdGuard Home](docs/images/pirate-box-adguard.png)

## Instalacja

Pełna instrukcja, od zależności po autostart:
**[docs/INSTALLATION.md](docs/INSTALLATION.md)**.

### Wybierz właściwą ścieżkę

| Sytuacja | Instrukcja |
|---|---|
| Obecny, działający Pirate-Box z usługą i Recovery | [Wdrożenie i rollback](DEPLOYMENT.md) |
| Nowy system z działającym pulpitem labwc | [Instalacja launchera od zera](docs/INSTALLATION.md#instalacja-launchera-od-zera) |
| Przeniesienie całego urządzenia wraz z usługami | [Integracje zewnętrzne](docs/INTEGRATIONS.md); potrzebne ich źródła lub zweryfikowana kopia systemu |
| Praca nad wyglądem bez uruchamiania operacji | [Testy i rozwój](#testy-i-rozwój) |

### Szybka kompilacja

Poniższe polecenia **tylko konfigurują i budują projekt**. Nie instalują plików
systemowych. Na istniejącej instalacji przebudowanie kandydata wymaga ponownego testu i własnej kopii poprzedniej wersji.

```sh
cd ~/Pirate-Box-redesign
cmake -S . -B build-redesign \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr/local \
  -DPIRATE_BUILD_UI_TESTS=ON
cmake --build build-redesign --parallel 2
```

Wymagania: CMake ≥ 3.21, kompilator C++17, Qt 6 z Widgets, Xml i DBus.
Do testów potrzebny jest Qt Test. Szczegóły pakietów znajdują się w instrukcji
instalacji. Używamy wyłącznie `build-redesign` i maksymalnie dwóch zadań kompilacji.

### Aktualizacja

Zasady aktualizacji i kopii opisuje [DEPLOYMENT.md](DEPLOYMENT.md). Publiczny pakiet nie zawiera lokalnego instalatora przypiętego do konkretnego urządzenia.

## Funkcje i ustawienia

### Ekran główny

Konfiguracja dostarczona w `apps.json` zawiera:

| Kafelek | Sposób działania |
|---|---|
| Kodi | `kodi --fullscreen` |
| YouTube | Firefox, osobny profil, tryb kiosk |
| Cinejoy | Firefox, osobny profil, tryb kiosk |
| Spotify | Odtwarzacz WWW w Chromium |
| Firefox | Firefox z profilem Pirate-Box |
| Steam Link | Zainstalowany klient `steamlink` |
| RetroArch | `retroarch --fullscreen` |
| Pliki NVMe | PCManFM otwierający `~/Media` |
| AdGuard Home | Panel WWW pod adresem skonfigurowanym w `apps.json` |
| Terminal | `foot`, bez uruchamiania jako root |

**Speedtest** oraz **Ustawienia** są dodawane przez launcher. Sam kafelek nie
instaluje programu, nie montuje dysku ani nie konfiguruje serwera SMB.
Konta, subskrypcje, rozszerzenia przeglądarki i biblioteki gier konfiguruje użytkownik.

### Kategorie ustawień

| Kategoria | Zawartość |
|---|---|
| Obraz i wygląd | HDMI, rozdzielczość, odświeżanie, skalowanie, motyw i wygaszacz |
| Dźwięk i Bluetooth | Jeden panel **Dźwięk** oraz osobny panel urządzeń Bluetooth |
| Sieć i dostęp | Menedżer sieci, Speedtest, Wi-Fi i WayVNC |
| Dyski i urządzenia | Stan dysków, SMART i obsługa nośników USB |
| System | Język, czas, nazwa hosta, usługi, aktualizacje i informacje o systemie |
| Stan i diagnostyka | Monitoring, raporty i centrum powiadomień |
| Ochrona i odzyskiwanie | Watchdog, backup AdGuard i Recovery Mode |

Pytania „Tak/Nie” i „Anuluj/Zastosuj” mają wspólną kartę Pirate-Box.
Domyślny wybór to odmowa/anulowanie. Potwierdzenia obrazu i sieci zachowują
odpowiednio 15- i 25-sekundowe limity czasu.

Nie każda funkcja jest niezależna od systemu: wymagane komponenty znajdują się
w [tabeli integracji](docs/INTEGRATIONS.md).

## Sterowanie

| Klawisz / urządzenie | Działanie |
|---|---|
| Strzałki | Nawigacja po kafelkach i kontrolkach |
| OK / Enter | Uruchomienie aplikacji lub wybór zaznaczonej akcji |
| Esc / Wstecz | Powrót; w potwierdzeniu — anulowanie |
| Tab / Shift+Tab | Standardowa nawigacja klawiaturą |
| Mysz | Wybór, kliknięcia i przewijanie |
| Prawo z kategorii ustawień | Przejście do jej zawartości |
| Prawo z listy urządzeń audio/Bluetooth | Przejście do akcji urządzenia |
| Lewo z odpowiedniej akcji | Powrót do listy |

Pilot musi być widziany przez system jako urządzenie wejściowe wysyłające
odpowiednie klawisze. Projekt nie dostarcza konfiguratora dowolnych pilotów IR/CEC.

Po zastosowaniu opcjonalnego konfiguratora labwc:

- **Alt+F4** zamyka aktywne okno, również launcher, jeśli to on jest aktywny;
- **Super+F11** przełącza pełny ekran aktywnego okna;
- **Super+T** uruchamia `foot`.

Usługa nadzorująca może ponownie uruchomić zamknięty launcher.
To interfejs TV, **nie mechanizm izolacji użytkownika ani bezpieczny kiosk publiczny**.

## Język interfejsu

Launcher odczytuje systemowe locale przy uruchomieniu. Polski jest językiem
źródłowym; angielski katalog obejmuje ekran główny, ustawienia, moduły,
komunikaty i potwierdzenia. Zweryfikowane warianty angielskie: `en_US` i `en_GB`.
Pozostałe języki nie mają osobnych kompletnych katalogów.

Katalog `resources/i18n/en.json` jest wbudowany w binarkę. Teksty interfejsu
tłumaczy `PirateUi::text()` z `ui/i18n.h`, przed podstawieniem parametrów `%1`.
Starsze wywołania `tr()` i etykiety kafelków obsługuje dodatkowy translator.
Nie są tłumaczone nazwy nadane urządzeniom, SSID, ścieżki, treści powiadomień
użytkownika ani surowe raporty/logi zewnętrznych programów.

Zmiana języka z panelu jest istniejącą operacją administracyjną dotyczącą
systemu, nie tylko aplikacji. Testy językowe nie wywołują `localectl` ani nie
zmieniają locale systemu. Po zmianie języka działające okna wymagają ponownego
utworzenia; launcher stosuje dotychczasowy mechanizm ponownego uruchomienia.

Kontrola katalogu i brakujących wywołań tłumaczeń:

```sh
python3 tools/check-i18n.py
```

## Kafelki i apps.json

Launcher szuka listy aplikacji w następującej kolejności:

1. `apps.json` obok uruchomionej binarki;
2. katalog danych ustalony podczas kompilacji, zwykle
   `/usr/local/share/pirate-box/apps.json`;
3. `apps.json` w bieżącym katalogu.

Nie ma automatycznego nadpisywania tej listy z `~/.config`.
Po zmianie listy potrzebny jest ponowny start launchera.

Przykładowy wpis:

```json
[
  {
    "name": "Moja aplikacja",
    "desc": "Opis widoczny pod nazwą",
    "icon": "play",
    "color": "#176a89",
    "command": ["program", "--fullscreen"]
  }
]
```

- `command` jest tablicą programu i osobnych argumentów, nie poleceniem powłoki.
  Potoki, `&&` i przekierowania nie są interpretowane automatycznie.
- Dostępne ikony są w `resources/icons/`; nieznana nazwa korzysta z ikony zastępczej.
- `@browser` wybiera Firefox ESR lub Firefox. Pole `profile` określa osobny profil
  w `~/.local/share/pirate-box/firefox/`.
- `@steamlink` wybiera zainstalowany program `steamlink`.
- `folder: true` oznacza utworzenie docelowego katalogu, nie montowanie nośnika.
- `@freetube` wybiera XWayland przy dostępnym `DISPLAY`, w przeciwnym razie Wayland.
  Opcjonalne `PIRATE_FREETUBE_SOFTWARE=1` dodaje `--disable-gpu`.
- `@spotify` i `@spicetify` wymagają Box64 oraz klienta
  `~/Applications/Spotify/usr/share/spotify/spotify`. Launcher ich nie instaluje.
  Nie są to domyślne konfiguracje aktualnego kafelka Spotify.

**Przenoszenie na innego użytkownika:** wpis Spotify używa ścieżki profilu rozwijanej z `~`. Dla własnych kafelków sprawdź wszystkie ścieżki bezwzględne.
Dla zwykłego polecenia Chromium launcher obsługuje też
`--user-data-dir=~/.config/pirate-box/chromium`.
Nie kopiuj cudzych profili przeglądarki ani danych logowania.

Przed edycją wykonaj kopię aktywnego `apps.json`. Pełne `cmake --install` może nadpisać zainstalowaną listę; zachowaj jej kopię.

Launcher śledzi uruchomiony `QProcess` i przy jego zakończeniu odzyskuje fokus.
Jeśli aplikacja odłącza się i kończy proces startowy, może to nastąpić wcześniej
niż zamknięcie jej okna. Nie uruchamiaj dodatkowej instancji, aby to obejść.
Normalne zakończenie Terminala nie wyświetla błędu tylko z powodu ostatniego
kodu wyjścia powłoki; błąd uruchomienia i awaria nadal są zgłaszane.

## Dźwięk i Bluetooth

### Dźwięk

Jeden panel zastępuje dawne, dublujące się wejścia „Menedżer dźwięku”
i „Wyjście dźwięku”. Korzysta z `pactl`/`paplay` i działającego serwera audio
PulseAudio albo zgodnego interfejsu PipeWire.

- Wyjścia HDMI, USB, Bluetooth i pozostałe wyjścia dostępne w serwerze audio.
- Wybór domyślnego wyjścia, głośność 0–100%, wyciszenie i odświeżanie.
- Wybór urządzenia na liście **nie przełącza** wyjścia.
- Suwak pokazuje podgląd; zapis wymaga „Zastosuj głośność”.
- Test stereo używa `~/.local/share/pirate-box/audio-test.wav`.
  Ten plik nie jest dostarczany ani generowany przez CMake.
- Test można zatrzymać; zamknięcie panelu kończy jego własne odtwarzanie.

Panel nie konfiguruje mikrofonów, profili sprzętu ani routingu pojedynczych aplikacji.

### Bluetooth

Panel korzysta bezpośrednio z BlueZ przez systemową magistralę D-Bus.
Nie wymaga Qt Bluetooth ani otwierania `blueman-manager`.

- Lista urządzeń, parowanie, połączenie, rozłączenie i zaufanie.
- Poziom baterii, jeśli BlueZ udostępnia takie dane.
- Wyszukiwanie uruchamiane ręcznie, na maksymalnie 20 sekund.
- Otwarcie panelu nie włącza adaptera i nie rozpoczyna skanowania.
- Parowanie wymagające kodu lub potwierdzenia korzysta z systemowego agenta BlueZ.
  Panel nie rejestruje własnego agenta i nie zbiera PIN-ów.

Przed rozłączeniem pilota Bluetooth przygotuj alternatywną klawiaturę lub mysz.

## VNC i dostęp administracyjny

WayVNC jest uruchamiany jako proces użytkownika, w tej samej sesji Wayland co
launcher. Jego zamknięcie może przerwać połączenie zdalne.
Nie uruchamiaj równolegle drugiej instancji WayVNC.

**Uwaga: przy braku ustawienia `remote/vncEnabled` kod przyjmuje `true`.**
Instrukcja czystej instalacji pokazuje, jak wyłączyć VNC przed pierwszym startem.
Przed włączeniem skonfiguruj uwierzytelnianie i szyfrowanie zgodnie z dokumentacją
WayVNC. Projekt nie tworzy certyfikatów ani bezpiecznej konfiguracji serwera za Ciebie.

Nie publikuj `~/.config/wayvnc/config`, kluczy, haseł ani zawartości profili WWW.
Nie wystawiaj VNC ani panelu AdGuard bezpośrednio do internetu.

Wybrane operacje administracyjne wymagają `pkexec`, zainstalowanej polityki
Polkit i działającego agenta uwierzytelniania w sesji graficznej.
Potwierdzenie Pirate-Box nie zastępuje autoryzacji systemowej.
Polkit/BlueZ mogą pokazać własne okno autoryzacji — nie jest ono kartą „Tak/Nie”.

## Watchdog, Recovery i kopie

Funkcje te wymagają dodatkowych komponentów wdrożonego urządzenia.

- **Watchdog:** integracja z użytkownikową usługą `pirate-box.service`;
  launcher wysyła powiadomienia systemd. Test Watchdoga celowo zatrzymuje
  wykonywanie aplikacji. Nie używaj go jako testu wyglądu.
- **Recovery Mode:** działa z zewnętrznym managerem i stabilną binarką.
  „Zapisz stabilną wersję” może zastąpić wersję ratunkową — nie jest zwykłą aktualizacją.
- **Backup AdGuard:** interfejs pokazuje status i uruchamia istniejącą usługę.
  Sukces odczytu statusu nie jest niezależnym testem integralności i odtwarzania archiwum.
- **Rollback instalacji:** wymaga własnej, sprawdzonej poprzedniej binarki i planu przywrócenia; to inny mechanizm niż stabilny Recovery.
- **Aktualizacje systemu w ustawieniach:** korzystają z zewnętrznego
  `/usr/local/sbin/pirate-update` i dotyczą pakietów APT. Nie są instalatorem
  nowej binarki interfejsu Pirate-Box.

Zachowuj kopie na innym nośniku. Lokalny katalog `backups/` nie chroni
przed awarią karty SD/NVMe i nie jest pełną kopią systemu.

## Konfiguracja i dane

Najważniejsze ścieżki; nie oznacza to, że wszystkie pliki tworzy ten projekt:

| Ścieżka | Zawartość |
|---|---|
| `~/.config/pirate-box/settings.ini` | Motyw i preferencja VNC |
| `~/.local/share/pirate-box/firefox/<profil>/` | Profile Firefox |
| `~/.local/share/pirate-box/audio-test.wav` | Opcjonalny plik testu stereo |
| `~/.local/state/pirate-box/logs/` | Logi uruchamianych aplikacji i WayVNC |
| `~/.local/state/pirate-box/notifications/history.json` | Historia z backendu powiadomień |
| `~/.local/state/pirate-box/recovery/` | Stan zewnętrznego mechanizmu Recovery |
| `~/.config/labwc/rc.xml` | Ustawienia kompozytora |
| `~/.config/labwc/autostart` | Autostart sesji, jeśli korzystasz z tego wariantu |
| `/usr/local/share/pirate-box/apps.json` | Typowa zainstalowana lista kafelków |
| `backups/` | Zweryfikowane kopie binarek i raporty wdrożenia tego stanowiska |

Fragment `settings.ini`:

```ini
[appearance]
dark=true

[remote]
vncEnabled=false
```

Nie zastępuj w ten sposób istniejącego pliku — edytuj potrzebne klucze.
Historia Speedtestu używa oddzielnego `QSettings("Pirate-Box", "Speedtest")`.
Ścieżki zależą od domyślnego backendu QSettings i środowiska użytkownika.

## Testy i rozwój

Po kompilacji z `PIRATE_BUILD_UI_TESTS=ON`:

```sh
ctest --test-dir build-redesign --output-on-failure --timeout 90
```

Zestawy CTest: Full HD, 4K przy 100%, 150% i 200% oraz audyt tłumaczeń.
Pełny przebieg trwa kilka minut. Testy kompilują rzeczywiste widoki z inertną
granicą procesów i symulowanym audio/Bluetooth. Używają osobnego HOME/XDG w
`build-redesign/test-state/`; nie wykonują operacji produkcyjnych.

Publiczny pakiet zawiera cztery profile testów UI i audyt tłumaczeń. Nie zawiera lokalnego baseline’u historycznych plików ani testów instalatora konkretnego stanowiska.

Opcjonalne testy odczytu, **poza zwykłym CTest**, kontaktują się z rzeczywistymi usługami:

```sh
build-redesign/pirate-ui-tests --audio-readonly-check
build-redesign/pirate-ui-tests --bluetooth-readonly-check
```

Podgląd interfejsu w działającej sesji Wayland:

```sh
build-redesign/pirate-ui-tests --tv-preview
```

F10 zamyka podgląd. Używa on izolowanych danych i nie uruchamia aplikacji
z kafelków ani backendów. Nie zatrzymuje istniejącej usługi.
Nie jest to test parowania, strumieniowania ani instalacji od zera.

## Rozwiązywanie problemów

| Objaw | Co sprawdzić |
|---|---|
| „Nie znaleziono aplikacji” | Czy program kafelka jest zainstalowany i dostępny w PATH |
| Nie widać zmiany `apps.json` | Kolejność wyszukiwania pliku i ponowny start launchera |
| Brak ikon SVG | Pakiet `libqt6svg6` i wbudowane zasoby |
| Błąd platformy Qt po starcie przez SSH | Uruchomienie w sesji labwc/Wayland, nie w zwykłym terminalu bez dostępu do pulpitu |
| Brak okna autoryzacji | `pkexec`, aktywny agent Polkit oraz widoczna polityka `org.piratebox.admin` |
| Brak urządzeń audio | Działający serwer audio użytkownika; odczyt `pactl --format=json list sinks` |
| Brak testu stereo | Istnienie własnego pliku `audio-test.wav` |
| Bluetooth niedostępny | Adapter, BlueZ, D-Bus i uprawnienia użytkownika |
| Parowanie nie kończy się | Systemowy agent BlueZ i potwierdzenie na urządzeniu |
| Moduł pokazuje niedostępny stan | Jego backend/producent JSON z [listy integracji](docs/INTEGRATIONS.md) |
| Steam Link nie widzi komputera | Steam uruchomiony na komputerze, Remote Play, dostępność sieci i reguły zapory hosta |
| Aplikacja znika po uruchomieniu | Właściwy log w `~/.local/state/pirate-box/logs/`; nie publikuj go bez sprawdzenia danych prywatnych |
| Niezgodna suma pliku | Sprawdź `SHA256SUMS`; nie instaluj zmienionego pakietu |
| VNC przestaje działać | Stan procesu, sesja Wayland, istniejąca konfiguracja; bez uruchamiania drugiego serwera |

Steam Link może przy pierwszym uruchomieniu pobierać własny program i sprawdzać
zależności. Jego aktualizator nie jest częścią Pirate-Box.
Użytkownik potwierdził działanie aplikacji na tym urządzeniu; nie oznacza to
przenośności jej instalacji i parowania na inne systemy.

Nie wyłączaj zapory, uwierzytelniania ani szyfrowania „na próbę”.
Nie udostępniaj PIN-ów, haseł i tokenów w zgłoszeniach.

## Bezpieczeństwo

- Launcher uruchamiaj jako zwykły użytkownik, nie przez `sudo`.
- Nie instaluj setuid na binarce ani helperze i nie dodawaj szerokiego `NOPASSWD`.
- `apps.json` określa uruchamiane programy — traktuj go jak zaufany kod.
- Wyłączenie SSH, VNC, Bluetooth lub zmiana sieci może odciąć sterowanie.
- Zmiana systemowej nazwy hosta, locale, usług i aktualizacje mają rzeczywiste skutki.
- Nie uruchamiaj instalacji/rollbacku z grupy procesów zatrzymywanej usługi.
- Nie zastępuj `/usr/local/bin/pirate-box.recovery` przy zwykłej aktualizacji.
- Nie publikuj profili przeglądarki, konfiguracji VNC, kluczy i archiwów AdGuard.
- Dostęp do płatnych serwisów wymaga uprawnień użytkownika; launcher nie zapewnia
  subskrypcji ani gwarancji zgodności z DRM.

## Struktura projektu

```text
main.cpp                    launcher, kafelki, ustawienia i start aplikacji
admin.cpp                   ograniczony helper administracyjny
setup-kiosk.cpp             konfigurator klawiszy i reguł labwc
apps.json                   dostarczona lista aplikacji
ui/                         wspólne kontrolki, motyw, nawigacja, audio i Bluetooth
resources/                  centralny QSS, katalog tłumaczeń, ikony SVG i plik QRC
*-ui.h                      interfejsy poszczególnych modułów
tests/                      testy UI, kontraktów, wdrożenia i podglądu
tools/                      audyt tłumaczeń
docs/                       instalacja i zależności integracji
build-redesign/             kompilacja i izolowane dane testowe
```

`audio-ui.h` to wycofany ekran zachowany do historycznych testów, nie drugi
aktywny panel audio. Historyczny instalator i lokalne dane wdrożeniowe nie są częścią tego pakietu.

Ikony są autorskimi symbolami kategorii, nie oficjalnymi znakami marek.
Zewnętrzne aplikacje, serwisy i ich znaki podlegają własnym warunkom/licencjom.

## Pozostała dokumentacja

- [Instalacja krok po kroku](docs/INSTALLATION.md)
- [Integracje zewnętrzne i brakujące składniki pełnego systemu](docs/INTEGRATIONS.md)
- [Wdrożenie na obecnym urządzeniu i rollback](DEPLOYMENT.md)
- [Informacja o ikonach](resources/icons/README.md)
