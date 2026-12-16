#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QGroupBox>
#include <QProcess>
#include <QTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QLocale>

namespace PirateAdguardBackup {

inline QString formatSize(double bytes)
{
    if (bytes >= 1073741824.0)
        return QString("%1 GiB")
            .arg(bytes / 1073741824.0, 0, 'f', 2);

    if (bytes >= 1048576.0)
        return QString("%1 MiB")
            .arg(bytes / 1048576.0, 0, 'f', 2);

    if (bytes >= 1024.0)
        return QString("%1 KiB")
            .arg(bytes / 1024.0, 0, 'f', 1);

    return QString("%1 B").arg(bytes, 0, 'f', 0);
}

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Backup AdGuard"));

    auto *layout = PirateUi::dialogLayout(dialog, "disk");

    auto *title = new QLabel(
        PirateUi::text("Kopia zapasowa AdGuard Home"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    layout->addWidget(new QLabel(
        PirateUi::text("Zarządzanie kopią zapasową konfiguracji")));

    auto *group = new QGroupBox(
        PirateUi::text("Informacje o kopii zapasowej"));

    auto *groupLayout = new QVBoxLayout(group);

    auto *backupInfo = new QLabel;

    backupInfo->setTextFormat(Qt::PlainText);
    backupInfo->setWordWrap(true);

    groupLayout->addWidget(backupInfo);

    auto *timerInfo = new QLabel(
        PirateUi::text("Sprawdzanie harmonogramu..."));

    timerInfo->setTextFormat(Qt::PlainText);
    timerInfo->setWordWrap(true);

    PirateUi::role(timerInfo, "muted");

    groupLayout->addWidget(timerInfo);
    layout->addWidget(group);

    auto *location = new QLabel(
        PirateUi::text("Lokalizacja archiwum:\n"
        "/var/backups/pirate-box/adguard/"
        "adguard-home.tar.gz"));

    location->setWordWrap(true);
    location->setTextFormat(Qt::PlainText);

    layout->addWidget(location);

    auto *status = new QLabel(PirateUi::text("Gotowy."));

    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    PirateUi::role(status, "status");

    layout->addWidget(status);
    layout->addStretch();

    auto *backup = new QPushButton(
        PirateUi::text("Wykonaj kopię zapasową teraz"));

    layout->addWidget(backup);

    auto *refresh = new QPushButton(
        PirateUi::text("Odśwież status"));

    auto *back = new QPushButton(PirateUi::text("Powrót"));

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(refresh);
    buttons->addWidget(back);

    layout->addLayout(buttons);

    QProcess backupProcess;
    QProcess timerProcess;

    auto readStatus = [&]() {

        QFile file(
            "/var/lib/pirate-adguard-backup-status/"
            "status.json");

        if (!file.open(QIODevice::ReadOnly)) {

            backupInfo->setText(
                PirateUi::text("Brak danych o kopii zapasowej."));

            PirateUi::severity(backupInfo, "warning");

            return;
        }

        auto data = QJsonDocument::fromJson(
            file.readAll()).object();

        if (data.isEmpty()) {

            backupInfo->setText(
                PirateUi::text("Nieprawidłowe dane statusu."));

            PirateUi::severity(backupInfo, "error");

            return;
        }

        bool exists = data.value("exists").toBool();

        QString result =
            data.value("result").toString();

        bool success =
            exists && result == "success";

        QString state;

        if (success)
            state = PirateUi::text("Kopia zapasowa poprawna");
        else if (exists)
            state = PirateUi::text("Kopia istnieje, ostatni wynik: ")
                + result;
        else
            state = PirateUi::text("Brak archiwum");

        backupInfo->setText(
            QString(PirateUi::text("Status: %1\n\n"
                    "Ostatnia kopia: %2\n"
                    "Rozmiar archiwum: %3\n"
                    "Ostatnia próba: %4\n"
                    "Format: TAR.GZ\n"
                    "Nadpisywanie: włączone"))
            .arg(state)
            .arg(data.value("last_backup").toString())
            .arg(formatSize(
                data.value("size").toDouble()))
            .arg(data.value("last_attempt").toString()));

        PirateUi::severity(backupInfo, success ? "success" : "warning");
    };

    auto refreshStatus = [&]() {

        readStatus();

        if (timerProcess.state() != QProcess::NotRunning)
            return;

        timerProcess.start(
            "/usr/bin/systemctl",
            {"--system", "show",
             "pirate-adguard-backup.timer",
             "-p", "ActiveState",
             "-p", "NextElapseUSecRealtime"});
    };

    QObject::connect(
        &timerProcess, &QProcess::finished,
        &dialog,
        [&](int code, QProcess::ExitStatus exitStatus) {

        QString result = QString::fromUtf8(
            timerProcess.readAllStandardOutput());

        if (code != 0 ||
            exitStatus != QProcess::NormalExit) {

            timerInfo->setText(
                PirateUi::text("Nie można odczytać harmonogramu."));
            return;
        }

        QString active;
        QString next;

        for (const QString &line : result.split('\n')) {

            if (line.startsWith("ActiveState="))
                active = line.section('=', 1);

            if (line.startsWith("NextElapseUSecRealtime="))
                next = line.section('=', 1);
        }

        timerInfo->setText(
            QString(PirateUi::text("Automatyczny backup: %1\n"
                    "Harmonogram: codziennie o 04:00\n"
                    "Następna kopia: %2"))
            .arg(active == "active"
                ? PirateUi::text("Aktywny") : PirateUi::text("Nieaktywny"))
            .arg(active == "active" && !next.isEmpty()
                ? next : "--"));
    });

    QObject::connect(
        &timerProcess, &QProcess::errorOccurred,
        &dialog,
        [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart)
            timerInfo->setText(
                PirateUi::text("Błąd odczytu harmonogramu."));
    });

    QObject::connect(
        backup, &QPushButton::clicked,
        &dialog, [&]() {

        if (backupProcess.state() != QProcess::NotRunning)
            return;

        if (PirateUi::question(
            &dialog,
            PirateUi::text("Backup AdGuard"),
            PirateUi::text("Wykonać nową kopię zapasową?\n"
            "Poprzednia kopia zostanie zastąpiona "
            "po poprawnej weryfikacji nowej."),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No) != QMessageBox::Yes)
            return;

        backup->setEnabled(false);

        status->setText(
            PirateUi::text("Trwa wykonywanie kopii zapasowej..."));

        PirateUi::severity(status, "warning");

        backupProcess.start(
            "/usr/bin/sudo",
            {"-n",
             "/usr/bin/systemctl",
             "--system",
             "start",
             "pirate-adguard-backup.service"});
    });

    QObject::connect(
        &backupProcess, &QProcess::finished,
        &dialog,
        [&](int code, QProcess::ExitStatus exitStatus) {

        bool ok = code == 0 &&
            exitStatus == QProcess::NormalExit;

        status->setText(ok
            ? PirateUi::text("Usługa backupu zakończyła pracę poprawnie.")
            : PirateUi::text("Błąd backupu: ") +
              QString::fromUtf8(
                  backupProcess.readAllStandardError())
                  .left(500));

        PirateUi::severity(status, ok ? "success" : "error");

        backup->setEnabled(true);

        refreshStatus();
    });

    QObject::connect(
        &backupProcess, &QProcess::errorOccurred,
        &dialog,
        [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {

            backup->setEnabled(true);

            status->setText(
                PirateUi::text("Nie można uruchomić usługi backupu."));
        }
    });

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, refreshStatus);

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    QTimer timer(&dialog);

    QObject::connect(
        &timer, &QTimer::timeout,
        &dialog, refreshStatus);

    timer.start(5000);

    refreshStatus();
    backup->setFocus();

    dialog.exec();

    timer.stop();

    for (QProcess *process :
         {&backupProcess, &timerProcess}) {

        QObject::disconnect(
            process, nullptr, &dialog, nullptr);

        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished(500);
        }
    }
}

}
