#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QDir>
#include <QProcess>
#include <QTimer>
#include <QColor>

namespace PirateNotifications {

inline QByteArray readHistory()
{
    QFile file(
        QDir::homePath() +
        "/.local/state/pirate-box/"
        "notifications/history.json");

    if (!file.open(QIODevice::ReadOnly))
        return {};

    return file.readAll();
}

inline QString statusLine()
{
    auto data = QJsonDocument::fromJson(
        readHistory()).object();

    if (!data.contains("items"))
        return PirateUi::text("Powiadomienia: --");

    int unread = 0;

    for (const auto &value :
         data.value("items").toArray()) {

        if (!value.toObject().value("read").toBool())
            ++unread;
    }

    return QString(PirateUi::text("Powiadomienia: %1 nowych"))
        .arg(unread);
}

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Centrum powiadomień"));

    auto *layout = PirateUi::dialogLayout(dialog, "bell");

    auto *title = new QLabel(
        PirateUi::text("Centrum powiadomień"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    auto *counter = new QLabel;

    PirateUi::role(counter, "muted");

    layout->addWidget(counter);

    auto *list = new QListWidget;

    list->setAccessibleName(PirateUi::text("Historia powiadomień"));

    layout->addWidget(list, 2);

    auto *details = new QPlainTextEdit;
    details->setReadOnly(true);

    details->setAccessibleName(PirateUi::text("Szczegóły powiadomienia"));

    layout->addWidget(details, 1);

    auto *status = new QLabel(PirateUi::text("Gotowy."));
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    PirateUi::role(status, "status");

    layout->addWidget(status);

    auto *mark = new QPushButton(
        PirateUi::text("Oznacz wszystkie jako przeczytane"));

    layout->addWidget(mark);

    auto *clear = new QPushButton(
        PirateUi::text("Wyczyść historię"));

    PirateUi::role(clear, "danger");

    auto *refresh = new QPushButton(PirateUi::text("Odśwież"));
    auto *back = new QPushButton(PirateUi::text("Powrót"));

    auto *buttons = new QHBoxLayout;

    buttons->addWidget(clear);
    buttons->addWidget(refresh);
    buttons->addWidget(back);

    layout->addLayout(buttons);

    QJsonArray entries;
    QByteArray previous;
    qint64 latest = 0;

    QProcess process;

    auto showDetails = [&]() {

        int row = list->currentRow();

        if (row < 0 || row >= entries.size()) {
            details->clear();
            return;
        }

        auto item = entries.at(row).toObject();

        details->setPlainText(
            item.value("title").toString() +
            "\n\n" +
            item.value("body").toString() +
            PirateUi::text("\n\nŹródło: ") +
            item.value("app").toString() +
            PirateUi::text("\nData: ") +
            item.value("date").toString());
    };

    auto reload = [&](bool force) {

        QByteArray raw = readHistory();

        if (!force && raw == previous)
            return;

        previous = raw;

        qint64 selectedId = -1;

        int selected = list->currentRow();

        if (selected >= 0 &&
            selected < entries.size()) {

            selectedId = entries.at(selected)
                .toObject().value("id").toInteger();
        }

        auto data =
            QJsonDocument::fromJson(raw).object();

        entries = data.value("items").toArray();

        list->clear();

        int unread = 0;
        int restore = -1;

        latest = 0;

        for (int i = 0; i < entries.size(); ++i) {

            auto item = entries.at(i).toObject();

            bool isRead =
                item.value("read").toBool();

            qint64 id =
                item.value("id").toInteger();

            if (id > latest)
                latest = id;

            if (!isRead)
                ++unread;

            QString text =
                (isRead ? "  " : "● ") +
                item.value("title").toString() +
                "\n" +
                item.value("app").toString() +
                " | " +
                item.value("date").toString();

            auto *row = new QListWidgetItem(text);

            if (!isRead)
                row->setForeground(
                    PirateUi::color("accent"));

            if (item.value("urgency").toInt() == 2)
                row->setForeground(
                    PirateUi::color("warning"));

            list->addItem(row);

            if (id == selectedId)
                restore = i;
        }

        if (!entries.isEmpty())
            list->setCurrentRow(
                restore >= 0 ? restore : 0);

        counter->setText(
            data.contains("items")
            ? QString(PirateUi::text("Powiadomienia: %1 | Nowe: %2"))
                .arg(entries.size()).arg(unread)
            : PirateUi::text("Historia powiadomień niedostępna."));

        bool idle =
            process.state() == QProcess::NotRunning;

        mark->setEnabled(idle && unread > 0);
        clear->setEnabled(idle && !entries.isEmpty());

        showDetails();
    };

    auto command = [&](const QString &action) {

        if (process.state() != QProcess::NotRunning)
            return;

        mark->setEnabled(false);
        clear->setEnabled(false);

        process.start(
            "/usr/bin/python3",
            {
                QDir::homePath() +
                "/.local/bin/"
                "pirate-notification-center.py",
                action,
                QString::number(latest)
            });
    };

    QObject::connect(
        list, &QListWidget::currentRowChanged,
        &dialog, showDetails);

    QObject::connect(
        mark, &QPushButton::clicked,
        &dialog, [&]() {
            command("read");
        });

    QObject::connect(
        clear, &QPushButton::clicked,
        &dialog, [&]() {

        if (PirateUi::question(
            &dialog,
            PirateUi::text("Wyczyść historię"),
            PirateUi::text("Usunąć dotychczasowe powiadomienia?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No) == QMessageBox::Yes) {

            command("clear");
        }
    });

    QObject::connect(
        &process, &QProcess::finished,
        &dialog,
        [&](int code, QProcess::ExitStatus exitStatus) {

        bool ok = code == 0 &&
            exitStatus == QProcess::NormalExit;

        status->setText(ok
            ? PirateUi::text("Historia została zaktualizowana.")
            : PirateUi::text("Błąd aktualizacji historii."));

        reload(true);
    });

    QObject::connect(
        &process, &QProcess::errorOccurred,
        &dialog, [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {
            status->setText(
                PirateUi::text("Nie można uruchomić modułu historii."));
            reload(true);
        }
    });

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, [&]() {
            reload(true);
        });

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    QTimer timer(&dialog);

    QObject::connect(
        &timer, &QTimer::timeout,
        &dialog, [&]() {
            reload(false);
        });

    timer.start(2000);

    reload(true);
    list->setFocus();

    dialog.exec();

    timer.stop();

    QObject::disconnect(
        &process, nullptr, &dialog, nullptr);

    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(500);
    }
}

}
