#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QMessageBox>
#include <QTimer>
#include <QUuid>
#include <QVector>

namespace PirateDisplay {

struct Output
{
    QString name;
    QString description;
    QStringList modes;
    QString current;
    QString scale;
    bool enabled = false;
};

inline bool run(
    const QString &program,
    const QStringList &arguments,
    QString &result)
{
    QProcess process;

    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    process.setProcessEnvironment(env);

    process.setProcessChannelMode(
        QProcess::MergedChannels);

    process.start(program, arguments);

    if (!process.waitForStarted(1500) ||
        !process.waitForFinished(3000)) {

        process.kill();
        process.waitForFinished(500);

        result = PirateUi::text("Przekroczono czas wykonania: ") + program;
        return false;
    }

    result = QString::fromUtf8(process.readAll());

    return process.exitStatus() == QProcess::NormalExit
        && process.exitCode() == 0;
}

inline QVector<Output> readOutputs(QString &error)
{
    QString result;

    if (!run("/usr/bin/wlr-randr", {}, result)) {
        error = result;
        return {};
    }

    QVector<Output> outputs;

    QRegularExpression modeRegex(
        R"(^\s+(\d+)x(\d+)\s+px,\s+([\d.]+)\s+Hz(.*)$)");

    QRegularExpression scaleRegex(
        R"(^\s*Scale:\s*([\d.]+))");

    for (const QString &line : result.split('\n')) {

        if (line.trimmed().isEmpty())
            continue;

        if (!line.at(0).isSpace()) {

            Output output;

            output.name =
                line.section(' ', 0, 0).trimmed();

            output.description = line.trimmed();

            outputs.append(output);
            continue;
        }

        if (outputs.isEmpty())
            continue;

        Output &output = outputs.last();

        if (line.trimmed() == "Enabled: yes")
            output.enabled = true;

        auto mode = modeRegex.match(line);

        if (mode.hasMatch()) {

            QString value =
                mode.captured(1) + "x" +
                mode.captured(2) + "@" +
                mode.captured(3) + "Hz";

            output.modes.append(value);

            if (mode.captured(4).contains("current"))
                output.current = value;
        }

        auto scale = scaleRegex.match(line);

        if (scale.hasMatch())
            output.scale = scale.captured(1);
    }

    QVector<Output> valid;

    for (const Output &output : outputs) {

        if (output.enabled &&
            !output.current.isEmpty() &&
            !output.scale.isEmpty()) {

            valid.append(output);
        }
    }

    return valid;
}

inline QStringList arguments(
    const QString &output,
    const QString &mode,
    const QString &scale)
{
    return {
        "--output", output,
        "--mode", mode,
        "--scale", scale
    };
}

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Menedżer ekranu"));

    auto *layout = PirateUi::dialogLayout(dialog, "display");

