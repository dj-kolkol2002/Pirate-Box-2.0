#include "ui/components.h"
#include "ui/bluetooth-panel.h"
#include "ui/audio-output-panel.h"
#include "ui/power-confirmation.h"
#include "ui/app-tile.h"
#include "ui/navigation.h"
#include "modules/disk-manager-ui.h"
#include "modules/system-info-ui.h"
#include "modules/recovery-ui.h"
#include "modules/notification-center-ui.h"
#include "modules/adguard-backup-ui.h"
#include "modules/adguard-stats-ui.h"
#include "modules/dns-watchdog-ui.h"
#include "modules/network-ui.h"
#include "modules/display-ui.h"
#include "modules/speedtest-ui.h"
#include "modules/usb-ui.h"
#include "modules/diagnostics-ui.h"
#include "modules/monitoring-ui.h"
#include "modules/watchdog-ui.h"
#include <QTimer>
#include <QByteArray>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <cstring>
#include <cstddef>

#include "modules/pirate-screensaver-ui.h"
#include "modules/pirate-update-ui.h"
#include <QShortcut>
#include "modules/pirate-i18n.h" // PIRATE_I18N_V1
#include <QLocale>
#include <QDebug>
#include <QSignalBlocker>
#include <QApplication>
#include <QAbstractButton>
#include <QComboBox>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const QString kAdminHelper = QStringLiteral(PIRATE_BOX_ADMIN_HELPER);

struct App {
    QString name;
    QString description;
    QString icon;
    QColor color;
    QStringList command;
    QString profile;
    bool folder = false;
    bool settings = false;
};

QString appDirectory() {
    return QApplication::applicationDirPath();
}

QString projectFile(const QString &name) {
    const QString besideBinary = appDirectory() + '/' + name;
    if (QFile::exists(besideBinary))
        return besideBinary;
    const QString installed = QStringLiteral(PIRATE_BOX_DATA_DIR) + '/' + name;
    if (QFile::exists(installed))
        return installed;
    return QDir::currentPath() + '/' + name;
}

QString run(const QString &program, const QStringList &arguments, int timeout = 2500) {
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForFinished(timeout))
        return {};
    return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
}

QString firstLine(const QString &text) {
    return text.section('\n', 0, 0).trimmed();
}

QStringList splitNmcli(const QString &line) {
    QStringList fields;
    QString field;
    bool escaped = false;
    for (const QChar character : line) {
        if (escaped) {
            field += character;
            escaped = false;
        } else if (character == '\\') {
            escaped = true;
        } else if (character == ':') {
            fields << field;
            field.clear();
        } else {
            field += character;
        }
    }
    fields << field;
    return fields;
}

QVector<App> loadApps() {
    QFile file(projectFile(QStringLiteral("apps.json")));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto json = QJsonDocument::fromJson(file.readAll()).array();
    QVector<App> apps;
    apps.reserve(json.size() + 1);
    for (const QJsonValue &value : json) {
        const QJsonObject o = value.toObject();
        App app;
        app.name = o.value("name").toString();
        app.description = o.value("desc").toString();
        app.icon = o.value("icon").toString();
        app.color = QColor(o.value("color").toString());
        for (const QJsonValue &part : o.value("command").toArray())
            app.command << part.toString();
        app.profile = o.value("profile").toString();
        app.folder = o.value("folder").toBool();
        if (!app.name.isEmpty() && !app.command.isEmpty())
            apps << app;
    }
    apps << App{PirateUi::text("Ustawienia"), PirateUi::text("Sieć, język i system"),
                QStringLiteral("settings"), QColor("#4f75d9"), {}, {}, false, true};
    return apps;
}

}

using AppTile = PirateUi::AppTile;

