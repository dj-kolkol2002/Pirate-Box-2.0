#pragma once
// Retired dialog, retained for historical regression tests only.
// The production launcher uses ui/audio-output-panel.h as its sole audio UI.
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QSlider>
#include <QProcess>
#include <QProcessEnvironment>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDir>
#include <QTimer>
#include <QSignalBlocker>
#include <QFileInfo>
#include <algorithm>
#include <cmath>

namespace PirateAudio {

inline bool run(
    const QStringList &arguments,
    QString &result)
{
    QProcess process;

    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    process.setProcessEnvironment(env);

    process.setProcessChannelMode(
        QProcess::SeparateChannels);

    process.start("/usr/bin/pactl", arguments);

    if (!process.waitForStarted(1000)) {
        result = PirateUi::text("Nie można uruchomić pactl.");
        return false;
    }

    if (!process.waitForFinished(2500)) {

        process.kill();
        process.waitForFinished(500);

        result = PirateUi::text("Przekroczono czas wykonania.");
        return false;
    }

    const bool success = process.exitStatus() == QProcess::NormalExit
        && process.exitCode() == 0;
    // pactl may succeed while emitting diagnostics on stderr. Only stdout
    // contains JSON or the default sink identifier.
    result = QString::fromUtf8(success ? process.readAllStandardOutput()
                                      : process.readAllStandardError()).trimmed();
    if (!success && result.isEmpty())
        result = PirateUi::text("Polecenie pactl zakończyło się błędem.");
    return success;
}

inline void open(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setObjectName("audioManagerPanel");

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Menedżer dźwięku"));

    auto *layout = PirateUi::dialogLayout(dialog, "audio");

    auto *title = new QLabel(PirateUi::text("Menedżer dźwięku"));

    PirateUi::role(title, "heading");

    layout->addWidget(title);

    layout->addWidget(new QLabel(
        PirateUi::text("Konfiguracja wyjścia audio Pirate-Box")));

    auto *current = new QLabel;
    current->setWordWrap(true);
    current->setTextFormat(Qt::PlainText);
    PirateUi::role(current, "status");

    layout->addWidget(current);

    layout->addWidget(
        new QLabel(PirateUi::text("Urządzenie wyjściowe:")));

    auto *devices = new QComboBox;
    devices->setObjectName("audioManagerDevices");
    layout->addWidget(devices);

    auto *setDefault = new QPushButton(
        PirateUi::text("Ustaw jako domyślne wyjście"));
    setDefault->setObjectName("audioManagerDefault");

    layout->addWidget(setDefault);

    auto *volumeText = new QLabel("--%");
    volumeText->setObjectName("audioManagerVolumeText");

    volumeText->setAlignment(Qt::AlignCenter);

    PirateUi::role(volumeText, "largeMetric");

    layout->addWidget(volumeText);

    auto *volume = new QSlider(Qt::Horizontal);
    volume->setObjectName("audioManagerVolume");
    volume->setRange(0, 100);
    volume->setSingleStep(5);
    volume->setPageStep(10);
    volume->setAccessibleName(PirateUi::text("Głośność"));

    layout->addWidget(volume);

    auto *minus = new QPushButton("- 5%");
    auto *plus = new QPushButton("+ 5%");
    auto *saveVolume = new QPushButton(
        PirateUi::text("Zastosuj głośność"));
    saveVolume->setObjectName("audioManagerApply");

    auto *volumeButtons = new QHBoxLayout;

    volumeButtons->addWidget(minus);
    volumeButtons->addWidget(saveVolume);
    volumeButtons->addWidget(plus);

    layout->addLayout(volumeButtons);

    auto *mute = new QPushButton(PirateUi::text("Wycisz"));
    mute->setObjectName("audioManagerMute");

    auto *test = new QPushButton(
        PirateUi::text("Test dźwięku stereo"));
    test->setObjectName("audioManagerTest");

    auto *audioButtons = new QHBoxLayout;
    audioButtons->addWidget(mute);
    audioButtons->addWidget(test);

    layout->addLayout(audioButtons);

    auto *status = new QLabel;
    status->setObjectName("audioManagerStatus");
    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);
    PirateUi::role(status, "status");

    layout->addWidget(status);
    layout->addStretch();

    auto *refresh = new QPushButton(
        PirateUi::text("Odśwież urządzenia"));
    refresh->setObjectName("audioManagerRefresh");

    auto *back = new QPushButton(PirateUi::text("Powrót"));

    auto *bottom = new QHBoxLayout;
    bottom->addWidget(refresh);
    bottom->addWidget(back);

