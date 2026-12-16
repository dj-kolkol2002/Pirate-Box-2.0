#include "dns-watchdog-ui.h"
#pragma once

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QCheckBox>
#include <QPushButton>
#include <QProcess>
#include <QTimer>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QDir>
#include <QSaveFile>
#include <csignal>

static QString pirateWatchdogCommand(
    const QString &program,
    const QStringList &args,
    bool *ok = nullptr)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, args);

    if (!process.waitForStarted(1000) ||
        !process.waitForFinished(3000)) {
        process.kill();
        process.waitForFinished(1000);
        if (ok) *ok = false;
        return PirateUi::text("Blad wykonania polecenia.");
    }

    if (ok)
        *ok = process.exitStatus() == QProcess::NormalExit
              && process.exitCode() == 0;

    return QString::fromLocal8Bit(process.readAll());
}

static void pirateOpenWatchdog(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Pirate-Box - Watchdog");
    auto *layout = PirateUi::dialogLayout(dialog, "shield");

    auto *title = new QLabel("Watchdog", &dialog);
    PirateUi::role(title, "heading");
    layout->addWidget(title);

    auto *toggle = new QCheckBox(
        PirateUi::text("Włącz automatyczne odzyskiwanie"), &dialog);
    layout->addWidget(toggle);

    auto *status = new QLabel(&dialog);
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    PirateUi::role(status, "status");
    layout->addWidget(status);

    auto *dnsStatus = new QLabel(&dialog);
    dnsStatus->setWordWrap(true);
    dnsStatus->setTextFormat(Qt::PlainText);

    layout->addWidget(dnsStatus);

    auto *dnsTimer = new QTimer(&dialog);

    QObject::connect(
        dnsTimer, &QTimer::timeout,
        &dialog, [dnsStatus]() {
            PirateDnsWatchdog::updateLabel(dnsStatus);
        });

    dnsTimer->start(5000);
    PirateDnsWatchdog::updateLabel(dnsStatus);


    layout->addStretch();

    auto *refreshButton = new QPushButton(
        PirateUi::text("Odśwież status"), &dialog);
    auto *logsButton = new QPushButton(
        PirateUi::text("Wyświetl logi"), &dialog);
    auto *testButton = new QPushButton(
        PirateUi::text("Test Watchdoga"), &dialog);
    auto *closeButton = new QPushButton(
        PirateUi::text("Powrót"), &dialog);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(refreshButton);
    buttons->addWidget(logsButton);
    layout->addLayout(buttons);

    auto *bottom = new QHBoxLayout;
    bottom->addWidget(testButton);
    bottom->addWidget(closeButton);
    layout->addLayout(bottom);

    PirateUi::role(testButton, "danger");

    auto refresh = [&]() {
        bool ok = false;

        QString result = pirateWatchdogCommand(
            "systemctl",
            {"--user", "show", "pirate-box.service",
             "-p", "ActiveState",
             "-p", "WatchdogUSec",
             "-p", "NRestarts",
             "-p", "Restart",
             "-p", "WatchdogTimestamp"},
            &ok);

        auto property = [&](const QString &key) {
            for (const QString &line : result.split('\n')) {
                if (line.startsWith(key + "="))
                    return line.mid(key.size() + 1);
            }
            return QString();
        };

        const QString active = property("ActiveState");
        const QString timeout = property("WatchdogUSec");
        const QString restarts = property("NRestarts");
        const QString heartbeat = property("WatchdogTimestamp");

        bool enabled = ok &&
            !timeout.isEmpty() &&
            timeout != "0" &&
            timeout != "0s" &&
            timeout != "0us" &&
            timeout != "infinity";

        toggle->setChecked(enabled);
        toggle->setEnabled(ok && active == "active");
        testButton->setEnabled(
            enabled && active == "active");

        status->setText(
            QString(PirateUi::text("Status usługi: %1\n"
                    "Watchdog: %2\n"
                    "Limit braku odpowiedzi: %3\n"
                    "Automatyczne restarty: %4\n"
                    "Ostatni heartbeat: %5"))
            .arg(active == "active" ? PirateUi::text("Aktywny") : active)
            .arg(enabled ? PirateUi::text("Włączony") : PirateUi::text("Wyłączony"))
            .arg(timeout)
            .arg(restarts)
            .arg(heartbeat));

        PirateUi::severity(status, enabled && active == "active" ? "success" : "warning");
    };

    QObject::connect(
        refreshButton, &QPushButton::clicked,
        &dialog, refresh);

    QObject::connect(
        closeButton, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    QObject::connect(
        toggle, &QCheckBox::clicked,
        &dialog, [&](bool enabled) {

        if (PirateUi::question(
            &dialog,
            "Watchdog",
            PirateUi::text("Zmiana wymaga ponownego uruchomienia Pirate-Box. Kontynuowac?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No) != QMessageBox::Yes) {
            refresh();
            return;
        }

        QString dir = QDir::homePath() +
            "/.config/systemd/user/pirate-box.service.d";

        if (!QDir().mkpath(dir)) {
            QMessageBox::warning(
                &dialog, "Watchdog", PirateUi::text("Blad katalogu."));
            refresh();
            return;
        }

        QSaveFile file(dir + "/90-watchdog-ui.conf");

        QByteArray config = enabled
            ? "[Service]\nWatchdogSec=30s\nRestart=always\n"
            : "[Service]\nWatchdogSec=0\nRestart=no\n";

        if (!file.open(QIODevice::WriteOnly) ||
            file.write(config) != config.size() ||
            !file.commit()) {
            QMessageBox::warning(
                &dialog, "Watchdog", PirateUi::text("Blad zapisu konfiguracji."));
            refresh();
            return;
        }

        bool ok = false;

        QString result = pirateWatchdogCommand(
            "systemctl",
            {"--user", "daemon-reload"},
            &ok);

        if (!ok) {
            QMessageBox::warning(
                &dialog, "Watchdog", result);
            refresh();
            return;
        }

        if (!QProcess::startDetached(
            "systemctl",
            {"--user", "--no-block", "restart",
             "pirate-box.service"})) {
            QMessageBox::warning(
                &dialog, "Watchdog",
                PirateUi::text("Nie udalo sie uruchomic restartu."));
        }
    });

    QObject::connect(
        logsButton, &QPushButton::clicked,
        &dialog, [&]() {

        QDialog logs(&dialog);
        logs.setWindowTitle(PirateUi::text("Logi Watchdoga"));
        auto *logLayout = PirateUi::dialogLayout(logs, "shield");
        auto *output = new QPlainTextEdit(&logs);
        output->setReadOnly(true);

        QString result = pirateWatchdogCommand(
            "journalctl",
            {"--user", "-u", "pirate-box.service",
             "-n", "50", "--no-pager"});

        result += "\n\n=== STATUS SYSTEMD ===\n";

        result += pirateWatchdogCommand(
            "systemctl",
            {"--user", "status",
             "pirate-box.service", "--no-pager"});

        output->setPlainText(result);
        logLayout->addWidget(output);

        auto *back = new QPushButton(PirateUi::text("Powrót"), &logs);
        logLayout->addWidget(back);

        QObject::connect(
            back, &QPushButton::clicked,
            &logs, &QDialog::accept);

        logs.exec();
    });

    QObject::connect(
        testButton, &QPushButton::clicked,
        &dialog, [&]() {

        if (PirateUi::question(
            &dialog,
            PirateUi::text("Test Watchdoga"),
            PirateUi::text("Pirate-Box zostanie celowo zawieszony. "
            "Watchdog powinien go automatycznie uruchomic "
            "po okolo 30-35 sekundach. Kontynuowac?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No) == QMessageBox::Yes) {

            ::raise(SIGSTOP);
        }
    });

    refresh();
    closeButton->setFocus();
    dialog.exec();
}