class SettingsPage final : public QWidget {
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent = nullptr) : QWidget(parent) {
        auto *page = new QVBoxLayout(this);
        page->setContentsMargins(PirateUi::px(64), PirateUi::px(36),
                                 PirateUi::px(64), PirateUi::px(36));
        page->setSpacing(PirateUi::px(24));
        auto *top = new QHBoxLayout;
        auto *title = new QLabel(tr("Ustawienia systemu"), this);
        title->setObjectName("pageTitle");
        auto *back = new QPushButton(PirateUi::text("Powrót do ekranu głównego"), this);
        connect(back, &QPushButton::clicked, this, &SettingsPage::backRequested);
        top->addWidget(title);
        top->addStretch();
        top->addWidget(back);
        page->addLayout(top);

        auto *body = new QHBoxLayout;
        body->setSpacing(PirateUi::px(32));
        m_sidebar = new PirateUi::Sidebar(this);
        m_sidebar->setFixedWidth(PirateUi::px(350));
        m_categories = new QStackedWidget(this);
        body->addWidget(m_sidebar);
        body->addWidget(m_categories, 1);
        page->addLayout(body, 1);
        auto category = [this](const QString &name, const QString &symbol,
                               const QString &description) {
            QString navigationName = name == PirateUi::text("Ochrona i odzyskiwanie")
                ? QString(PirateUi::text("Ochrona i\nodzyskiwanie")) : name;
            if (QLocale().language() != QLocale::Polish) {
                if (name == PirateUi::text("Obraz i wygląd"))
                    navigationName = PirateUi::text("Obraz i\nwygląd");
                else if (name == PirateUi::text("Stan i diagnostyka"))
                    navigationName = PirateUi::text("Stan i\ndiagnostyka");
            }
            auto *item = new QListWidgetItem(PirateUi::icon(symbol), navigationName, m_sidebar);
            item->setData(Qt::AccessibleTextRole, name);
            item->setData(Qt::UserRole + 20, symbol);
            item->setToolTip(description);
            auto *content = new QWidget;
            auto *layout = new QVBoxLayout(content);
            layout->setContentsMargins(PirateUi::px(8), 0, PirateUi::px(24), PirateUi::px(16));
            layout->setSpacing(PirateUi::px(20));
            layout->addWidget(PirateUi::label(name, "heading", content));
            layout->addWidget(PirateUi::label(description, "muted", content));
            m_categories->addWidget(PirateUi::scrollArea(content, m_categories));
            return layout;
        };
        auto add = [this](QVBoxLayout *layout, const QString &title, const QString &description,
                          const QString &symbol, const std::function<void()> &callback) {
            layout->addWidget(PirateUi::action(title, description, symbol, this, callback));
        };
        auto *appearance = category(PirateUi::text("Obraz i wygląd"), "display", PirateUi::text("Obraz HDMI, motyw i wygaszacz ekranu."));
        add(appearance, PirateUi::text("Menedżer ekranu"), PirateUi::text("Rozdzielczość, odświeżanie i skalowanie"), "display",
            [this] { PirateDisplay::open(this); });
        appearance->addWidget(makeAppearanceGroup());
        appearance->addWidget(PirateScreensaver::makeGroup(this));
        appearance->addStretch();

        auto *audio = category(PirateUi::text("Dźwięk i Bluetooth"), "audio", PirateUi::text("Wyjścia dźwięku i urządzenia bezprzewodowe."));
        add(audio, PirateUi::text("Dźwięk"), PirateUi::text("Wyjście, głośność, wyciszenie i test stereo"), "audio",
            [this] { PirateAudioOutput::open(this); });
        add(audio, PirateUi::text("Urządzenia Bluetooth"), PirateUi::text("Słuchawki, piloty i kontrolery — połącz po swojemu"), "bluetooth",
            [this] { PirateBluetooth::open(this); });
        audio->addStretch();

        auto *network = category(PirateUi::text("Sieć i dostęp"), "globe", PirateUi::text("Połączenia, profile sieciowe i zdalny pulpit."));
        add(network, PirateUi::text("Menedżer sieci"), PirateUi::text("Status, Wi-Fi, adresacja IP i DNS"), "globe",
            [this] { PirateNetwork::open(this); });
        add(network, "Speedtest", PirateUi::text("Pomiar prędkości i historia wyników"), "speedtest",
            [this] { PirateSpeedtest::open(this); });
        network->addWidget(makeNetworkGroup());
        network->addWidget(makeVncGroup());
        network->addStretch();

        auto *disks = category(PirateUi::text("Dyski i urządzenia"), "disk", PirateUi::text("Pamięć masowa, SMART i nośniki USB."));
        add(disks, PirateUi::text("Menedżer dysków"), PirateUi::text("Stan dysków i szczegóły SMART"), "disk",
            [this] { PirateDiskManager::open(this); });
        add(disks, PirateUi::text("Urządzenia USB"), PirateUi::text("Montowanie i bezpieczne odłączanie"), "folder",
            [this] { PirateUsb::open(this); });
        disks->addStretch();

        auto *system = category("System", "settings", PirateUi::text("Ustawienia urządzenia, usługi i aktualizacje."));
        system->addWidget(makeRegionalGroup());
        system->addWidget(makeServicesGroup());
        system->addWidget(PirateUpdate::makeGroup(this));
        add(system, PirateUi::text("Informacje o systemie"), PirateUi::text("Sprzęt, oprogramowanie i eksport raportu"), "settings",
            [this] { PirateSystemInfo::open(this); });
        system->addStretch();

        auto *health = category(PirateUi::text("Stan i diagnostyka"), "activity", PirateUi::text("Pomiary, raporty i komunikaty systemowe."));
        add(health, PirateUi::text("Monitoring systemu"), PirateUi::text("Procesor, pamięć, temperatura, dysk i transfer"), "activity",
            [this] { PirateMonitor::open(this); });
        add(health, PirateUi::text("Centrum diagnostyczne"), PirateUi::text("Diagnostyka i eksport raportu"), "terminal",
            [this] { PirateDiagnostics::open(this); });
        add(health, PirateUi::text("Centrum powiadomień"), PirateUi::text("Historia i szczegóły powiadomień"), "bell",
            [this] { PirateNotifications::open(this); });
        health->addStretch();

        auto *recovery = category(PirateUi::text("Ochrona i odzyskiwanie"), "shield",
            PirateUi::text("Watchdog, kopie zapasowe i stabilna wersja aplikacji."));
        add(recovery, PirateUi::text("Watchdog — zarządzanie"), PirateUi::text("Stan automatycznego odzyskiwania oraz DNS / AdGuard"), "shield",
            [this] { pirateOpenWatchdog(this); });
        add(recovery, PirateUi::text("Backup AdGuard"), PirateUi::text("Status kopii i istniejące działania backupu"), "disk",
            [this] { PirateAdguardBackup::open(this); });
        add(recovery, "Recovery Mode", PirateUi::text("Zarządzanie stabilną wersją Pirate-Box"), "shield",
            [this] { PirateRecovery::open(this, projectFile(QStringLiteral("apps.json"))); });
        recovery->addStretch();

        connect(m_sidebar, &QListWidget::currentRowChanged, this, [this](int row) {
            m_categories->setCurrentIndex(row);
            for (auto *heading : m_categories->currentWidget()->findChildren<QLabel *>()) {
                if (heading->property("uiRole").toString() == "heading") {
                    PirateUi::transition(heading);
                    break;
                }
            }
        });
        connect(m_sidebar, &PirateUi::Sidebar::contentRequested, this, [this] {
            for (auto *widget : m_categories->currentWidget()->findChildren<QWidget *>()) {
                if (widget->isVisible() && widget->isEnabled() && widget->focusPolicy() != Qt::NoFocus) {
                    widget->setFocus(Qt::OtherFocusReason);
                    break;
                }
            }
        });
        m_sidebar->setCurrentRow(0);
        setFocusProxy(m_sidebar);
        PirateUi::tuneLayout(page);

        m_status = new QLabel(this);
        m_status->setObjectName("status");
        m_status->setWordWrap(true);
        page->addWidget(m_status);
        reload();
        QTimer::singleShot(0, this, [this] {
            QSettings settings(QDir::homePath() + "/.config/pirate-box/settings.ini", QSettings::IniFormat);
            if (settings.value("remote/vncEnabled", true).toBool()) startVnc();
        });
    }

    ~SettingsPage() override {
        if (m_vncProcess && m_vncProcess->state() != QProcess::NotRunning) {
            disconnect(m_vncProcess, nullptr, this, nullptr);
            m_vncProcess->terminate();
            if (!m_vncProcess->waitForFinished(1000)) {
                m_vncProcess->kill();
                m_vncProcess->waitForFinished(1000);
            }
        }
    }

    void reload() {
        {
            const QSignalBlocker blocker(m_locale);
            m_locale->clear();
            const QStringList locales = run("locale", {"-a"}).split('\n', Qt::SkipEmptyParts);
            const QString current = pirateSystemLocale();
            auto norm = [](QString value) { return value.trimmed().toLower().remove('-'); };
            int selected = -1;
            for (const QString &item : locales) {
                m_locale->addItem(item.trimmed());
                if (norm(item) == norm(current)) selected = m_locale->count() - 1;
            }
            m_locale->setCurrentIndex(selected);
        }

        const QString zone = firstLine(run("timedatectl", {"show", "--property=Timezone", "--value"}));
        const int zoneIndex = m_timezone->findText(zone, Qt::MatchFixedString);
        if (zoneIndex >= 0) m_timezone->setCurrentIndex(zoneIndex);
        m_hostname->setText(firstLine(run("hostnamectl", {"--static"})));
        m_networkStatus->setText(firstLine(run("nmcli", {"-t", "-f", "NAME,TYPE,DEVICE", "connection", "show", "--active"}))
                                    .replace(':', "  ·  "));
        loadWifi();
        loadServices();
        setStatus(tr("Odczytano bieżące ustawienia."));
    }

