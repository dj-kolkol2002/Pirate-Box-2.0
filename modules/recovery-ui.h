#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QMessageBox>
#include <QProcess>
#include <QCoreApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileInfo>
#include <QTimer>
#include <QVector>

namespace PirateRecovery {

inline bool active()
{
    return QCoreApplication::applicationFilePath()
        .endsWith("/pirate-box.recovery");
}

class RecoveryDialog : public QDialog
{
public:
    using QDialog::QDialog;
    bool busy = false;

    void reject() override
    {
        if (!busy)
            QDialog::reject();
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        if (busy)
            event->ignore();
        else
            QDialog::closeEvent(event);
    }
};

inline void open(
    QWidget *parent,
    const QString &appsPath)
{
    RecoveryDialog dialog(parent);

    dialog.setWindowTitle(
        "Pirate-Box - Recovery Mode");

    auto *layout = PirateUi::dialogLayout(dialog, "shield");

    auto *title = new QLabel("Recovery Mode");

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    layout->addWidget(new QLabel(
        PirateUi::text("Zarządzanie stabilną wersją Pirate-Box")));

    auto *mode = new QLabel(
        active()
        ? PirateUi::text("Aktualnie uruchomiona aplikacja: RECOVERY")
        : PirateUi::text("Aktualnie uruchomiona aplikacja: NORMALNA"));

    PirateUi::role(mode, "status");
    PirateUi::severity(mode, active() ? "warning" : "success");

    layout->addWidget(mode);

    auto *output = new QPlainTextEdit;
    output->setReadOnly(true);

    output->setAccessibleName(PirateUi::text("Szczegóły Recovery"));

    layout->addWidget(output, 1);

    auto *status = new QLabel(PirateUi::text("Gotowy."));
    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);
    PirateUi::role(status, "status");

    layout->addWidget(status);

    auto *save = new QPushButton(
        PirateUi::text("Zapisz aktualną wersję jako stabilną"));

    auto *source = new QPushButton(
        PirateUi::text("Wykonaj kopię kodu źródłowego"));

    auto *restore = new QPushButton(
        PirateUi::text("Przywróć konfigurację kafelków"));

    auto *logs = new QPushButton(
        PirateUi::text("Wyświetl logi Recovery"));

    auto *recovery = new QPushButton(
        PirateUi::text("Uruchom tryb awaryjny"));

    PirateUi::role(recovery, "danger");

    auto *normal = new QPushButton(
        PirateUi::text("Przywróć tryb normalny"));

    auto *restart = new QPushButton(
        PirateUi::text("Uruchom ponownie Pirate-Box"));

    auto *refresh = new QPushButton(
        PirateUi::text("Odśwież status"));

    auto *back = new QPushButton(PirateUi::text("Powrót"));

    layout->addWidget(save);
    layout->addWidget(source);
    layout->addWidget(restore);
    layout->addWidget(logs);
    layout->addWidget(recovery);
    layout->addWidget(normal);
    layout->addWidget(restart);

    auto *bottom = new QHBoxLayout;
    bottom->addWidget(refresh);
    bottom->addWidget(back);

    layout->addLayout(bottom);

    QVector<QPushButton *> buttons{
        save, source, restore, logs,
        recovery, normal, restart,
        refresh, back
    };

    QProcess process;
    QString currentAction;

    auto updateButtons = [&](bool busy) {

        dialog.busy = busy;

        for (auto *button : buttons)
            button->setEnabled(!busy);

        if (!busy) {

            const QString state =
                QDir::homePath() +
                "/.local/state/pirate-box/recovery/";

            save->setEnabled(
                !active() &&
                !QFileInfo::exists(
                    state + "recovery.enabled"));

            restore->setEnabled(
                QFileInfo::exists(
                    state + "apps.stable.json"));
        }
    };

    auto launch = [&](const QString &action) {

        if (process.state() != QProcess::NotRunning)
            return;

        currentAction = action;

        updateButtons(true);

        status->setText(
            PirateUi::text("Trwa wykonywanie operacji..."));

        process.start(
            "/usr/bin/python3",
            {
                QDir::homePath() +
                "/.local/bin/pirate-recovery-manager",
                action,
                appsPath
            });
    };

    auto confirm = [&](const QString &message) {

        return PirateUi::question(
            &dialog,
            "Recovery Mode",
            message,
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        ) == QMessageBox::Yes;
    };

    QObject::connect(
        save, &QPushButton::clicked,
        &dialog, [&]() {

        if (confirm(
            PirateUi::text("Czy obecna wersja aplikacji działa poprawnie?\n"
            "Zastąpić stabilną wersję i zapisać "
            "aktualną konfigurację?"))) {

            launch("save");
        }
    });

    QObject::connect(
        source, &QPushButton::clicked,
        &dialog, [&]() {
            launch("source");
        });

    QObject::connect(
        restore, &QPushButton::clicked,
        &dialog, [&]() {

        if (confirm(
            PirateUi::text("Przywrócić zapisaną konfigurację kafelków?\n"
            "Bieżąca konfiguracja zostanie zachowana "
            "w osobnej kopii."))) {

            launch("restore");
        }
    });

    QObject::connect(
        logs, &QPushButton::clicked,
        &dialog, [&]() {
            launch("logs");
        });

    QObject::connect(
        recovery, &QPushButton::clicked,
        &dialog, [&]() {

        if (confirm(
            PirateUi::text("Uruchomić stabilną wersję Pirate-Box?\n"
            "Interfejs zostanie ponownie uruchomiony."))) {

            launch("recovery");
        }
    });

    QObject::connect(
        normal, &QPushButton::clicked,
        &dialog, [&]() {

        if (confirm(
            PirateUi::text("Powrócić do aktualnej wersji aplikacji?"))) {

            launch("normal");
        }
    });

    QObject::connect(
        restart, &QPushButton::clicked,
        &dialog, [&]() {

        if (confirm(PirateUi::text("Uruchomić ponownie Pirate-Box?")))
            launch("restart");
    });

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, [&]() {
            launch("status");
        });

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::reject);

    QObject::connect(
        &process, &QProcess::finished,
        &dialog,
        [&](int code, QProcess::ExitStatus exitStatus) {

        QString result = QString::fromUtf8(
            process.readAllStandardOutput());

        QString errors = QString::fromUtf8(
            process.readAllStandardError());

        bool ok = code == 0 &&
            exitStatus == QProcess::NormalExit;

        output->setPlainText(
            result + (errors.isEmpty()
                ? QString() : "\n" + errors));

        status->setText(ok
            ? PirateUi::text("Operacja zakończona poprawnie.")
            : PirateUi::text("Błąd operacji. Sprawdź szczegóły."));

        if (ok && currentAction == "restore")
            status->setText(
                PirateUi::text("Przywrócono konfigurację. "
                "Uruchom ponownie Pirate-Box."));

        PirateUi::severity(status, ok ? "success" : "error");

        updateButtons(false);
    });

    QObject::connect(
        &process, &QProcess::errorOccurred,
        &dialog,
        [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {

            status->setText(
                PirateUi::text("Nie można uruchomić modułu Recovery."));

            updateButtons(false);
        }
    });

    updateButtons(false);

    QTimer::singleShot(
        0, &dialog, [&]() {
            launch("status");
        });

    refresh->setFocus();

    dialog.exec();
}

}
