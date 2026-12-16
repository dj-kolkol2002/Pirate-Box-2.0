#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QProcess>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDir>
#include <QStandardPaths>
#include <QSize>

namespace PirateUsb {

class UsbDialog : public QDialog
{
public:
    using QDialog::QDialog;

    bool operation = false;

    void reject() override
    {
        if (!operation)
            QDialog::reject();
    }
};

inline QString formatSize(double bytes)
{
    if (bytes >= 1000000000.0)
        return QString("%1 GB")
            .arg(bytes / 1000000000.0, 0, 'f', 1);

    return QString("%1 MB")
        .arg(bytes / 1000000.0, 0, 'f', 1);
}

inline void open(QWidget *parent)
{
    UsbDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Urządzenia USB"));

    auto *layout = PirateUi::dialogLayout(dialog, "folder");

    auto *title = new QLabel(PirateUi::text("Urządzenia USB"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    layout->addWidget(new QLabel(
        PirateUi::text("Pendrive'y i zewnętrzne dyski USB")));

    auto *list = new QListWidget;

    list->setAccessibleName(PirateUi::text("Nośniki USB"));

    layout->addWidget(list, 1);

    auto *status = new QLabel(
        PirateUi::text("Wyszukiwanie urządzeń USB..."));

    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    PirateUi::role(status, "status");

    layout->addWidget(status);

    auto *mountButton =
        new QPushButton(PirateUi::text("Zamontuj"));

    auto *unmountButton =
        new QPushButton(PirateUi::text("Odmontuj bezpiecznie"));

    auto *openButton =
        new QPushButton(PirateUi::text("Otwórz pliki"));

    auto *refreshButton =
        new QPushButton(PirateUi::text("Odśwież"));

    auto *backButton =
        new QPushButton(PirateUi::text("Powrót"));

    auto *buttons = new QHBoxLayout;

    buttons->addWidget(mountButton);
    buttons->addWidget(unmountButton);
    buttons->addWidget(openButton);

    layout->addLayout(buttons);

    auto *bottom = new QHBoxLayout;

    bottom->addWidget(refreshButton);
    bottom->addWidget(backButton);

    layout->addLayout(bottom);

    QProcess process(&dialog);

    QJsonArray rows;
    QString mode;

    const QString script =
        QDir::homePath() +
        "/.local/bin/pirate-usb.py";

    auto selected = [&]() -> QJsonObject {

        int row = list->currentRow();

        if (row < 0 || row >= rows.size())
            return {};

        return rows.at(row).toObject();
    };

    auto updateButtons = [&]() {

        QJsonObject device = selected();

        bool allowed =
            device.value("allowed").toBool();

        bool mounted =
            !device.value("mountpoints")
                .toArray().isEmpty();

        bool idle = !dialog.operation;

        mountButton->setEnabled(
            allowed && !mounted && idle);

        unmountButton->setEnabled(
            allowed && mounted && idle);

        openButton->setEnabled(
            allowed && mounted && idle);

        refreshButton->setEnabled(idle);
        backButton->setEnabled(idle);
    };

    auto refresh = [&]() {

        if (dialog.operation ||
            process.state() != QProcess::NotRunning)
            return;

        mode = "list";

        process.start(
            "python3", {script, "list"});
    };

    auto action = [&](const QString &operation) {

        if (process.state() != QProcess::NotRunning) {
            status->setText(
                PirateUi::text("Trwa odświeżanie. Spróbuj ponownie."));
            return;
        }

        QJsonObject device = selected();

        if (!device.value("allowed").toBool())
            return;

        dialog.operation = true;
        mode = operation;

        updateButtons();

        status->setText(
            operation == "mount"
                ? PirateUi::text("Montowanie urządzenia...")
                : PirateUi::text("Bezpieczne odmontowywanie..."));

        process.start(
            "python3",
            {
                script,
                operation,
                device.value("path").toString(),
                device.value("identity").toString()
            });
    };

    QObject::connect(
        &process, &QProcess::finished,
        &dialog,
        [&](int exitCode, QProcess::ExitStatus exitStatus) {

        QByteArray output =
            process.readAllStandardOutput();

        QByteArray errors =
            process.readAllStandardError();

        QString completed = mode;
        mode.clear();

        bool ok =
            exitStatus == QProcess::NormalExit
            && exitCode == 0;

        if (completed == "list") {

            QJsonDocument document =
                QJsonDocument::fromJson(output);

            if (!ok || !document.isArray()) {

                rows = QJsonArray();
                list->clear();

                status->setText(
                    PirateUi::text("Błąd odczytu USB: ")
                    + QString::fromUtf8(errors));

                updateButtons();
                return;
            }

            QJsonArray newRows = document.array();

            if (newRows != rows) {

                QString previous =
                    selected().value("identity").toString();

                rows = newRows;
                list->clear();

                int restore = -1;

                for (int i = 0; i < rows.size(); ++i) {

                    auto device = rows.at(i).toObject();

                    bool mounted =
                        !device.value("mountpoints")
                            .toArray().isEmpty();

                    QString state =
                        mounted
                        ? PirateUi::text("Zamontowano")
                        : PirateUi::text("Niezamontowany");

                    if (device.value("protected").toBool())
                        state = PirateUi::text("Urządzenie chronione");

                    QString description =
                        QString("%1\n%2 | %3 | %4\n%5")
                        .arg(device.value("label").toString())
                        .arg(formatSize(
                            device.value("size").toDouble()))
                        .arg(device.value("filesystem").toString())
                        .arg(device.value("path").toString())
                        .arg(state);

                    auto *item =
                        new QListWidgetItem(description);

                    item->setSizeHint(QSize(0, PirateUi::px(144)));

                    list->addItem(item);

                    if (device.value("identity").toString()
                        == previous)
                        restore = i;
                }

                if (!rows.isEmpty())
                    list->setCurrentRow(
                        restore >= 0 ? restore : 0);

                status->setText(
                    QString(PirateUi::text("Wykryte woluminy USB: %1"))
                    .arg(rows.size()));
            }

            if (rows.isEmpty())
                status->setText(
                    PirateUi::text("Nie wykryto pamięci USB. Podłącz urządzenie."));

        } else {

            dialog.operation = false;

            if (ok) {
                status->setText(
                    completed == "mount"
                    ? PirateUi::text("Urządzenie zamontowano.")
                    : PirateUi::text("Urządzenie odmontowano."));
            } else {
                status->setText(
                    PirateUi::text("Błąd: ")
                    + QString::fromUtf8(errors + output));
            }

            QTimer::singleShot(0, &dialog, refresh);
        }

        updateButtons();
    });

    QObject::connect(
        &process, &QProcess::errorOccurred,
        &dialog,
        [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {

            dialog.operation = false;
            mode.clear();

            status->setText(
                PirateUi::text("Nie można uruchomić modułu USB: ")
                + process.errorString());

            updateButtons();
        }
    });

    QObject::connect(
        list, &QListWidget::currentRowChanged,
        &dialog, updateButtons);

    QObject::connect(
        mountButton, &QPushButton::clicked,
        &dialog, [&]() {
            action("mount");
        });

    QObject::connect(
        unmountButton, &QPushButton::clicked,
        &dialog, [&]() {
            action("unmount");
        });

    QObject::connect(
        openButton, &QPushButton::clicked,
        &dialog, [&]() {

        auto device = selected();

        if (!device.value("allowed").toBool())
            return;

        auto points =
            device.value("mountpoints").toArray();

        if (points.isEmpty())
            return;

        QString path = points.at(0).toString();

        QString manager;

        for (const QString &name :
             QStringList{"pcmanfm", "thunar",
                         "dolphin", "nautilus",
                         "xdg-open"}) {

            manager =
                QStandardPaths::findExecutable(name);

            if (!manager.isEmpty())
                break;
        }

        if (manager.isEmpty() ||
            !QProcess::startDetached(manager, {path})) {

            status->setText(
                PirateUi::text("Nie można otworzyć menedżera plików."));
        }
    });

    QObject::connect(
        refreshButton, &QPushButton::clicked,
        &dialog, refresh);

    QObject::connect(
        backButton, &QPushButton::clicked,
        &dialog, &QDialog::reject);

    QTimer timer(&dialog);

    QObject::connect(
        &timer, &QTimer::timeout,
        &dialog, refresh);

    timer.start(3000);

    updateButtons();
    refresh();

    list->setFocus();

    dialog.exec();

    QObject::disconnect(
        &process, nullptr, &dialog, nullptr);

    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(1000);
    }
}

}