signals:
    void backRequested();
    void themeChanged(bool dark);

protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Escape) {
            emit backRequested();
            event->accept();
            return;
        }
        QWidget::keyPressEvent(event);
    }

private:
    PirateUi::Sidebar *m_sidebar = nullptr;
    QStackedWidget *m_categories = nullptr;
    QGroupBox *group(const QString &title) {
        auto *box = new QGroupBox(title, this);
        box->setObjectName("settingsGroup");
        return box;
    }

    QWidget *makeRegionalGroup() {
        auto *box = group(tr("Język, czas i urządzenie"));
        auto *form = new QFormLayout(box);
        m_locale = new QComboBox(box);
        m_locale->setAccessibleName(tr("Język systemu"));
        auto *applyLocale = new QPushButton(tr("Zastosuj język"), box);
        connect(applyLocale, &QPushButton::clicked, this, [this] {
            const QString selectedLocale = m_locale->currentText().trimmed();
            if (selectedLocale.isEmpty()) {
                setStatus(tr("Wybierz język."));
                return;
            }
            QString language = selectedLocale.section('.', 0, 0).section('@', 0, 0);
            if (language == "C" || language == "POSIX") language.clear();
            auto *localeProcess = new QProcess(this);
            setStatus(tr("Stosowanie języka…"));
            connect(localeProcess, &QProcess::errorOccurred, this,
                    [this, localeProcess](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) {
                    setStatus(tr("Nie udało się uruchomić localectl."));
                    localeProcess->deleteLater();
                }
            });
            connect(localeProcess, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                    [this, localeProcess](int code, QProcess::ExitStatus status) {
                const QString error = QString::fromUtf8(localeProcess->readAllStandardError()).trimmed();
                if (status == QProcess::NormalExit && code == 0) {
                    // Restart only this application, not labwc or the system.
                    QCoreApplication::exit(73);
                } else {
                    setStatus(tr("Zmiana nie została zastosowana: %1").arg(error));
                }
                localeProcess->deleteLater();
            });
            localeProcess->start("/usr/bin/localectl", {
                "--no-ask-password", "set-locale", "LANG=" + selectedLocale,
                "LANGUAGE=" + language});
        });
        auto *localeRow = new QHBoxLayout;
        localeRow->addWidget(m_locale, 1);
        localeRow->addWidget(applyLocale);
        form->addRow(tr("Język:"), localeRow);

        m_timezone = new QComboBox(box);
        m_timezone->setEditable(true);
        for (const QString &zone : availableTimezones()) m_timezone->addItem(zone);
        auto *applyTimezone = new QPushButton(tr("Zastosuj strefę"), box);
        connect(applyTimezone, &QPushButton::clicked, this, [this] {
            runAdmin("set-timezone", {m_timezone->currentText()});
        });
        auto *zoneRow = new QHBoxLayout;
        zoneRow->addWidget(m_timezone, 1);
        zoneRow->addWidget(applyTimezone);
        form->addRow(tr("Strefa czasowa:"), zoneRow);

        m_hostname = new QLineEdit(box);
        m_hostname->setMaxLength(63);
        m_hostname->setAccessibleName(tr("Nazwa hosta"));
        auto *applyHost = new QPushButton(tr("Zmień nazwę"), box);
        connect(applyHost, &QPushButton::clicked, this, [this] {
            runAdmin("set-hostname", {m_hostname->text()});
        });
        auto *hostRow = new QHBoxLayout;
        hostRow->addWidget(m_hostname, 1);
        hostRow->addWidget(applyHost);
        form->addRow(tr("Nazwa hosta:"), hostRow);
        return box;
    }

    QWidget *makeNetworkGroup() {
        auto *box = group(tr("Sieć"));
        auto *form = new QFormLayout(box);
        m_networkStatus = new QLabel(box);
        m_networkStatus->setWordWrap(true);
        form->addRow(tr("Aktywne połączenie:"), m_networkStatus);

        m_wifi = new QComboBox(box);
        m_wifi->setAccessibleName(tr("Sieć Wi-Fi"));
        auto *refreshWifi = new QPushButton(tr("Odśwież"), box);
        connect(refreshWifi, &QPushButton::clicked, this, &SettingsPage::loadWifi);
        auto *wifiRow = new QHBoxLayout;
        wifiRow->addWidget(m_wifi, 1);
        wifiRow->addWidget(refreshWifi);
        form->addRow(tr("Wi-Fi:"), wifiRow);

        m_wifiPassword = new QLineEdit(box);
        m_wifiPassword->setEchoMode(QLineEdit::Password);
        m_wifiPassword->setAccessibleName(tr("Hasło Wi-Fi"));
        m_wifiPassword->setPlaceholderText(tr("Pozostaw puste dla otwartej sieci"));
        form->addRow(tr("Hasło:"), m_wifiPassword);
        auto *connectWifi = new QPushButton(tr("Połącz z Wi-Fi"), box);
        connect(connectWifi, &QPushButton::clicked, this, [this] {
            const QString ssid = m_wifi->currentData().toString();
            if (ssid.isEmpty()) {
                setStatus(tr("Wybierz sieć Wi-Fi."));
                return;
            }
            runAdmin("wifi-connect", {ssid}, tr("Łączenie z siecią Wi-Fi…"), m_wifiPassword->text() + '\n');
            m_wifiPassword->clear();
        });
        form->addRow({}, connectWifi);
        return box;
    }

    QWidget *makeAppearanceGroup() {
        auto *box = group(tr("Wygląd"));
        auto *form = new QFormLayout(box);
        m_theme = new QComboBox(box);
        m_theme->addItem(tr("Ciemny"), true);
        m_theme->addItem(tr("Jasny"), false);
        const bool dark = QSettings(QDir::homePath() + "/.config/pirate-box/settings.ini", QSettings::IniFormat)
                              .value("appearance/dark", true).toBool();
        m_theme->setCurrentIndex(dark ? 0 : 1);
        auto *applyTheme = new QPushButton(tr("Zastosuj motyw"), box);
        connect(applyTheme, &QPushButton::clicked, this, [this] {
            const bool darkTheme = m_theme->currentData().toBool();
            QSettings settings(QDir::homePath() + "/.config/pirate-box/settings.ini", QSettings::IniFormat);
            settings.setValue("appearance/dark", darkTheme);
            QSettings gtk(QDir::homePath() + "/.config/gtk-3.0/settings.ini", QSettings::IniFormat);
            gtk.setValue("Settings/gtk-application-prefer-dark-theme", darkTheme);
            gtk.setValue("Settings/gtk-theme-name", darkTheme ? "Adwaita-dark" : "Adwaita");
            emit themeChanged(darkTheme);
            setStatus(tr("Motyw launchera został zastosowany. Aplikacje systemowe mogą wymagać ponownego uruchomienia."));
        });
        auto *row = new QHBoxLayout;
        row->addWidget(m_theme, 1);
        row->addWidget(applyTheme);
        form->addRow(tr("Motyw systemu:"), row);
        return box;
    }

    QWidget *makeServicesGroup() {
        auto *box = group(tr("Usługi wbudowane"));
        auto *layout = new QVBoxLayout(box);

        auto *description = new QLabel(tr("Zmiana usługi wymaga potwierdzenia administratora. "
                                          "Wyłączenie SSH odetnie zdalny dostęp do urządzenia."), box);
        description->setWordWrap(true);
        description->setObjectName("hint");
        layout->addWidget(description);
        for (const auto &[service, label] : {
                 std::pair<QString, QString>{"ssh", tr("SSH — zdalny terminal")},
                 {"smbd", tr("SMB — udostępnianie plików")},
                 {"avahi-daemon", tr("Avahi — wykrywanie w sieci")},
                 {"bluetooth", tr("Bluetooth")}
             }) {
            auto *line = new QHBoxLayout;
            auto *enabled = new QCheckBox(label, box);
            enabled->setProperty("serviceName", service);
            enabled->setProperty("serviceLabel", label);
            m_services << enabled;
            line->addWidget(enabled);
            line->addStretch();
            auto *apply = new QPushButton(tr("Zastosuj"), box);
            connect(apply, &QPushButton::clicked, this, [this, enabled, service] {
                const QString action = enabled->isChecked() ? "enable" : "disable";
                const QString warning = service == QStringLiteral("ssh") && action == QStringLiteral("disable")
                    ? tr("Wyłączenie SSH zerwie bieżące połączenia zdalne. Kontynuować?")
                    : tr("Zastosować zmianę usługi?");
                if (PirateUi::question(this, tr("Potwierdź zmianę"), warning,
                                          QMessageBox::Cancel | QMessageBox::Apply, QMessageBox::Cancel)
                    != QMessageBox::Apply)
                    return;
                runAdmin("set-service", {service, action});
            });
            line->addWidget(apply);
            layout->addLayout(line);
        }
        return box;
    }

    QWidget *makeVncGroup() {
        auto *box = group(tr("Zdalny pulpit — VNC"));
        auto *layout = new QVBoxLayout(box);
        auto *description = new QLabel(tr("Udostępnianie bieżącego ekranu przez WayVNC. "
                                          "Wyłączenie rozłączy klientów VNC. Ustawienie zostanie zachowane po restarcie."), box);
        description->setWordWrap(true);
        description->setObjectName("hint");
        layout->addWidget(description);
        auto *line = new QHBoxLayout;
        m_vncStatus = new QLabel(tr("Wyłączony"), box);
        m_vncStatus->setWordWrap(true);
        line->addWidget(m_vncStatus, 1);
        m_vncEnable = new QPushButton(tr("Włącz VNC"), box);
        m_vncDisable = new QPushButton(tr("Wyłącz VNC"), box);
        line->addWidget(m_vncEnable);
        line->addWidget(m_vncDisable);
        layout->addLayout(line);

        m_vncProcess = new QProcess(this);
        m_vncProcess->setProcessChannelMode(QProcess::MergedChannels);
        m_vncStopTimer = new QTimer(this);
        m_vncStopTimer->setSingleShot(true);
        m_vncStopTimer->setInterval(3000);
        connect(m_vncStopTimer, &QTimer::timeout, this, [this] {
            if (m_vncStopping && m_vncProcess->state() != QProcess::NotRunning)
                m_vncProcess->kill();
        });
        connect(m_vncProcess, &QProcess::stateChanged, this, [this](QProcess::ProcessState) {
            updateVncButtons();
        });
        connect(m_vncProcess, &QProcess::started, this, [this] {
            m_vncStatus->setText(tr("Uruchomiony — WayVNC"));
        });
        connect(m_vncProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                m_vncStatus->setText(tr("Nie udało się uruchomić WayVNC: %1").arg(m_vncProcess->errorString()));
                updateVncButtons();
            }
        });
        connect(m_vncProcess, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this](int code, QProcess::ExitStatus) {
            m_vncStopTimer->stop();
            if (m_vncStopping)
                m_vncStatus->setText(tr("Wyłączony"));
            else
                m_vncStatus->setText(tr("WayVNC zakończył pracę (kod %1). Log: %2").arg(code).arg(vncLogPath()));
            m_vncStopping = false;
            updateVncButtons();
        });
        connect(m_vncEnable, &QPushButton::clicked, this, [this] {
            if (saveVncPreference(true)) startVnc();
        });
        connect(m_vncDisable, &QPushButton::clicked, this, [this] {
            if (m_vncProcess->state() != QProcess::NotRunning &&
                PirateUi::question(this, tr("Wyłącz VNC"),
                    tr("Bieżące połączenie VNC zostanie rozłączone. Aby ponownie włączyć VNC, użyj telewizora lub SSH. Kontynuować?"),
                    QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                return;
            if (!saveVncPreference(false)) return;
            if (m_vncProcess->state() == QProcess::NotRunning) {
                m_vncStatus->setText(tr("Wyłączony — także po restarcie"));
                updateVncButtons();
                return;
            }
            m_vncStopping = true;
            m_vncStatus->setText(tr("Wyłączanie…"));
            updateVncButtons();
            m_vncStopTimer->start();
            m_vncProcess->terminate();
        });
        updateVncButtons();
        return box;
    }

    QString vncLogPath() const {
        return QDir::homePath() + "/.local/state/pirate-box/logs/wayvnc.log";
    }

    bool saveVncPreference(bool enabled) {
        QSettings settings(QDir::homePath() + "/.config/pirate-box/settings.ini", QSettings::IniFormat);
        settings.setValue("remote/vncEnabled", enabled);
        settings.sync();
        if (settings.status() != QSettings::NoError) {
            m_vncStatus->setText(tr("Nie udało się zapisać ustawienia VNC."));
            return false;
        }
        return true;
    }

    void updateVncButtons() {
        const bool stopped = m_vncProcess->state() == QProcess::NotRunning;
        m_vncEnable->setEnabled(stopped && !m_vncStopping);
        // Pozwala również wyłączyć autostart, gdy proces zakończył się błędem.
        m_vncDisable->setEnabled(!m_vncStopping && m_vncProcess->state() != QProcess::Starting);
    }

    void startVnc() {
        if (m_vncProcess->state() != QProcess::NotRunning || m_vncStopping) return;
        const QString executable = QStandardPaths::findExecutable("wayvnc");
        if (executable.isEmpty()) {
            m_vncStatus->setText(tr("Brak WayVNC. Zainstaluj pakiet: sudo apt install wayvnc"));
            return;
        }
        if (!QDir().mkpath(QFileInfo(vncLogPath()).absolutePath())) {
            m_vncStatus->setText(tr("Nie można utworzyć katalogu logów WayVNC."));
            return;
        }
        // Zachowaj istniejący config WayVNC: adres, port, uwierzytelnianie i TLS.
        // Proces dziedziczy WAYLAND_DISPLAY z sesji labwc, nie wymaga roota.
        m_vncProcess->setStandardOutputFile(vncLogPath(), QIODevice::Append);
        m_vncStatus->setText(tr("Uruchamianie WayVNC…"));
        m_vncProcess->start(executable, QStringList{});
        updateVncButtons();
    }

    QStringList availableTimezones() const {
        QStringList zones;
        QDirIterator it("/usr/share/zoneinfo", QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString full = it.next();
            const QString rel = QDir("/usr/share/zoneinfo").relativeFilePath(full);
            if (!rel.contains('/') || rel.startsWith("posix/") || rel.startsWith("right/")
                || rel == "localtime" || rel == "posixrules")
                continue;
            zones << rel;
        }
        zones.sort();
        return zones;
    }

    void loadWifi() {
        m_wifi->clear();
        const QString output = run("nmcli", {"-t", "--escape", "yes", "-f", "IN-USE,SSID,SIGNAL", "device", "wifi", "list", "--rescan", "auto"}, 8000);
        for (const QString &line : output.split('\n', Qt::SkipEmptyParts)) {
            const QStringList fields = splitNmcli(line);
            if (fields.size() < 3 || fields.at(1).isEmpty())
                continue;
            const QString ssid = fields.at(1);
            m_wifi->addItem(QString("%1  (%2%)").arg(ssid, fields.at(2)), ssid);
        }
        if (m_wifi->count() == 0)
            m_wifi->addItem(tr("Brak widocznych sieci Wi-Fi"), QString());
    }

    void loadServices() {
        for (QCheckBox *check : m_services) {
            const QString service = check->property("serviceName").toString();
            check->setText(check->property("serviceLabel").toString());
            const QString state = run("systemctl", {"is-enabled", service});
            check->setChecked(state == "enabled");
            check->setEnabled(state != "not-found");
            if (state == "not-found") check->setText(check->text() + tr(" (niedostępna)"));
        }
    }

    void runAdmin(const QString &operation, const QStringList &arguments,
                  const QString &pending = {}, const QString &input = {}) {
        if (!QFileInfo::exists(kAdminHelper)) {
            setStatus(tr("Brak zainstalowanego helpera administracyjnego. Uruchom: sudo cmake --install build"));
            return;
        }
        setStatus(pending.isEmpty() ? tr("Trwa stosowanie zmian…") : pending);
        auto *process = new QProcess(this);
        QStringList adminArguments{kAdminHelper, operation};
        adminArguments += arguments;
        connect(process, &QProcess::started, this, [process, input] {
            if (!input.isEmpty()) process->write(input.toUtf8());
            process->closeWriteChannel();
        });
        connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, process](int exitCode, QProcess::ExitStatus exitStatus) {
            const QString error = QString::fromUtf8(process->readAllStandardError()).trimmed();
            const QString output = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
            if (exitStatus == QProcess::NormalExit && exitCode == 0) {
                setStatus(tr("Zmiana została zastosowana."));
                reload();
            } else {
                setStatus(tr("Zmiana nie została zastosowana: %1").arg(firstLine(error.isEmpty() ? output : error)));
            }
            process->deleteLater();
        });
        if (adminArguments.size() >= 2 &&
            adminArguments.at(adminArguments.size() - 2) == "set-locale") {

            const QString locale = adminArguments.last();

            QString language = locale.section('.', 0, 0)
                                     .section('@', 0, 0);

            if (language == "C" || language == "POSIX")
                language.clear();

            process->start("/usr/bin/localectl", {
                "--no-ask-password",
                "set-locale",
                "LANG=" + locale,
                "LANGUAGE=" + language
            });

        } else {
            process->start("pkexec", adminArguments);
        }
    }

    void setStatus(const QString &text) { m_status->setText(text); }

    QComboBox *m_locale = nullptr;
    QComboBox *m_timezone = nullptr;
    QLineEdit *m_hostname = nullptr;
    QLabel *m_networkStatus = nullptr;
    QComboBox *m_wifi = nullptr;
    QLineEdit *m_wifiPassword = nullptr;
    QComboBox *m_theme = nullptr;
    QLabel *m_status = nullptr;
    QVector<QCheckBox *> m_services;
    QProcess *m_vncProcess = nullptr;
    QTimer *m_vncStopTimer = nullptr;
    QLabel *m_vncStatus = nullptr;
    QPushButton *m_vncEnable = nullptr;
    QPushButton *m_vncDisable = nullptr;
    bool m_vncStopping = false;
};

