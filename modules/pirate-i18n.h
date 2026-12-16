#pragma once
// PIRATE_I18N_V1
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLibraryInfo>
#include <QLocale>
#include <QSignalBlocker>
#include <QStringList>
#include <QTranslator>
#include <unistd.h>

inline QString pirateSystemLocale() {
    QFile file("/etc/locale.conf");
    if (file.open(QIODevice::ReadOnly)) {
        const QString data = QString::fromUtf8(file.readAll());
        for (const QString &line : data.split('\n')) {
            const QString entry = line.trimmed();
            if (entry.startsWith("LANG=")) {
                QString value = entry.mid(5).trimmed();
                value.remove('"');
                value.remove('\'');
                if (!value.isEmpty()) return value;
            }
        }
    }
    const QString fallback = qEnvironmentVariable("LANG");
    return fallback.isEmpty() ? QStringLiteral("pl_PL.UTF-8") : fallback;
}

inline void pirateApplyEnvironment(const QString &locale) {
    // Remove inherited LC_* overrides for this launcher and its new children only.
    for (const QByteArray &key : {QByteArray("LC_ALL"), QByteArray("LC_CTYPE"), QByteArray("LC_NUMERIC"),
         QByteArray("LC_TIME"), QByteArray("LC_COLLATE"), QByteArray("LC_MONETARY"), QByteArray("LC_MESSAGES"),
         QByteArray("LC_PAPER"), QByteArray("LC_NAME"), QByteArray("LC_ADDRESS"), QByteArray("LC_TELEPHONE"),
         QByteArray("LC_MEASUREMENT"), QByteArray("LC_IDENTIFICATION")}) qunsetenv(key.constData());
    qputenv("LANG", locale.toUtf8());
    const QString language = locale.section('.', 0, 0).section('@', 0, 0);
    if (language == "C" || language == "POSIX") qunsetenv("LANGUAGE");
    else qputenv("LANGUAGE", (language + ':' + language.section('_', 0, 0)).toUtf8());
}

