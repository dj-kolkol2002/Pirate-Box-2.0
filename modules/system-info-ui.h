#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QHeaderView>
#include <QProcess>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFileInfo>
#include <QFileDialog>
#include <QSaveFile>
#include <QMessageBox>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QScreen>
#include <QDateTime>
#include <QDir>

namespace PirateSystemInfo {

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Informacje o systemie"));

    auto *layout = PirateUi::dialogLayout(dialog, "settings");

    auto *title = new QLabel(
        PirateUi::text("Informacje o systemie"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    auto *subtitle = new QLabel(
        PirateUi::text("Pirate-Box | Specyfikacja sprzętowa i programowa"));

    PirateUi::role(subtitle, "muted");

    layout->addWidget(subtitle);

    auto *tree = new QTreeWidget;

    tree->setColumnCount(2);
    tree->setHeaderLabels(
        {PirateUi::text("Parametr"), PirateUi::text("Wartość")});

    tree->header()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);

    tree->header()->setSectionResizeMode(
        1, QHeaderView::Stretch);

    tree->setAlternatingRowColors(true);

    tree->setAccessibleName(PirateUi::text("Parametry systemu"));

    layout->addWidget(tree, 1);

    auto *status = new QLabel(
        PirateUi::text("Pobieranie informacji..."));

    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    PirateUi::role(status, "status");

    layout->addWidget(status);

    auto *refresh = new QPushButton(
        PirateUi::text("Odśwież informacje"));

    auto *copy = new QPushButton(
        PirateUi::text("Kopiuj informacje"));

    auto *save = new QPushButton(
        PirateUi::text("Eksport raportu TXT"));

    auto *back = new QPushButton(
        PirateUi::text("Powrót"));

    auto *buttons = new QHBoxLayout;

    buttons->addWidget(refresh);
    buttons->addWidget(copy);
    buttons->addWidget(save);
    buttons->addWidget(back);

    layout->addLayout(buttons);

    QProcess process;
    QTimer timeout;

    timeout.setSingleShot(true);

    QStringList report;

    copy->setEnabled(false);
    save->setEnabled(false);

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

    auto addRow = [&](QTreeWidgetItem *group,
                      const QString &name,
                      const QString &value) {

        new QTreeWidgetItem(
            group, QStringList{name, value});

        report << (name + ": " + value);
    };

    auto launch = [&]() {

        if (process.state() != QProcess::NotRunning)
            return;

        status->setText(
            PirateUi::text("Odczytywanie informacji o systemie..."));

        refresh->setEnabled(false);
        copy->setEnabled(false);
        save->setEnabled(false);

        process.start(
            "/usr/bin/python3",
            {QDir::homePath() +
             "/.local/bin/pirate-system-info.py"});

        timeout.start(30000);
    };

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

        refresh->setEnabled(true);

        auto data = QJsonDocument::fromJson(
            process.readAllStandardOutput());

        if (code != 0 ||
            exitStatus != QProcess::NormalExit ||
            !data.isArray()) {

            status->setText(
                PirateUi::text("Nie udało się odczytać danych systemowych."));

            return;
        }

        tree->clear();

        report.clear();
        report << PirateUi::text("PIRATE-BOX - INFORMACJE O SYSTEMIE");

        auto *pirate = createGroup("Pirate-Box");

        QString binary =
            QCoreApplication::applicationFilePath();

        addRow(pirate, PirateUi::text("Nazwa"), "Pirate-Box");
        addRow(pirate, PirateUi::text("Technologia"), "C++ / Qt 6");

        addRow(pirate, PirateUi::text("Wersja Qt"),
               QString::fromLatin1(qVersion()));

        addRow(pirate, PirateUi::text("Tryb pracy"),
               binary.endsWith("/pirate-box.recovery")
               ? "RECOVERY MODE" : PirateUi::text("NORMALNY"));

        addRow(pirate, PirateUi::text("Plik wykonywalny"), binary);

        addRow(
            pirate, PirateUi::text("Data modyfikacji aplikacji"),
            QFileInfo(binary).lastModified()
                .toString("dd.MM.yyyy HH:mm:ss"));

        if (parent && parent->screen()) {

            QScreen *screen = parent->screen();

            auto *display = createGroup("Ekran");

            addRow(display, PirateUi::text("Wyjście"), screen->name());

            addRow(
                display, PirateUi::text("Rozmiar logiczny"),
                QString("%1 x %2")
                    .arg(screen->size().width())
                    .arg(screen->size().height()));

            addRow(
                display, PirateUi::text("Odświeżanie"),
                QString("%1 Hz")
                    .arg(screen->refreshRate(), 0, 'f', 2));

            addRow(
                display, PirateUi::text("Skalowanie Qt"),
                QString("%1")
                    .arg(screen->devicePixelRatio()));
        }

        for (const auto &value : data.array()) {

            auto section = value.toObject();

            auto *group = createGroup(
                section.value("title").toString());

            for (const auto &row :
                 section.value("rows").toArray()) {

                auto parts = row.toArray();

                if (parts.size() != 2)
                    continue;

                addRow(
                    group,
                    parts.at(0).toString(),
                    parts.at(1).toString());
            }
        }

        tree->expandAll();

        if (tree->topLevelItemCount() > 0)
            tree->setCurrentItem(tree->topLevelItem(0));

        copy->setEnabled(true);
        save->setEnabled(true);

        status->setText(
            PirateUi::text("Informacje zostały odświeżone."));
    });

    QObject::connect(
        &process, &QProcess::errorOccurred,
        &dialog, [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {

            timeout.stop();
            refresh->setEnabled(true);

            status->setText(
                PirateUi::text("Nie można uruchomić modułu informacji."));
        }
    });

    QObject::connect(
        copy, &QPushButton::clicked,
        &dialog, [&]() {

        QApplication::clipboard()->setText(
            report.join("\n"));

        status->setText(
            PirateUi::text("Skopiowano informacje do schowka."));
    });

    QObject::connect(
        save, &QPushButton::clicked,
        &dialog, [&]() {

        QString filename = QDir::homePath()
            + "/pirate-system-info-"
            + QDateTime::currentDateTime()
                .toString("yyyy-MM-dd_HH-mm-ss")
            + ".txt";

        QString path = QFileDialog::getSaveFileName(
            &dialog,
            PirateUi::text("Zapisz informacje o systemie"),
            filename,
            PirateUi::text("Raport tekstowy (*.txt)"));

        if (path.isEmpty())
            return;

        QSaveFile file(path);

        QByteArray content =
            report.join("\n").toUtf8();

        if (!file.open(QIODevice::WriteOnly) ||
            file.write(content) != content.size() ||
            !file.commit()) {

            QMessageBox::warning(
                &dialog,
                PirateUi::text("Błąd"),
                PirateUi::text("Nie udało się zapisać raportu."));

            return;
        }

        status->setText(PirateUi::text("Raport zapisany: ") + path);
    });

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, launch);

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    launch();

    tree->setFocus();

    dialog.exec();

    timeout.stop();

    QObject::disconnect(
        &process, nullptr, &dialog, nullptr);

    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(500);
    }
}

}