class Launcher final : public QWidget {
    Q_OBJECT
public:
    Launcher() : m_apps(loadApps()) {
        PirateUi::applyTheme(QSettings(QDir::homePath() + "/.config/pirate-box/settings.ini",
                                      QSettings::IniFormat).value("appearance/dark", true).toBool());

        // PIRATE-BOX SPEEDTEST
        App speedtestApp{};
        speedtestApp.name = QStringLiteral("Speedtest");
        speedtestApp.description =
            PirateUi::text("Test prędkości internetu");
        speedtestApp.icon = QStringLiteral("speedtest");
        speedtestApp.color = QColor("#148C89");
        speedtestApp.command =
            QStringList{QStringLiteral("@speedtest")};
        speedtestApp.settings = false;
        speedtestApp.folder = false;

        qsizetype speedtestPosition = m_apps.size();

        for (qsizetype i = 0; i < m_apps.size(); ++i) {
            if (m_apps.at(i).settings) {
                speedtestPosition = i;
                break;
            }
        }

        m_apps.insert(speedtestPosition, speedtestApp);

        setWindowTitle("Pirate-Box 2.0");
        setProperty("uiRole", "root");
        setMinimumSize(800, 480);
        auto *stack = new QStackedLayout(this);
        stack->setContentsMargins(0, 0, 0, 0);
        stack->setStackingMode(QStackedLayout::StackOne);
        m_stack = stack;

        auto *home = new QWidget(this);
        auto *layout = new QVBoxLayout(home);
        layout->setContentsMargins(PirateUi::px(64), PirateUi::px(36),
                                   PirateUi::px(64), PirateUi::px(36));
        layout->setSpacing(PirateUi::px(20));
        auto *header = new QHBoxLayout;
        auto *brand = new QLabel("PIRATE-BOX 2.0", home);
        brand->setObjectName("brand");
        auto *subtitle = new QLabel(PirateUi::text("Twoje centrum rozrywki"), home);
        subtitle->setObjectName("subtitle");
        auto *brandBox = new QVBoxLayout;
        brandBox->addWidget(brand);
        brandBox->addWidget(subtitle);
        header->addLayout(brandBox);
        header->addStretch();
        m_telemetry = new QLabel(home);
        m_telemetry->setObjectName("telemetry");
        m_telemetry->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_telemetry->setTextFormat(Qt::PlainText);
        header->addWidget(m_telemetry, 0, Qt::AlignRight);
        layout->addLayout(header);
        m_spotlight = new QLabel(tr("Co dziś oglądamy?"), home);
        m_spotlight->setObjectName("spotlight");
        m_spotlight->setTextFormat(Qt::PlainText);
        layout->addWidget(m_spotlight);
        m_description = PirateUi::label(PirateUi::text("Wybierz aplikację i zacznij oglądać."), "muted", home);
        layout->addWidget(m_description);
        layout->addWidget(PirateUi::label(PirateUi::text("Aplikacje"), "sectionTitle", home));

        auto *content = new QWidget;
        m_grid = new QGridLayout(content);
        m_grid->setContentsMargins(0, 0, PirateUi::px(12), 0);
        m_grid->setSpacing(PirateUi::px(16));
        m_grid->setAlignment(Qt::AlignTop);
        m_homeScroll = PirateUi::scrollArea(content, home);
        layout->addWidget(m_homeScroll, 1);
        for (int i = 0; i < m_apps.size(); ++i) {
            App displayApp = m_apps.at(i);
            displayApp.name = pirateTranslate(displayApp.name);
            displayApp.description = pirateTranslate(displayApp.description);
            auto *tile = new AppTile(displayApp.name, displayApp.description,
                                     displayApp.icon, displayApp.color, content);
            connect(tile, &QAbstractButton::clicked, this, [this, i] { activate(i); });
            connect(tile, &AppTile::focused, this, [this, i] {
                m_selected = i;
                m_spotlight->setText(pirateTranslate(m_apps.at(i).name));
                m_description->setText(pirateTranslate(m_apps.at(i).description));
                PirateUi::transition(m_spotlight);
            });
            m_tiles << tile;
            m_grid->addWidget(tile, i / m_columns, i % m_columns);
        }
        for (int col = 0; col < m_columns; ++col) m_grid->setColumnStretch(col, 1);

        auto *footer = new QHBoxLayout;
        auto *legend = new QLabel(PirateUi::text("↑ ↓ ← →  Wybierz     OK / Enter  Otwórz     Wstecz  Powrót"), home);
        legend->setObjectName("hint");
        legend->setWordWrap(true);
        footer->addWidget(legend, 1);
        auto *restart = new QPushButton(tr("Restart"), home);
        auto *poweroff = new QPushButton(tr("Wyłącz"), home);
        restart->setObjectName("secondaryAction");
        poweroff->setObjectName("dangerAction");
        poweroff->setIcon(PirateUi::icon("power"));
        poweroff->setProperty("uiIcon", "power");
        restart->setProperty("homeNavigation", true);
        poweroff->setProperty("homeNavigation", true);
        connect(restart, &QPushButton::clicked, this, [this] { power("reboot"); });
        connect(poweroff, &QPushButton::clicked, this, [this] { power("poweroff"); });
        m_powerButtons << restart << poweroff;
        footer->addWidget(restart);
        footer->addWidget(poweroff);
        layout->addLayout(footer);
        stack->addWidget(home);

        m_settings = new SettingsPage(this);
        connect(m_settings, &SettingsPage::backRequested, this, &Launcher::showHome);
        connect(m_settings, &SettingsPage::themeChanged, this, &Launcher::applyTheme);
        stack->addWidget(m_settings);

        // PIRATE_GLOBAL_ESCAPE
        auto *escapeShortcut = new QShortcut(
            QKeySequence(Qt::Key_F12), this
        );

        escapeShortcut->setContext(
            Qt::WidgetWithChildrenShortcut
        );

        connect(escapeShortcut, &QShortcut::activated,
                this, [this] {
            showHome();
        });

        auto *timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, &Launcher::refresh);
        timer->start(3000);
        applyTheme(QSettings(QDir::homePath() + "/.config/pirate-box/settings.ini", QSettings::IniFormat)
                       .value("appearance/dark", true).toBool());
        refresh();
        QTimer::singleShot(0, this, [this] { reflowTiles(); });
        if (screen()) {
            connect(screen(), &QScreen::geometryChanged, this, [this] {
                applyTheme(PirateUi::darkStorage());
                reflowTiles();
            });
        }
        if (!m_tiles.isEmpty()) m_tiles.first()->setFocus();
    }

