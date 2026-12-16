#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QTimer>
#include <QDateTime>
#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QFont>
#include <QScrollBar>

namespace PirateDiskManager {

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Menedżer dysków"));

    auto *layout = PirateUi::dialogLayout(dialog, "disk");

    auto *title = new QLabel(PirateUi::text("Menedżer dysków"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    auto *status = new QLabel(
        PirateUi::text("Odczytywanie informacji..."));

    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    PirateUi::role(status, "status");

    layout->addWidget(status);

    auto *tree = new QTreeWidget;

    tree->setColumnCount(2);
    tree->setHeaderLabels(
        {PirateUi::text("Parametr"), PirateUi::text("Wartość")});

    tree->header()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);

    tree->header()->setSectionResizeMode(
        1, QHeaderView::Stretch);

    tree->setAlternatingRowColors(true);

    tree->setAccessibleName(PirateUi::text("Parametry dysków i SMART"));

    layout->addWidget(tree, 1);

    auto *updated = new QLabel;

    PirateUi::role(updated, "muted");

    layout->addWidget(updated);

    auto *refresh = new QPushButton(
        PirateUi::text("Odśwież informacje"));

    auto *smart = new QPushButton(
        PirateUi::text("Szczegóły SMART"));

    auto *copy = new QPushButton(
        PirateUi::text("Kopiuj raport"));

    auto *back = new QPushButton(
        PirateUi::text("Powrót"));

    auto *buttons = new QHBoxLayout;

    buttons->addWidget(refresh);
    buttons->addWidget(smart);
    buttons->addWidget(copy);
    buttons->addWidget(back);

    layout->addLayout(buttons);

    QStringList report;
    QByteArray previous;

    copy->setEnabled(false);
    smart->setEnabled(false);

    auto reload = [&](bool force) {

        QFile file(
            "/run/pirate-disk-monitor/status.json");

        if (!file.open(QIODevice::ReadOnly)) {

            status->setText(
                PirateUi::text("Monitor dysków niedostępny."));

            PirateUi::severity(status, "error");

            updated->setText(
                PirateUi::text("Brak danych diagnostycznych."));

            copy->setEnabled(false);
            return;
        }

        QByteArray raw = file.readAll();

        auto data =
            QJsonDocument::fromJson(raw).object();

        if (!data.contains("groups")) {

            status->setText(
                PirateUi::text("Nieprawidłowy raport monitoringu."));

            PirateUi::severity(status, "error");

            copy->setEnabled(false);
            return;
        }

        qint64 stamp =
            data.value("updated").toInteger();

        qint64 age =
            QDateTime::currentSecsSinceEpoch() - stamp;

        auto alerts =
            data.value("alerts").toArray();

        int critical = 0;

        for (const auto &value : alerts) {

            if (value.toObject()
                .value("urgency").toInt() == 2)
                ++critical;
        }

        if (stamp <= 0 || age > 180 || age < -30) {

            status->setText(
                PirateUi::text("UWAGA: dane monitoringu są nieaktualne."));

            PirateUi::severity(status, "warning");

        } else if (critical > 0) {

            status->setText(
                QString(PirateUi::text("Wykryto krytyczne ostrzeżenia: %1"))
                    .arg(critical));

            PirateUi::severity(status, "error");

        } else if (!alerts.isEmpty()) {

            status->setText(
                QString(PirateUi::text("Wykryto ostrzeżenia: %1"))
                    .arg(alerts.size()));

            PirateUi::severity(status, "warning");

        } else {

            status->setText(
                PirateUi::text("Nie wykryto aktywnych ostrzeżeń."));

            PirateUi::severity(status, "success");
        }

        updated->setText(
            PirateUi::text("Ostatni pomiar: ") +
            QDateTime::fromSecsSinceEpoch(stamp)
                .toString("dd.MM.yyyy HH:mm:ss")
            + PirateUi::text(" | Monitoring co 60 s"));

        copy->setEnabled(true);

        if (!force && previous == raw)
            return;

        previous = raw;

        int scroll =
            tree->verticalScrollBar()->value();

        tree->clear();

        report.clear();
        report << PirateUi::text("PIRATE-BOX - MENEDZER DYSKOW");
        report << updated->text();

        auto createGroup = [&](const QString &name) {

            auto *item = new QTreeWidgetItem(
                tree, QStringList{name, ""});

            item->setForeground(
                0, PirateUi::color("accent"));

            QFont font = item->font(0);
            font.setBold(true);
            item->setFont(0, font);

            report << "" << ("=== " + name + " ===");

            return item;
        };

        if (!alerts.isEmpty()) {

            auto *warnings =
                createGroup(PirateUi::text("Aktywne ostrzeżenia"));

            for (const auto &value : alerts) {

                auto warning = value.toObject();

                QString message =
                    warning.value("message").toString();

                bool isCritical =
                    warning.value("urgency").toInt() == 2;

                auto *item = new QTreeWidgetItem(
                    warnings,
                    QStringList{
                        isCritical ? PirateUi::text("KRYTYCZNE") : PirateUi::text("UWAGA"),
                        message
                    });

                item->setForeground(
                    0, PirateUi::color(isCritical ? "error" : "warning"));

                report << message;
            }
        }

        bool hasSmart = false;

        for (const auto &value :
             data.value("groups").toArray()) {

            auto section = value.toObject();

            QString name =
                section.value("title").toString();

            if (name.startsWith("SMART"))
                hasSmart = true;

            auto *group = createGroup(name);

            for (const auto &row :
                 section.value("rows").toArray()) {

                auto parts = row.toArray();

                if (parts.size() != 2)
                    continue;

                QString key = parts.at(0).toString();
                QString val = parts.at(1).toString();

                new QTreeWidgetItem(
                    group, QStringList{key, val});

                report << (key + ": " + val);
            }
        }

        tree->expandAll();

        tree->verticalScrollBar()->setValue(scroll);

        smart->setEnabled(hasSmart);
    };

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, [&]() {
            reload(true);
        });

    QObject::connect(
        copy, &QPushButton::clicked,
        &dialog, [&]() {

        QApplication::clipboard()->setText(
            report.join("\n"));

        updated->setText(
            PirateUi::text("Skopiowano raport do schowka."));
    });

    QObject::connect(
        smart, &QPushButton::clicked,
        &dialog, [&]() {

        for (int i = 0;
             i < tree->topLevelItemCount(); ++i) {

            auto *item = tree->topLevelItem(i);

            if (item->text(0).startsWith("SMART")) {

                tree->setCurrentItem(item);
                tree->scrollToItem(item);
                tree->setFocus();

                break;
            }
        }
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

    timer.start(5000);

    reload(true);
    tree->setFocus();

    dialog.exec();
}

}