class PirateTranslator final : public QTranslator {
public:
    bool isEmpty() const override { return false; }
    QString translate(const char *context, const char *sourceText, const char *, int = -1) const override {
        if (!context || !sourceText) return {};
        const QByteArray ctx(context);
        if (ctx != "Launcher" && ctx != "SettingsPage" && ctx != "PirateBoxUI" && ctx != "AppTile"
            && !ctx.endsWith("::Launcher") && !ctx.endsWith("::SettingsPage") && !ctx.endsWith("::AppTile")) return {};
        static const QHash<QString, QString> dictionary = {
            {QStringLiteral("Ustawienia systemu"), QStringLiteral("System settings")},
            {QStringLiteral("Esc  Wróć do ekranu głównego"), QStringLiteral("Esc  Back to home")},
            {QStringLiteral("Odczytano bieżące ustawienia."), QStringLiteral("Current settings loaded.")},
            {QStringLiteral("Język, czas i urządzenie"), QStringLiteral("Language, time and device")},
            {QStringLiteral("Język systemu"), QStringLiteral("System language")},
            {QStringLiteral("Zastosuj język"), QStringLiteral("Apply language")},
            {QStringLiteral("Język zostanie zastosowany po ponownym zalogowaniu."), QStringLiteral("Language will be applied after signing in again.")},
            {QStringLiteral("Język:"), QStringLiteral("Language:")},
            {QStringLiteral("Zastosuj strefę"), QStringLiteral("Apply time zone")},
            {QStringLiteral("Strefa czasowa:"), QStringLiteral("Time zone:")},
            {QStringLiteral("Nazwa hosta"), QStringLiteral("Hostname")},
            {QStringLiteral("Zmień nazwę"), QStringLiteral("Change name")},
            {QStringLiteral("Nazwa hosta:"), QStringLiteral("Hostname:")},
            {QStringLiteral("Sieć"), QStringLiteral("Network")},
            {QStringLiteral("Aktywne połączenie:"), QStringLiteral("Active connection:")},
            {QStringLiteral("Sieć Wi-Fi"), QStringLiteral("Wi-Fi network")},
            {QStringLiteral("Odśwież"), QStringLiteral("Refresh")},
            {QStringLiteral("Wi-Fi:"), QStringLiteral("Wi-Fi:")},
            {QStringLiteral("Hasło Wi-Fi"), QStringLiteral("Wi-Fi password")},
            {QStringLiteral("Pozostaw puste dla otwartej sieci"), QStringLiteral("Leave empty for an open network")},
            {QStringLiteral("Hasło:"), QStringLiteral("Password:")},
            {QStringLiteral("Połącz z Wi-Fi"), QStringLiteral("Connect to Wi-Fi")},
            {QStringLiteral("Wybierz sieć Wi-Fi."), QStringLiteral("Select a Wi-Fi network.")},
            {QStringLiteral("Łączenie z siecią Wi-Fi…"), QStringLiteral("Connecting to Wi-Fi…")},
            {QStringLiteral("Wygląd"), QStringLiteral("Appearance")},
            {QStringLiteral("Ciemny"), QStringLiteral("Dark")},
            {QStringLiteral("Jasny"), QStringLiteral("Light")},
            {QStringLiteral("Zastosuj motyw"), QStringLiteral("Apply theme")},
            {QStringLiteral("Motyw launchera został zastosowany. Aplikacje systemowe mogą wymagać ponownego uruchomienia."), QStringLiteral("Launcher theme applied. System applications may need to be restarted.")},
            {QStringLiteral("Motyw systemu:"), QStringLiteral("System theme:")},
            {QStringLiteral("Usługi wbudowane"), QStringLiteral("Built-in services")},
            {QStringLiteral("Zmiana usługi wymaga potwierdzenia administratora. Wyłączenie SSH odetnie zdalny dostęp do urządzenia."), QStringLiteral("Changing a service requires administrator approval. Disabling SSH will disconnect remote access.")},
            {QStringLiteral("SSH — zdalny terminal"), QStringLiteral("SSH — remote terminal")},
            {QStringLiteral("SMB — udostępnianie plików"), QStringLiteral("SMB — file sharing")},
            {QStringLiteral("Avahi — wykrywanie w sieci"), QStringLiteral("Avahi — network discovery")},
            {QStringLiteral("Bluetooth"), QStringLiteral("Bluetooth")},
            {QStringLiteral("Zastosuj"), QStringLiteral("Apply")},
            {QStringLiteral("Wyłączenie SSH zerwie bieżące połączenia zdalne. Kontynuować?"), QStringLiteral("Disabling SSH will disconnect active remote sessions. Continue?")},
            {QStringLiteral("Zastosować zmianę usługi?"), QStringLiteral("Apply the service change?")},
            {QStringLiteral("Potwierdź zmianę"), QStringLiteral("Confirm change")},
            {QStringLiteral("Brak widocznych sieci Wi-Fi"), QStringLiteral("No visible Wi-Fi networks")},
            {QStringLiteral(" (niedostępna)"), QStringLiteral(" (unavailable)")},
            {QStringLiteral("Brak zainstalowanego helpera administracyjnego. Uruchom: sudo cmake --install build"), QStringLiteral("Administrative helper is missing. Run: sudo cmake --install build")},
            {QStringLiteral("Trwa stosowanie zmian…"), QStringLiteral("Applying changes…")},
            {QStringLiteral("Zmiana została zastosowana."), QStringLiteral("Change applied.")},
            {QStringLiteral("Zmiana nie została zastosowana: %1"), QStringLiteral("Change was not applied: %1")},
            {QStringLiteral("CENTRUM ROZRYWKI  •  TV / VOD / MUZYKA / GRY"), QStringLiteral("ENTERTAINMENT CENTER  •  TV / VOD / MUSIC / GAMES")},
            {QStringLiteral("Co dziś oglądamy?"), QStringLiteral("What are we watching today?")},
            {QStringLiteral("↑ ↓ ← →  Nawigacja     Enter  Otwórz     Esc  Początek"), QStringLiteral("↑ ↓ ← →  Navigate     Enter  Open     Esc  Home")},
            {QStringLiteral("Restart"), QStringLiteral("Restart")},
            {QStringLiteral("Wyłącz"), QStringLiteral("Shut down")},
            {QStringLiteral("Zainstaluj firefox-esr."), QStringLiteral("Install firefox-esr.")},
            {QStringLiteral("Nie znaleziono aplikacji: freetube."), QStringLiteral("Application not found: freetube.")},
            {QStringLiteral("Nie znaleziono aplikacji: steamlink."), QStringLiteral("Application not found: steamlink.")},
            {QStringLiteral("Nie znaleziono Box64 lub klienta Spotify."), QStringLiteral("Box64 or the Spotify client was not found.")},
            {QStringLiteral("Nie znaleziono aplikacji. Sprawdź README."), QStringLiteral("Application not found. See README.")},
            {QStringLiteral("Nie udało się uruchomić aplikacji."), QStringLiteral("Unable to start application.")},
            {QStringLiteral("Restart systemu"), QStringLiteral("Restart system")},
            {QStringLiteral("Wyłączanie urządzenia"), QStringLiteral("Shut down device")},
            {QStringLiteral("Uruchomić ponownie Raspberry Pi?"), QStringLiteral("Restart Raspberry Pi?")},
            {QStringLiteral("Bezpiecznie wyłączyć urządzenie?"), QStringLiteral("Safely shut down the device?")},
            {QStringLiteral("Pirate-Box — komunikat"), QStringLiteral("Pirate-Box — message")},
            {QStringLiteral("Ustawienia"), QStringLiteral("Settings")},
            {QStringLiteral("Sieć, język i system"), QStringLiteral("Network, language and system")},
            {QStringLiteral("Zdalny pulpit — VNC"), QStringLiteral("Remote desktop — VNC")},
            {QStringLiteral("Udostępnianie bieżącego ekranu przez WayVNC. Wyłączenie rozłączy klientów VNC. Ustawienie zostanie zachowane po restarcie."), QStringLiteral("Share the current screen via WayVNC. Disabling it will disconnect VNC clients. The setting is retained after restart.")},
            {QStringLiteral("Włącz VNC"), QStringLiteral("Enable VNC")},
            {QStringLiteral("Wyłącz VNC"), QStringLiteral("Disable VNC")},
            {QStringLiteral("Zdalny pulpit"), QStringLiteral("Remote desktop")},
            {QStringLiteral("Włączony"), QStringLiteral("Enabled")},
            {QStringLiteral("Wyłączony"), QStringLiteral("Disabled")},
            {QStringLiteral("Włącz"), QStringLiteral("Enable")},
            {QStringLiteral("Stan VNC"), QStringLiteral("VNC status")},
            {QStringLiteral("VNC — zdalny pulpit"), QStringLiteral("VNC — remote desktop")},
            {QStringLiteral("Terminal"), QStringLiteral("Terminal")},
            {QStringLiteral("Terminal systemowy"), QStringLiteral("System terminal")},
            {QStringLiteral("Pliki NVMe"), QStringLiteral("NVMe files")},
            {QStringLiteral("Biblioteka SMB"), QStringLiteral("SMB library")},
            {QStringLiteral("Filmy i seriale"), QStringLiteral("Movies and series")},
            {QStringLiteral("Filmy i telewizja"), QStringLiteral("Movies and TV")},
            {QStringLiteral("Filmy i transmisje"), QStringLiteral("Videos and live streams")},
            {QStringLiteral("Muzyka i podcasty"), QStringLiteral("Music and podcasts")},
            {QStringLiteral("Internet i VOD"), QStringLiteral("Internet and VOD")},
            {QStringLiteral("Gry retro"), QStringLiteral("Retro games")},
            {QStringLiteral("Gry z komputera"), QStringLiteral("PC game streaming")},
            {QStringLiteral("Zarządzanie DNS"), QStringLiteral("DNS management")},
            {QStringLiteral("Katalog VOD • online"), QStringLiteral("VOD catalogue • online")},
            {QStringLiteral("Katalog VOD"), QStringLiteral("VOD catalogue")},
            {QStringLiteral("Telewizja online"), QStringLiteral("Online TV")},
            {QStringLiteral("Polskie kanały"), QStringLiteral("Polish channels")},
            {QStringLiteral("Telewizja internetowa"), QStringLiteral("Internet TV")},
            {QStringLiteral("Pliki"), QStringLiteral("Files")},
            {QStringLiteral("Dysk sieciowy"), QStringLiteral("Network drive")},
            {QStringLiteral("Ustawienia zapisane"), QStringLiteral("Settings saved")},
            {QStringLiteral("Wybierz język."), QStringLiteral("Select a language.")},
            {QStringLiteral("Stosowanie języka…"), QStringLiteral("Applying language…")},
            {QStringLiteral("Nie udało się uruchomić localectl."), QStringLiteral("Unable to start localectl.")},
            {QStringLiteral("Język zapisany. Uruchom ponownie panel."), QStringLiteral("Language saved. Restart the launcher.")},
            {QStringLiteral("Aplikacja zakończyła się z kodem %1.\nLog: %2"), QStringLiteral("Application exited with code %1.\nLog: %2")},
            {QStringLiteral("%1%2 GiB wolne\n%3"), QStringLiteral("%1%2 GiB free\n%3")},
        };
        return dictionary.value(QString::fromUtf8(sourceText));
    }
};

inline QString pirateTranslate(const QString &source) {
    return QCoreApplication::translate("PirateBoxUI", source.toUtf8().constData());
}