protected:
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        reflowTiles();
    }

    void closeEvent(QCloseEvent *event) override {
        event->ignore(); // Alt+F4 belongs to the foreground app, not the home screen.
    }

    void keyPressEvent(QKeyEvent *event) override {
        if (m_stack->currentIndex() != 0) {
            QWidget::keyPressEvent(event);
            return;
        }
        if ((event->key() == Qt::Key_Escape || event->key() == Qt::Key_Home) && !m_tiles.isEmpty()) {
            m_tiles.first()->setFocus();
            return;
        }
        int tileIndex = -1;
        for (int i = 0; i < m_tiles.size(); ++i) {
            if (m_tiles.at(i) == focusWidget()) {
                tileIndex = i;
                break;
            }
        }
        if (tileIndex >= 0) {
            int next = tileIndex;
            if (event->key() == Qt::Key_Left && tileIndex % m_columns)
                next = tileIndex - 1;
            else if (event->key() == Qt::Key_Right && tileIndex % m_columns < m_columns - 1
                     && tileIndex + 1 < m_tiles.size())
                next = tileIndex + 1;
            else if (event->key() == Qt::Key_Up && tileIndex >= m_columns)
                next = tileIndex - m_columns;
            else if (event->key() == Qt::Key_Down && tileIndex + m_columns < m_tiles.size())
                next = tileIndex + m_columns;
            else if (event->key() == Qt::Key_Down && !m_powerButtons.isEmpty()) {
                m_powerButtons.at(tileIndex % m_columns < m_columns / 2 ? 0 : 1)->setFocus();
                return;
            } else {
                event->accept();
                return;
            }
            m_tiles.at(next)->setFocus();
            return;
        }
        const int powerIndex = m_powerButtons.indexOf(qobject_cast<QPushButton *>(focusWidget()));
        if (powerIndex >= 0) {
            if (event->key() == Qt::Key_Up) {
                if (!m_tiles.isEmpty()) {
                    const int lastRow = (int(m_tiles.size()) - 1) / m_columns * m_columns;
                    m_tiles.at(qMin(int(m_tiles.size()) - 1, lastRow + powerIndex))->setFocus();
                }
                return;
            }
            if (event->key() == Qt::Key_Left || event->key() == Qt::Key_Right) {
                m_powerButtons.at(event->key() == Qt::Key_Left ? 0 : 1)->setFocus();
                return;
            }
        }
        QWidget::keyPressEvent(event);
    }