    layout->addLayout(bottom);

    QJsonArray sinks;
    QString defaultSink;
    bool testing = false;
    bool volumeDirty = false;
    int currentPercent = -1;

    QProcess player;
    QTimer testTimeout;
    testTimeout.setSingleShot(true);

    auto selected = [&]() -> QJsonObject {

        int index = devices->currentIndex();

        if (index < 0 || index >= sinks.size())
            return {};

        return sinks.at(index).toObject();
    };

    auto selectedName = [&]() {
        return selected().value("name").toString();
    };

    auto updateControls = [&]() {

        QJsonObject sink = selected();

        bool valid =
            !sink.value("name").toString().isEmpty();

        bool muted = sink.value("mute").toBool();
        const bool editable = valid && !testing;
        volumeDirty = false;
        saveVolume->setEnabled(false);
        devices->setEnabled(!sinks.isEmpty() && !testing);
        volume->setEnabled(editable);
        minus->setEnabled(editable);
        plus->setEnabled(editable);
        mute->setEnabled(editable);
        refresh->setEnabled(!testing);

        setDefault->setEnabled(
            editable && selectedName() != defaultSink);

        test->setEnabled(
            editable && !muted &&
            player.state() == QProcess::NotRunning);

        mute->setText(
            muted ? PirateUi::text("Włącz dźwięk") : PirateUi::text("Wycisz"));

        if (!valid) {
            currentPercent = -1;
            const QSignalBlocker blocker(volume);
            volume->setValue(0);
            volumeText->setText("--%");
            return;
        }

        QJsonObject channels =
            sink.value("volume").toObject();

        double sum = 0;
        int count = 0;

        for (auto it = channels.begin();
             it != channels.end(); ++it) {

            QJsonObject channel =
                it.value().toObject();

            if (!channel.value("value").isDouble())
                continue;

            double raw =
                channel.value("value").toDouble();
            if (!std::isfinite(raw) || raw < 0 || raw > 65536.0 * 100)
                continue;

            sum += raw * 100.0 / 65536.0;
            ++count;
        }

        currentPercent = count ? qRound(sum / count) : -1;
        {
            const QSignalBlocker blocker(volume);
            volume->setValue(std::clamp(currentPercent, 0, 100));
        }

        volumeText->setText(
            (currentPercent < 0 ? QString("--%") : QString::number(currentPercent) + "%") +
            (muted ? PirateUi::text(" - wyciszony") : ""));
    };

    auto reload = [&]() -> bool {

        QString result;
        QString previous = selectedName();

        bool ok = run(
            {"--format=json", "list", "sinks"},
            result);

        QJsonDocument document =
            QJsonDocument::fromJson(result.toUtf8());

        if (!ok || !document.isArray()) {

            sinks = QJsonArray();
            defaultSink.clear();

            const QSignalBlocker blocker(devices);
            devices->clear();

            current->setText(
                PirateUi::text("Brak dostępnych urządzeń audio."));

            status->setText(
                PirateUi::text("Błąd odczytu: ") + result);

            updateControls();
            return false;
        }

        sinks = QJsonArray();
        for (const auto &item : document.array()) {
            const QString name = item.toObject().value("name").toString();
            if (!name.isEmpty() && std::none_of(sinks.cbegin(), sinks.cend(), [&](const QJsonValue &existing) {
                    return existing.toObject().value("name").toString() == name;
                }))
                sinks.append(item);
        }

        QString detectedDefault;

        bool defaultOk = run(
            {"get-default-sink"},
            detectedDefault);

        defaultSink = defaultOk
            ? detectedDefault : QString();

        const QSignalBlocker blocker(devices);

        devices->clear();

        for (const auto &item : sinks) {

            auto sink = item.toObject();

            QString name =
                sink.value("name").toString();

            QString description =
                sink.value("description").toString();

            if (description.isEmpty())
                description = name;

            if (name == defaultSink)
                description += PirateUi::text(" (domyślne)");

            devices->addItem(description, name);
        }

        int index = devices->findData(previous);

        if (index < 0)
            index = devices->findData(defaultSink);

        devices->setCurrentIndex(
            index >= 0 ? index :
            (devices->count() ? 0 : -1));

        int defaultIndex =
            devices->findData(defaultSink);

        current->setText(
            defaultIndex >= 0
            ? PirateUi::text("Domyślne wyjście: ") +
              devices->itemText(defaultIndex)
            : PirateUi::text("Nie ustalono domyślnego wyjścia."));

        updateControls();

        status->setText(
            QString(PirateUi::text("Wykryte wyjścia audio: %1"))
            .arg(sinks.size()));

        return true;
    };

