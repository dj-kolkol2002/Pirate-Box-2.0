#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QProcess>
#include <QTextCursor>
#include <QFileDialog>
#include <QSaveFile>
#include <QDateTime>
#include <QMessageBox>
#include <QDir>
#include <QByteArray>

namespace PirateDiagnostics {

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Centrum diagnostyczne"));

    auto *layout = PirateUi::dialogLayout(dialog, "terminal");

    auto *title = new QLabel(
        PirateUi::text("Centrum diagnostyczne"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    auto *subtitle = new QLabel(
        PirateUi::text("Diagnostyka systemu i usług Pirate-Box"));

    layout->addWidget(subtitle);

    auto *status = new QLabel(
        PirateUi::text("Gotowy do przeprowadzenia diagnostyki."));

    PirateUi::role(status, "status");

    layout->addWidget(status);

    auto *progress = new QProgressBar;
    progress->setRange(0, 100);
    progress->setValue(0);
    progress->setTextVisible(false);

    progress->setAccessibleName(PirateUi::text("Postęp diagnostyki"));

    layout->addWidget(progress);

    auto *output = new QPlainTextEdit;
    output->setReadOnly(true);

    output->setAccessibleName(PirateUi::text("Raport diagnostyczny"));

    output->setPlainText(
        PirateUi::text("Naciśnij przycisk, aby rozpocząć diagnostykę."));

    layout->addWidget(output, 1);

    auto *runButton = new QPushButton(
        PirateUi::text("Przeprowadź pełną diagnostykę"));

    auto *saveButton = new QPushButton(
        PirateUi::text("Eksport raportu TXT"));

    auto *backButton = new QPushButton(
        PirateUi::text("Powrót"));

    saveButton->setEnabled(false);

    layout->addWidget(runButton);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(saveButton);
    buttons->addWidget(backButton);

    layout->addLayout(buttons);

    auto *process = new QProcess(&dialog);

    process->setProcessChannelMode(
        QProcess::MergedChannels);

    QByteArray report;

    auto updateOutput = [&]() {
        report += process->readAllStandardOutput();

        output->setPlainText(
            QString::fromUtf8(report));

        output->moveCursor(QTextCursor::End);
    };

    QObject::connect(
        process, &QProcess::readyReadStandardOutput,
        &dialog, updateOutput);

    QObject::connect(
        runButton, &QPushButton::clicked,
        &dialog, [&]() {

        if (process->state() != QProcess::NotRunning)
            return;

        report.clear();
        output->clear();

        status->setText(
            PirateUi::text("Trwa wykonywanie testów diagnostycznych..."));

        PirateUi::severity(status, "warning");

        progress->setRange(0, 0);

        runButton->setEnabled(false);
        saveButton->setEnabled(false);

        process->start(
            "/bin/bash",
            {QDir::homePath() +
             "/.local/bin/pirate-diagnostics"});
    });

    QObject::connect(
        process, &QProcess::finished,
        &dialog,
        [&](int exitCode, QProcess::ExitStatus exitStatus) {

        updateOutput();

        const bool ok =
            exitStatus == QProcess::NormalExit &&
            exitCode == 0;

        progress->setRange(0, 100);
        progress->setValue(ok ? 100 : 0);

        status->setText(ok
            ? PirateUi::text("Diagnostyka zakończona. Sprawdź raport.")
            : PirateUi::text("Diagnostyka została przerwana."));

        PirateUi::severity(status, ok ? "success" : "error");

        runButton->setEnabled(true);
        saveButton->setEnabled(!report.isEmpty());
    });

    QObject::connect(
        process, &QProcess::errorOccurred,
        &dialog, [&](QProcess::ProcessError error) {

        if (error != QProcess::FailedToStart)
            return;

        status->setText(
            PirateUi::text("Błąd uruchamiania diagnostyki."));

        output->setPlainText(
            process->errorString());

        progress->setRange(0, 100);
        progress->setValue(0);
        runButton->setEnabled(true);
    });

    QObject::connect(
        saveButton, &QPushButton::clicked,
        &dialog, [&]() {

        const QString filename =
            QDir::homePath() +
            "/pirate-diagnostics-" +
            QDateTime::currentDateTime()
                .toString("yyyy-MM-dd_HH-mm-ss") +
            ".txt";

        const QString path =
            QFileDialog::getSaveFileName(
                &dialog,
                PirateUi::text("Zapisz raport diagnostyczny"),
                filename,
                PirateUi::text("Raport tekstowy (*.txt)"));

        if (path.isEmpty())
            return;

        QSaveFile file(path);

        if (!file.open(QIODevice::WriteOnly) ||
            file.write(report) != report.size() ||
            !file.commit()) {

            QMessageBox::warning(
                &dialog, PirateUi::text("Błąd"),
                PirateUi::text("Nie udało się zapisać raportu."));

            return;
        }

        QMessageBox::information(
            &dialog,
            PirateUi::text("Raport diagnostyczny"),
            PirateUi::text("Raport został zapisany:\n") + path);
    });

    QObject::connect(
        backButton, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    runButton->setFocus();

    dialog.exec();

    QObject::disconnect(
        process, nullptr, &dialog, nullptr);

    if (process->state() != QProcess::NotRunning) {
        process->kill();
        process->waitForFinished(1000);
    }
}

}