private:
    void reflowTiles() {
        if (!m_homeScroll || !m_grid) return;
        const int columns = qBound(2, m_homeScroll->viewport()->width() / PirateUi::px(380), 6);
        if (columns == m_columns) return;
        for (int column = 0; column < m_columns; ++column) m_grid->setColumnStretch(column, 0);
        for (AppTile *tile : m_tiles) m_grid->removeWidget(tile);
        m_columns = columns;
        for (int i = 0; i < m_tiles.size(); ++i)
            m_grid->addWidget(m_tiles.at(i), i / m_columns, i % m_columns);
        for (int column = 0; column < m_columns; ++column) m_grid->setColumnStretch(column, 1);
    }

    void refresh() {
        const QDateTime now = QDateTime::currentDateTime();
        QString temperature;
        QFile temp("/sys/class/thermal/thermal_zone0/temp");
        if (temp.open(QIODevice::ReadOnly)) {
            const double celsius = QString::fromUtf8(temp.readAll()).trimmed().toDouble() / 1000.0;
            temperature = QString("CPU %1°C  ·  ").arg(qRound(celsius));
        }
        const auto disk = QStorageInfo::root().bytesAvailable() / (1024 * 1024 * 1024);
        PirateAdguardStats::setText(m_telemetry, pirateTranslate(QStringLiteral("%1%2 GiB wolne\n%3"))
            .arg(temperature).arg(disk).arg(QLocale().toString(now, "HH:mm  ·  d MMMM yyyy")));
    }

    void activate(int index) {
        m_selected = index;
        const App &app = m_apps.at(index);
        if (app.settings) {
            m_settings->reload();
            m_stack->setCurrentWidget(m_settings);
            m_settings->setFocus();
            return;
        }
        if (m_process) return;
        QStringList command = app.command;
        if (command.isEmpty()) return;

        if (command.first() == "@speedtest") {
            PirateSpeedtest::open(this);

            if (m_selected < m_tiles.size())
                m_tiles.at(m_selected)->setFocus();

            return;
        }

        QString workingDirectory;
        if (command.first() == "@browser") {
            const QString firefox = QStandardPaths::findExecutable("firefox-esr").isEmpty()
                ? QStandardPaths::findExecutable("firefox") : QStandardPaths::findExecutable("firefox-esr");
            if (firefox.isEmpty()) return warning(tr("Zainstaluj firefox-esr."));
            QString profile = QDir::homePath() + "/.local/share/pirate-box/firefox/" + app.profile;
            QDir().mkpath(profile);
            command = {firefox, "--no-remote", "--profile", profile, "--kiosk", command.value(1)};
        } else if (command.first() == "@freetube") {
            const QString freetube = QStandardPaths::findExecutable("freetube");
            if (freetube.isEmpty()) return warning(tr("Nie znaleziono aplikacji: freetube."));
            command = {freetube, qEnvironmentVariableIsSet("DISPLAY") ? "--ozone-platform=x11" : "--ozone-platform=wayland"};
            if (qEnvironmentVariableIntValue("PIRATE_FREETUBE_SOFTWARE") == 1)
                command << "--disable-gpu";
        } else if (command.first() == "@steamlink") {
            const QString steamLink = QStandardPaths::findExecutable("steamlink");
            if (steamLink.isEmpty()) return warning(tr("Nie znaleziono aplikacji: steamlink."));
            command = {steamLink};
        } else if (command.first() == "@spicetify" || command.first() == "@spotify") {
            const QString box64 = QStandardPaths::findExecutable("box64");
            const QString spotifyDirectory = QDir::homePath() + "/Applications/Spotify/usr/share/spotify";
            const QString spotify = spotifyDirectory + "/spotify";
            if (box64.isEmpty() || !QFileInfo::exists(spotify))
                return warning(tr("Nie znaleziono Box64 lub klienta Spotify."));
            command = {box64, spotify};
            workingDirectory = spotifyDirectory;
        } else {
            command[0] = QStandardPaths::findExecutable(command.first());
            for (QString &part : command) part.replace("~", QDir::homePath());
        }
        if (command.first().isEmpty()) return warning(tr("Nie znaleziono aplikacji. Sprawdź README."));
        if (app.folder) QDir().mkpath(command.last());
        startProcess(command, app.name, workingDirectory);
    }

    void startProcess(const QStringList &command, const QString &name, const QString &workingDirectory = {}) {
        const QString logDirectory = QDir::homePath() + "/.local/state/pirate-box/logs";
        QDir().mkpath(logDirectory);
        const QString log = logDirectory + '/' + name.toLower().replace(' ', '-') + ".log";
        m_process = new QProcess(this);
        m_process->setProgram(command.first());
        QStringList launchArguments = command.sliced(1);
        const QString executable = QFileInfo(command.first()).fileName();
        if (executable == "chromium" || executable == "chromium-browser") {
            for (qsizetype i = launchArguments.size(); i > 0; --i)
                if (launchArguments.at(i - 1).startsWith("--lang=")) launchArguments.removeAt(i - 1);
            launchArguments.prepend("--lang=" + QLocale().bcp47Name());
        }
        m_process->setArguments(launchArguments);
        if (!workingDirectory.isEmpty())
            m_process->setWorkingDirectory(workingDirectory);
        m_process->setProcessChannelMode(QProcess::MergedChannels);
        m_process->setStandardOutputFile(log, QIODevice::Append);
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.remove("QT_QPA_PLATFORM");
        if (environment.contains("WAYLAND_DISPLAY"))
            environment.insert("XDG_SESSION_TYPE", "wayland");
        m_process->setProcessEnvironment(environment);
        connect(m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, log, executable](int code, QProcess::ExitStatus exitStatus) {
            m_process->deleteLater();
            m_process = nullptr;
            showFullScreen();
            raise();
            activateWindow();
            if (m_selected < m_tiles.size()) m_tiles.at(m_selected)->setFocus();
            // foot forwards the shell's last exit code, including after a
            // normal window close. That is not a launcher error.
            const bool normalTerminalExit =
                executable == QStringLiteral("foot") && exitStatus == QProcess::NormalExit;
            if (code != 0 && !normalTerminalExit)
                warning(tr("Aplikacja zakończyła się z kodem %1.\nLog: %2").arg(code).arg(log));
        });
        connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart && m_process) {
                m_process->deleteLater();
                m_process = nullptr;
                warning(tr("Nie udało się uruchomić aplikacji."));
            }
        });
        m_process->start();
    }

    void power(const QString &action) {
        const bool reboot = action == "reboot";
        if (PirateUi::confirmPower(this, reboot,
                                  reboot ? tr("Restart systemu") : tr("Wyłączanie urządzenia"),
                                  reboot ? tr("Uruchomić ponownie Raspberry Pi?") : tr("Bezpiecznie wyłączyć urządzenie?")))
            QProcess::startDetached("systemctl", {action});
    }

    void warning(const QString &message) {
        QMessageBox::warning(this, tr("Pirate-Box — komunikat"), message);
    }

    void showHome() {
        const int selected = m_selected;
        m_stack->setCurrentIndex(0);
        if (selected >= 0 && selected < m_tiles.size()) m_tiles.at(selected)->setFocus();
    }

    void applyTheme(bool dark) {
        PirateUi::applyTheme(dark, screen() ? screen()->availableGeometry().size() : QSize());
    }

    QVector<App> m_apps;
    QVector<AppTile *> m_tiles;
    QVector<QPushButton *> m_powerButtons;
    QStackedLayout *m_stack = nullptr;
    SettingsPage *m_settings = nullptr;
    QLabel *m_telemetry = nullptr;
    QLabel *m_spotlight = nullptr;
    QLabel *m_description = nullptr;
    QScrollArea *m_homeScroll = nullptr;
    QGridLayout *m_grid = nullptr;
    int m_columns = 4;
    QProcess *m_process = nullptr;
    int m_selected = 0;
};

