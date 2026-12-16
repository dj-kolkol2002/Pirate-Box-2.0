#include <QShortcut>
#include <QKeySequence>
#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QProcess>
#include <QProgressBar>
#include <QRegularExpression>
#include <QSettings>
#include <QDateTime>
#include <QPlainTextEdit>
#include <QTimer>

namespace PirateSpeedtest {

inline QLabel *metric(
    QGridLayout *grid, int row, int col,
    const QString &name, const QString &color)
{
    auto *group = new QGroupBox(name);
    auto *layout = new QVBoxLayout(group);
    auto *value = new QLabel("--");

    value->setAlignment(Qt::AlignCenter);
    value->setMinimumHeight(PirateUi::px(80));
    PirateUi::role(value, "largeMetric");
    Q_UNUSED(color);

    layout->addWidget(value);
    grid->addWidget(group, row, col);

    return value;
}

inline void open(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Pirate-Box - Speedtest");
    dialog.setWindowFlags(
        Qt::Dialog | Qt::FramelessWindowHint);
    dialog.setWindowState(Qt::WindowFullScreen);

    auto *layout = PirateUi::dialogLayout(dialog, "speedtest");

    auto *title = new QLabel("Speedtest");
    PirateUi::role(title, "heading");
    layout->addWidget(title);

    layout->addWidget(new QLabel(
        PirateUi::text("Test prędkości połączenia internetowego")));

    auto *grid = new QGridLayout;
    grid->setSpacing(12);

    auto *download = metric(
        grid, 0, 0, PirateUi::text("Pobieranie"), "#2dd4bf");

    auto *upload = metric(
        grid, 0, 1, PirateUi::text("Wysyłanie"), "#a78bfa");

    auto *ping = metric(
        grid, 1, 0, "Ping", "#60a5fa");

    auto *jitter = metric(
        grid, 1, 1, "Jitter", "#fbbf24");

    layout->addLayout(grid, 1);

    auto *progress = new QProgressBar;
    progress->setRange(0, 100);
    progress->setValue(0);
    progress->setTextVisible(false);
    layout->addWidget(progress);

    auto *status = new QLabel(
        PirateUi::text("Gotowy do rozpoczęcia testu."));

    status->setWordWrap(true);
    PirateUi::role(status, "status");
    layout->addWidget(status);

    auto *start = new QPushButton(
        PirateUi::text("Rozpocznij test"));
    PirateUi::role(start, "primary");

    auto *history = new QPushButton(
        PirateUi::text("Historia pomiarów"));

    auto *back = new QPushButton(PirateUi::text("Powrót"));

    layout->addWidget(start);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(history);
    buttons->addWidget(back);
    layout->addLayout(buttons);

    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    QTimer timeout;
    timeout.setSingleShot(true);

    QSettings settings(
        "Pirate-Box", "Speedtest");

    auto extract = [](const QString &text,
                      const QString &key) {

        QRegularExpression regex(
            key +
            "\\s*:\\s*([0-9.,]+\\s*[A-Za-z/]+)",
            QRegularExpression::CaseInsensitiveOption);

        auto match = regex.match(text);

        return match.hasMatch()
            ? match.captured(1).trimmed()
            : QString("--");
    };

    QObject::connect(
        start, &QPushButton::clicked,
        &dialog, [&]() {

        if (process.state() != QProcess::NotRunning)
            return;

        download->setText("--");
        upload->setText("--");
        ping->setText("--");
        jitter->setText("--");

        start->setEnabled(false);
        progress->setRange(0, 0);

        status->setText(
            PirateUi::text("Trwa pomiar prędkości internetu..."));

        process.start(
            "librespeed-cli",
            {"--simple",
             "--no-icmp",
             "--secure",
             "--telemetry-level", "disabled"});

        timeout.start(120000);
    });

    QObject::connect(
        &timeout, &QTimer::timeout,
        &dialog, [&]() {
            if (process.state() != QProcess::NotRunning)
                process.kill();
        });

    QObject::connect(
        &process, &QProcess::finished,
        &dialog,
        [&](int code, QProcess::ExitStatus exitStatus) {

        timeout.stop();

        QString output = QString::fromUtf8(
            process.readAllStandardOutput());

        QString errors = QString::fromUtf8(
            process.readAllStandardError());

        QString dl = extract(output, "Download rate");
        QString ul = extract(output, "Upload rate");
        QString p = extract(output, "Ping");
        QString j = extract(output, "Jitter");

        bool ok = code == 0 &&
                  exitStatus == QProcess::NormalExit &&
                  dl != "--" && ul != "--";

        if (ok) {
            download->setText(dl);
            upload->setText(ul);
            ping->setText(p);
            jitter->setText(j);

            QStringList records = settings.value(
                "history").toStringList();

            records.prepend(
                QDateTime::currentDateTime()
                .toString("yyyy-MM-dd HH:mm:ss")
                + "\nDownload: " + dl
                + " | Upload: " + ul
                + "\nPing: " + p
                + " | Jitter: " + j);

            while (records.size() > 30)
                records.removeLast();

            settings.setValue("history", records);

            status->setText(
                PirateUi::text("Pomiar zakończony pomyślnie."));
        } else {
            status->setText(
                PirateUi::text("Test nieudany lub przerwany: ")
                + output.right(500) + PirateUi::text(" | Kod: ") + QString::number(code));
        }

        progress->setRange(0, 100);
        progress->setValue(ok ? 100 : 0);
        start->setEnabled(true);
    });

    QObject::connect(
        &process, &QProcess::errorOccurred,
        &dialog, [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {
            timeout.stop();
            progress->setRange(0, 100);
            progress->setValue(0);
            start->setEnabled(true);

            status->setText(
                PirateUi::text("Nie znaleziono librespeed-cli."));
        }
    });

    QObject::connect(
        history, &QPushButton::clicked,
        &dialog, [&]() {

        QDialog window(&dialog);
        window.setWindowTitle(PirateUi::text("Historia Speedtest"));
        auto *box = PirateUi::dialogLayout(window, "speedtest");
        auto *text = new QPlainTextEdit;
        text->setReadOnly(true);

        QStringList records = settings.value(
            "history").toStringList();

        text->setPlainText(
            records.isEmpty()
            ? PirateUi::text("Brak zapisanych pomiarów.")
            : records.join("\n\n"));

        box->addWidget(text);

        auto *close = new QPushButton(PirateUi::text("Powrót"));
        box->addWidget(close);

        QObject::connect(
            close, &QPushButton::clicked,
            &window, &QDialog::accept);

        window.exec();
    });

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    start->setFocus();

    auto *escapeShortcut = new QShortcut(
        QKeySequence(Qt::Key_Escape), &dialog);

    escapeShortcut->setContext(Qt::WindowShortcut);
    escapeShortcut->setAutoRepeat(false);

    QObject::connect(
        escapeShortcut, &QShortcut::activated,
        &dialog, &QDialog::reject);

    dialog.exec();

    QObject::disconnect(
        &process, nullptr, &dialog, nullptr);

    timeout.stop();

    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(1000);
    }
}

}
