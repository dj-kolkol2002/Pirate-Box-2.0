#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QTabWidget>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QInputDialog>
#include <QMessageBox>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <QDir>

namespace PirateNetwork {

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Menedżer sieci"));

    auto *layout = PirateUi::dialogLayout(dialog, "globe");

    auto *title = new QLabel(PirateUi::text("Menedżer sieci"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    auto *tabs = new QTabWidget;
    layout->addWidget(tabs, 1);

    // ZAKŁADKA STATUS

    auto *statusPage = new QWidget;
    auto *statusLayout = new QVBoxLayout(statusPage);

    auto *details = new QPlainTextEdit;
    details->setReadOnly(true);

    details->setAccessibleName(PirateUi::text("Szczegóły połączenia sieciowego"));

    statusLayout->addWidget(details);

    auto *refresh = new QPushButton(
        PirateUi::text("Odśwież informacje o sieci"));

    auto *test = new QPushButton(
        PirateUi::text("Test internetu i DNS"));

    statusLayout->addWidget(refresh);
    statusLayout->addWidget(test);

    tabs->addTab(statusPage, PirateUi::text("Status sieci"));

    // ZAKŁADKA WIFI

    auto *wifiPage = new QWidget;
    auto *wifiLayout = new QVBoxLayout(wifiPage);

    wifiLayout->addWidget(
        new QLabel(PirateUi::text("Dostępne sieci Wi-Fi:")));

    auto *networks = new QComboBox;
    wifiLayout->addWidget(networks);

    auto *scan = new QPushButton(PirateUi::text("Skanuj sieci"));
    auto *connectWifi = new QPushButton(PirateUi::text("Połącz z Wi-Fi"));

    wifiLayout->addWidget(scan);
    wifiLayout->addWidget(connectWifi);

    wifiLayout->addStretch();

    wifiLayout->addWidget(
        new QLabel(PirateUi::text("Obsługa WPA2/WPA3 Personal")));

    tabs->addTab(wifiPage, "Wi-Fi");

    // ZAKŁADKA IP I DNS

    auto *ipPage = new QWidget;
    auto *ipLayout = new QVBoxLayout(ipPage);

    auto *iface = new QComboBox;
    iface->addItems({"wlan0", "eth0"});

    auto *profiles = new QComboBox;

    auto *activate = new QPushButton(
        PirateUi::text("Aktywuj zapisany profil"));

    auto *mode = new QComboBox;

    mode->addItem(PirateUi::text("Automatycznie (DHCP)"), "auto");
    mode->addItem(PirateUi::text("Statyczny adres IPv4"), "manual");

    auto *address = new QLineEdit;

    address->setPlaceholderText(
        PirateUi::text("np. 192.0.2.150/24"));

    auto *gateway = new QLineEdit;

    gateway->setPlaceholderText(
        PirateUi::text("np. 192.0.2.1"));

    auto *dns = new QLineEdit;

    dns->setPlaceholderText(
        PirateUi::text("np. 1.1.1.1, 8.8.8.8"));

    auto *form = new QFormLayout;

    form->addRow(PirateUi::text("Interfejs:"), iface);
    form->addRow(PirateUi::text("Zapisane profile:"), profiles);
    form->addRow("", activate);
    form->addRow(PirateUi::text("Adresacja:"), mode);
    form->addRow("Adres IPv4 / CIDR:", address);
    form->addRow(PirateUi::text("Brama IPv4:"), gateway);
    form->addRow(PirateUi::text("Serwery DNS:"), dns);

    ipLayout->addLayout(form);

    auto *apply = new QPushButton(
        PirateUi::text("Zastosuj konfigurację IP i DNS"));

    ipLayout->addWidget(apply);

    auto *note = new QLabel(
        PirateUi::text("Puste pole DNS oznacza ustawienia automatyczne.\n"
        "Zmiany IP tworzą osobny profil połączenia."));

    note->setWordWrap(true);
    ipLayout->addWidget(note);

    ipLayout->addStretch();

    tabs->addTab(ipPage, "IP / DNS / Profile");

    // OBSŁUGA PROCESÓW

    auto *message = new QLabel(PirateUi::text("Gotowy."));
    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    PirateUi::role(message, "status");

    layout->addWidget(message);

    auto *back = new QPushButton(PirateUi::text("Powrót"));
    layout->addWidget(back);

    QProcess process;
    QString currentAction;

    auto setBusy = [&](bool busy) {

        tabs->setEnabled(!busy);
        back->setEnabled(!busy);
    };

    auto launch = [&](const QJsonObject &request) {

        if (process.state() != QProcess::NotRunning)
            return;

        currentAction =
            request.value("action").toString();

        setBusy(true);

        message->setText(
            PirateUi::text("Trwa wykonywanie operacji..."));

        process.start(
            "/usr/bin/python3",
            {QDir::homePath() +
             "/.local/bin/pirate-network.py"});

        process.write(
            QJsonDocument(request).toJson(
                QJsonDocument::Compact));

        process.closeWriteChannel();
    };

    QObject::connect(
        &process, &QProcess::finished,
        &dialog,
        [&](int code, QProcess::ExitStatus exitStatus) {

        const QString completed = currentAction;

        auto result = QJsonDocument::fromJson(
            process.readAllStandardOutput()
        ).object();

        QString errors = QString::fromUtf8(
            process.readAllStandardError());

        setBusy(false);

        if (code != 0 ||
            exitStatus != QProcess::NormalExit ||
            result.contains("error") ||
            result.isEmpty()) {

            message->setText(
                PirateUi::text("Błąd: ") +
                result.value("error")
                    .toString(errors.left(500)));

            return;
        }

        if (completed == "status") {

            details->setPlainText(
                result.value("text").toString());

            profiles->clear();

            for (const auto &value :
                 result.value("profiles").toArray()) {

                auto item = value.toObject();

                profiles->addItem(
                    item.value("name").toString(),
                    item.value("uuid").toString());
            }

            message->setText(
                PirateUi::text("Informacje o sieci odświeżone."));
        }

        else if (completed == "scan") {

            networks->clear();

            for (const auto &value :
                 result.value("networks").toArray()) {

                auto item = value.toObject();

                QString label =
                    item.value("ssid").toString()
                    + " | "
                    + QString::number(
                        item.value("signal").toInt())
                    + "% | "
                    + item.value("security").toString();

                if (item.value("active").toBool())
                    label += PirateUi::text(" (połączono)");

                networks->addItem(
                    label, item.toVariantMap());
            }

            message->setText(
                QString(PirateUi::text("Wykryto sieci: %1"))
                    .arg(networks->count()));
        }

        else if (completed == "test") {

            QMessageBox::information(
                &dialog,
                PirateUi::text("Test połączenia"),
                result.value("text").toString());

            message->setText(
                PirateUi::text("Test połączenia zakończony."));
        }

        else if (result.contains("checkpoint")) {

            QString guard =
                result.value("checkpoint").toString();

            PirateUi::Confirmation confirm(&dialog);

            confirm.setWindowTitle(
                PirateUi::text("Potwierdzenie konfiguracji"));

            confirm.setText(
                PirateUi::text("Czy nowe połączenie działa poprawnie?\n"
                "Potwierdź w ciągu 25 sekund.\n"
                "W przeciwnym razie poprzednie ustawienia "
                "zostaną przywrócone."));

            confirm.setStandardButtons(
                QMessageBox::Yes | QMessageBox::No);

            confirm.setDefaultButton(
                QMessageBox::No);

            QTimer::singleShot(
                25000, &confirm, [&confirm]() {
                    confirm.reject();
                });

            bool keep =
                confirm.exec() == QMessageBox::Yes;

            launch({
                {"action", keep ? "confirm" : "rollback"},
                {"checkpoint", guard}
            });
        }

        else {

            message->setText(
                result.value("message").toString());

            launch({{"action", "status"}});
        }
    });

    QObject::connect(
        &process, &QProcess::errorOccurred,
        &dialog, [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {

            setBusy(false);

            message->setText(
                PirateUi::text("Nie można uruchomić modułu sieci."));
        }
    });

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, [&]() {
            launch({{"action", "status"}});
        });

    QObject::connect(
        scan, &QPushButton::clicked,
        &dialog, [&]() {
            launch({{"action", "scan"}});
        });

    QObject::connect(
        test, &QPushButton::clicked,
        &dialog, [&]() {
            launch({{"action", "test"}});
        });

    auto warnChange = [&]() {

        return PirateUi::question(
            &dialog,
            PirateUi::text("Zmiana konfiguracji sieci"),
            PirateUi::text("Połączenie VNC lub SSH może zostać przerwane.\n"
            "Operację najlepiej wykonać lokalnie na TV.\n"
            "Czy kontynuować?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        ) == QMessageBox::Yes;
    };

    QObject::connect(
        connectWifi, &QPushButton::clicked,
        &dialog, [&]() {

        if (networks->currentIndex() < 0)
            return;

        auto item = QJsonObject::fromVariantMap(
            networks->currentData().toMap());

        if (item.value("active").toBool()) {
            message->setText(
                PirateUi::text("Ta sieć jest już aktywna."));
            return;
        }

        QString security =
            item.value("security").toString();

        QString password;

        if (!security.isEmpty() && security != "--") {

            bool ok = false;

            password = QInputDialog::getText(
                &dialog,
                PirateUi::text("Hasło Wi-Fi"),
                PirateUi::text("Wprowadź hasło:"),
                QLineEdit::Password,
                "", &ok);

            if (!ok)
                return;
        }

        if (!warnChange())
            return;

        launch({
            {"action", "wifi"},
            {"ssid", item.value("ssid")},
            {"security", security},
            {"password", password}
        });

        password.clear();
    });

    QObject::connect(
        activate, &QPushButton::clicked,
        &dialog, [&]() {

        if (profiles->currentIndex() < 0)
            return;

        if (!warnChange())
            return;

        launch({
            {"action", "profile"},
            {"uuid", profiles->currentData().toString()},
            {"iface", iface->currentText()}
        });
    });

    auto updateMode = [&]() {

        bool manual =
            mode->currentData().toString() == "manual";

        address->setEnabled(manual);
        gateway->setEnabled(manual);
    };

    QObject::connect(
        mode, &QComboBox::currentIndexChanged,
        &dialog, updateMode);

    QObject::connect(
        apply, &QPushButton::clicked,
        &dialog, [&]() {

        if (!warnChange())
            return;

        launch({
            {"action", "ip"},
            {"iface", iface->currentText()},
            {"mode", mode->currentData().toString()},
            {"address", address->text().trimmed()},
            {"gateway", gateway->text().trimmed()},
            {"dns", dns->text().trimmed()}
        });
    });

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    updateMode();

    launch({{"action", "status"}});

    dialog.exec();

    QObject::disconnect(
        &process, nullptr, &dialog, nullptr);

    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(1000);
    }
}

}