int main(int argc, char *argv[]) {
    const QString selectedLocale = pirateSystemLocale();
    pirateApplyEnvironment(selectedLocale);
    QApplication app(argc, argv);
    PirateUi::Navigation navigation(&app);
    PirateDnsWatchdog::startNotifications(&app);

    // PIRATE-BOX WATCHDOG
    const auto notifyWatchdog = [](const char *message) {
        const QByteArray endpoint = qgetenv("NOTIFY_SOCKET");

        sockaddr_un address{};

        if (endpoint.isEmpty() ||
            endpoint.size() >= sizeof(address.sun_path))
            return;

        address.sun_family = AF_UNIX;

        std::memcpy(address.sun_path,
                    endpoint.constData(),
                    endpoint.size());

        const bool abstract = endpoint.startsWith('@');

        if (abstract)
            address.sun_path[0] = '\0';

        const int fd = socket(
            AF_UNIX,
            SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK,
            0
        );

        if (fd < 0)
            return;

        const auto length = static_cast<socklen_t>(
            offsetof(sockaddr_un, sun_path)
            + endpoint.size()
            + (abstract ? 0 : 1)
        );

        sendto(fd, message, std::strlen(message), 0,
               reinterpret_cast<sockaddr *>(&address),
               length);

        close(fd);
    };

    QTimer watchdogTimer(&app);

    QObject::connect(
        &watchdogTimer, &QTimer::timeout,
        &app, [notifyWatchdog]() {
            notifyWatchdog("WATCHDOG=1");
        }
    );

    QTimer::singleShot(0, &app, [notifyWatchdog]() {
        notifyWatchdog("READY=1\nWATCHDOG=1");
    });

    watchdogTimer.start(5000);

    QLocale::setDefault(QLocale(selectedLocale.section('.', 0, 0).section('@', 0, 0)));
    QTranslator qtTranslator;
    if (qtTranslator.load(QLocale(), "qtbase", "_", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&qtTranslator);
    PirateTranslator pirateTranslator;
    if (QLocale().language() != QLocale::Polish)
        app.installTranslator(&pirateTranslator);
    PirateUi::EnglishTranslator englishTranslator;
    if (QLocale().language() != QLocale::Polish)
        app.installTranslator(&englishTranslator);
    app.setApplicationName("Pirate-Box");
    app.setDesktopFileName("pirate-box");
    Launcher launcher;
    launcher.showFullScreen();
    const int result = app.exec();
    if (result == 73) {
        const QByteArray exe = QFile::encodeName(QCoreApplication::applicationFilePath());
        // exec replaces the launcher, retains the Wayland connection environment,
        // and lets Qt initialise a fresh locale and all labels.
        ::execv(exe.constData(), argv);
        qWarning() << "Pirate-Box: restart failed";
        return 1;
    }
    return result;
}

#include "main.moc"