    auto *title = new QLabel(PirateUi::text("Menedżer ekranu"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    layout->addWidget(new QLabel(
        PirateUi::text("Konfiguracja obrazu HDMI i skalowania")));

    auto *current = new QLabel;

    current->setWordWrap(true);
    current->setTextFormat(Qt::PlainText);

    PirateUi::role(current, "status");

    layout->addWidget(current);

    auto *screen = new QComboBox;
    auto *resolution = new QComboBox;
    auto *scale = new QComboBox;

    auto *form = new QFormLayout;
    form->setSpacing(15);

    form->addRow(PirateUi::text("Wyjście obrazu:"), screen);
    form->addRow(PirateUi::text("Rozdzielczość / Hz:"), resolution);
    form->addRow(PirateUi::text("Skalowanie:"), scale);

    layout->addLayout(form);

    auto *status = new QLabel;

    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);

    layout->addWidget(status);
    layout->addStretch();

    auto *apply = new QPushButton(
        PirateUi::text("Zastosuj ustawienia"));

    auto *refresh = new QPushButton(PirateUi::text("Odśwież"));
    auto *back = new QPushButton(PirateUi::text("Powrót"));

    layout->addWidget(apply);

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(refresh);
    buttons->addWidget(back);

    layout->addLayout(buttons);

    QVector<Output> outputs;

    auto populate = [&]() {

        resolution->clear();
        scale->clear();

        int index = screen->currentIndex();

        bool valid =
            index >= 0 && index < outputs.size();

        apply->setEnabled(valid);

        if (!valid)
            return;

        const Output &output = outputs.at(index);

        current->setText(
            PirateUi::text("Aktualnie: ") + output.current +
            PirateUi::text(" | Skala: ") + output.scale);

        for (const QString &mode : output.modes) {

            QString text = mode;

            if (mode == output.current)
                text += " (aktualna)";

            resolution->addItem(text, mode);
        }

        resolution->setCurrentIndex(
            resolution->findData(output.current));

        for (const QString &value :
             QStringList{"1", "1.25", "1.5", "1.75", "2"}) {

            scale->addItem(
                QString::number(
                    value.toDouble() * 100, 'f', 0) + "%",
                value);
        }

        int scaleIndex = -1;

        for (int i = 0; i < scale->count(); ++i) {

            if (qAbs(scale->itemData(i).toString().toDouble()
                   - output.scale.toDouble()) < 0.0001) {
                scaleIndex = i;
                break;
            }
        }

        if (scaleIndex < 0) {

            scale->addItem(
                QString::number(
                    output.scale.toDouble() * 100,
                    'f', 1) + "%",
                output.scale);

            scaleIndex = scale->count() - 1;
        }

        scale->setCurrentIndex(scaleIndex);
    };

    auto reload = [&]() {

        QString error;

        outputs = readOutputs(error);

        screen->blockSignals(true);
        screen->clear();

        for (const Output &output : outputs)
            screen->addItem(output.description);

        screen->blockSignals(false);

        populate();

        status->setText(
            outputs.isEmpty()
            ? PirateUi::text("Brak aktywnych ekranów. ") + error
            : PirateUi::text("Wybierz parametry obrazu."));
    };

    QObject::connect(
        screen, &QComboBox::currentIndexChanged,
        &dialog, populate);

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, reload);

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    QObject::connect(
        apply, &QPushButton::clicked,
        &dialog, [&]() {

        int index = screen->currentIndex();

        if (index < 0 || index >= outputs.size())
            return;

        const Output output = outputs.at(index);

        QString newMode =
            resolution->currentData().toString();

        QString newScale =
            scale->currentData().toString();

        if (!output.modes.contains(newMode) ||
            newScale.isEmpty())
            return;

        QString result;

        // Ponownie sprawdzamy stan przed zmianą.
        auto fresh = readOutputs(result);

        bool unchanged = false;

        for (const Output &item : fresh) {
            if (item.name == output.name &&
                item.current == output.current &&
                item.scale == output.scale &&
                item.modes.contains(newMode)) {
                unchanged = true;
            }
        }

        if (!unchanged) {
            reload();
            status->setText(
                PirateUi::text("Konfiguracja ekranu uległa zmianie. "
                "Wybierz parametry ponownie."));
            return;
        }

        QString wayland = qEnvironmentVariable(
            "WAYLAND_DISPLAY");

        QString runtime = qEnvironmentVariable(
            "XDG_RUNTIME_DIR");

        if (wayland.isEmpty() || runtime.isEmpty()) {
            status->setText(
                PirateUi::text("Brak dostępu do sesji Wayland."));
            return;
        }

        const auto oldArgs = arguments(
            output.name, output.current, output.scale);

        const auto newArgs = arguments(
            output.name, newMode, newScale);

        // Niezależny timer przywracający poprzedni obraz.
        const QString unit =
            "pirate-display-rollback-" +
            QUuid::createUuid().toString(
                QUuid::WithoutBraces);

        QStringList guardArgs = {
            "--user",
            "--quiet",
            "--unit=" + unit,
            "--on-active=30s",
            "--timer-property=AccuracySec=1s",
            "--",
            "/usr/bin/env",
            "WAYLAND_DISPLAY=" + wayland,
            "XDG_RUNTIME_DIR=" + runtime,
            "/usr/bin/timeout",
            "5s",
            "/usr/bin/wlr-randr"
        };

        guardArgs += oldArgs;

        if (!run("systemd-run", guardArgs, result)) {

            QMessageBox::warning(
                &dialog, PirateUi::text("Menedżer ekranu"),
                PirateUi::text("Nie udało się uruchomić zabezpieczenia.\n"
                "Ustawienia nie zostały zmienione.\n") + result);

            return;
        }

        auto cancelRollback = [&]() {

            QString message;

            return run("systemctl",
                {"--user", "stop", unit + ".timer"},
                message);
        };

        if (!run("/usr/bin/wlr-randr", newArgs, result)) {

            QMessageBox::warning(
                &dialog, PirateUi::text("Błąd ustawień"),
                PirateUi::text("Nie udało się zmienić parametrów.\n"
                "Zabezpieczenie pozostaje aktywne.\n") + result);

            return;
        }

        PirateUi::Confirmation confirm(&dialog);

        confirm.setWindowTitle(PirateUi::text("Potwierdź ustawienia"));

        confirm.setText(
            PirateUi::text("Czy obraz jest wyświetlany prawidłowo?\n"
            "Potwierdź w ciągu 15 sekund."));

        confirm.setStandardButtons(
            QMessageBox::Yes | QMessageBox::No);

        confirm.button(QMessageBox::Yes)
            ->setText(PirateUi::text("Zachowaj ustawienia"));

        confirm.button(QMessageBox::No)
            ->setText(PirateUi::text("Przywróć poprzednie"));

        confirm.setDefaultButton(QMessageBox::No);

        QTimer::singleShot(
            15000, &confirm, [&confirm]() {
                confirm.reject();
            });

        if (confirm.exec() == QMessageBox::Yes) {

            bool cancelled = cancelRollback();

            reload();

            status->setText(cancelled
                ? PirateUi::text("Zachowano nowe ustawienia obrazu.")
                : PirateUi::text("Nie udało się anulować zabezpieczenia. "
                  "Obraz może zostać przywrócony."));

        } else {

            bool restored = run(
                "/usr/bin/wlr-randr", oldArgs, result);

            if (restored)
                cancelRollback();

            reload();

            status->setText(restored
                ? PirateUi::text("Przywrócono poprzednie ustawienia.")
                : PirateUi::text("Oczekiwanie na awaryjne przywrócenie."));
        }
    });

    reload();

    screen->setFocus();

    dialog.exec();
}

}