    auto action = [&](const QStringList &args,
                      const QString &message) {

        QString result;

        if (run(args, result)) {
            if (reload())
                status->setText(message);
        } else {
            status->setText(PirateUi::text("Błąd: ") + result);
        }
    };

    QObject::connect(
        devices, &QComboBox::currentIndexChanged,
        &dialog, updateControls);

    QObject::connect(
        volume, &QSlider::valueChanged,
        &dialog, [&](int value) {
            volumeDirty = value != currentPercent;
            saveVolume->setEnabled(!selectedName().isEmpty() && !testing && volumeDirty);
            volumeText->setText(
                QString::number(value) + "%" +
                (selected().value("mute").toBool() ? PirateUi::text(" - wyciszony") : "") +
                (volumeDirty ? PirateUi::text(" · podgląd") : ""));
        });

    QObject::connect(
        minus, &QPushButton::clicked,
        &dialog, [&]() {
            volume->setValue(volume->value() - 5);
        });

    QObject::connect(
        plus, &QPushButton::clicked,
        &dialog, [&]() {
            volume->setValue(volume->value() + 5);
        });

    QObject::connect(
        saveVolume, &QPushButton::clicked,
        &dialog, [&]() {

        QString name = selectedName();

        if (name.isEmpty())
            return;

        action(
            {"set-sink-volume", name,
             QString::number(volume->value()) + "%"},
            PirateUi::text("Głośność została ustawiona."));
    });

    QObject::connect(
        setDefault, &QPushButton::clicked,
        &dialog, [&]() {

        QString name = selectedName();

        if (name.isEmpty())
            return;

        action(
            {"set-default-sink", name},
            PirateUi::text("Zmieniono domyślne wyjście audio."));
    });

    QObject::connect(
        mute, &QPushButton::clicked,
        &dialog, [&]() {

        QString name = selectedName();

        if (name.isEmpty())
            return;

        action(
            {"set-sink-mute", name, "toggle"},
            PirateUi::text("Zmieniono stan wyciszenia."));
    });

    QObject::connect(
        test, &QPushButton::clicked,
        &dialog, [&]() {

        QString name = selectedName();

        if (name.isEmpty() ||
            player.state() != QProcess::NotRunning)
            return;

        if (selected().value("mute").toBool()) {
            status->setText(
                PirateUi::text("Najpierw wyłącz wyciszenie."));
            return;
        }

        QString file = QDir::homePath() +
            "/.local/share/pirate-box/audio-test.wav";
        const QFileInfo testFile(file);
        if (!testFile.isFile() || !testFile.isReadable()) {
            status->setText(PirateUi::text("Brak dostępnego pliku testu stereo. Nie odtworzono dźwięku."));
            return;
        }

        testing = true;
        updateControls();

        status->setText(
            PirateUi::text("Test stereo: lewy, następnie prawy kanał."));

        player.start(
            "/usr/bin/paplay",
            {"--device=" + name,
             "--volume=16384", file});

        testTimeout.start(8000);
    });

    QObject::connect(
        &player, &QProcess::finished,
        &dialog,
        [&](int code, QProcess::ExitStatus exitStatus) {

        testTimeout.stop();
        testing = false;

        bool ok = code == 0 &&
            exitStatus == QProcess::NormalExit;

        status->setText(ok
            ? PirateUi::text("Test dźwięku zakończony.")
            : PirateUi::text("Test nieudany: ") +
              QString::fromUtf8(
                  player.readAllStandardError()));

        updateControls();
    });

    QObject::connect(
        &player, &QProcess::errorOccurred,
        &dialog, [&](QProcess::ProcessError error) {

        if (error == QProcess::FailedToStart) {
            testTimeout.stop();
            testing = false;

            status->setText(
                PirateUi::text("Nie można uruchomić paplay."));

            updateControls();
        }
    });

    QObject::connect(
        &testTimeout, &QTimer::timeout,
        &dialog, [&]() {
            if (player.state() != QProcess::NotRunning)
                player.kill();
        });

    QObject::connect(
        refresh, &QPushButton::clicked,
        &dialog, reload);

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    reload();

    devices->setFocus();

    dialog.exec();

    QObject::disconnect(
        &player, nullptr, &dialog, nullptr);

    testTimeout.stop();

    if (player.state() != QProcess::NotRunning) {
        player.kill();
        player.waitForFinished(1000);
    }
}

}
