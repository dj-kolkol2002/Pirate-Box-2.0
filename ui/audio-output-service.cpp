#include "audio-output-service.h"
#include "i18n.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <algorithm>
#include <cmath>
#include <utility>

namespace PirateAudioOutput {
namespace {
ServiceFactory factory;
}

QVector<Output> parseOutputs(const QByteArray &json, bool *ok)
{
    const auto document = QJsonDocument::fromJson(json);
    if (ok) *ok = document.isArray();
    QVector<Output> outputs;
    if (!document.isArray()) return outputs;
    for (const auto &item : document.array()) {
        const auto object = item.toObject();
        Output output;
        output.name = object.value("name").toString();
        if (output.name.isEmpty() || std::any_of(outputs.cbegin(), outputs.cend(),
                [&](const Output &o) { return o.name == output.name; })) continue;
        output.description = object.value("description").toString().simplified();
        if (output.description.isEmpty()) output.description = output.name;
        output.muted = object.value("mute").toBool();
        output.state = object.value("state").toString();
        output.sampleSpec = object.value("sample_specification").toString();
        const auto properties = object.value("properties").toObject();
        const QString bus = properties.value("device.bus").toString();
        const QString form = properties.value("device.form_factor").toString();
        output.kind = bus == "bluetooth" || output.name.startsWith("bluez_") ? "Bluetooth"
            : bus == "usb" ? "USB" : output.name.contains("hdmi", Qt::CaseInsensitive) ? "HDMI"
            : PirateUi::text("Wyjście audio");
        output.icon = output.kind == "Bluetooth" ? "bluetooth"
            : output.kind == "HDMI" ? "display"
            : form == "headphone" || form == "headset" ? "headphones" : "audio";
        double sum = 0;
        const auto channels = object.value("volume").toObject();
        for (auto channel = channels.begin(); channel != channels.end(); ++channel) {
            const auto raw = channel.value().toObject().value("value");
            if (!raw.isDouble() || !std::isfinite(raw.toDouble()) ||
                raw.toDouble() < 0 || raw.toDouble() > 65536.0 * 100) continue;
            sum += raw.toDouble() * 100.0 / 65536.0;
            ++output.channels;
        }
        if (output.channels) output.volume = qRound(sum / output.channels);
        outputs.append(output);
    }
    return outputs;
}

QStringList actionArguments(Action action, const QString &name, int volume)
{
    switch (action) {
    case Action::SetDefault: return {"set-default-sink", name};
    case Action::SetVolume: return {"set-sink-volume", name, QString::number(std::clamp(volume, 0, 100)) + "%"};
    case Action::ToggleMute: return {"set-sink-mute", name, "toggle"};
    case Action::TestStereo:
    case Action::StopTest: return {};
    }
    return {};
}

QStringList testArguments(const QString &name, const QString &file)
{
    return {"--device=" + name, "--volume=16384", file};
}

PulseService::PulseService(QObject *parent) : Service(parent)
{
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("LC_ALL", "C");
    m_command.setProcessEnvironment(environment);
    m_command.setProcessChannelMode(QProcess::SeparateChannels);
    m_player.setProcessEnvironment(environment);
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(4000);
    m_testTimeout.setSingleShot(true);
    m_testTimeout.setInterval(8000);
    connect(&m_command, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        finishCommand(!m_timedOut && code == 0 && status == QProcess::NormalExit);
    });
    connect(&m_command, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) finishCommand(false);
    });
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        m_timedOut = true;
        m_command.kill();
    });
    connect(&m_player, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        finishTest(code == 0 && status == QProcess::NormalExit);
    });
    connect(&m_player, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) finishTest(false, PirateUi::text("Nie można uruchomić paplay."));
    });
    connect(&m_testTimeout, &QTimer::timeout, this, [this] { m_player.kill(); });
}

PulseService::~PulseService()
{
    disconnect(&m_command, nullptr, this, nullptr);
    disconnect(&m_player, nullptr, this, nullptr);
    for (QProcess *process : {&m_command, &m_player}) {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished(1000);
        }
    }
}

void PulseService::run(const QStringList &arguments, Completion completion)
{
    m_completion = std::move(completion);
    m_timedOut = false;
    m_timeout.start();
    m_command.start("/usr/bin/pactl", arguments);
}

void PulseService::finishCommand(bool success)
{
    m_timeout.stop();
    const auto output = m_command.readAllStandardOutput();
    m_command.readAllStandardError(); // Do not display server diagnostics/device identifiers.
    auto completion = std::move(m_completion);
    m_completion = {};
    if (completion && !m_closing) completion(success, output);
}

void PulseService::load(const QString &successMessage)
{
    m_state.busy = true;
    emit changed();
    run({"--format=json", "list", "sinks"}, [this, successMessage](bool success, const QByteArray &data) {
        bool valid = false;
        auto outputs = parseOutputs(data, &valid);
        if (!success || !valid) {
            m_state = {};
            m_state.problem = PirateUi::text("Nie można odczytać wyjść audio. Sprawdź dostępność serwera dźwięku.");
            emit changed();
            return;
        }
        m_state.outputs = outputs;
        m_state.available = true;
        m_state.problem.clear();
        run({"get-default-sink"}, [this, successMessage](bool success, const QByteArray &data) {
            m_state.defaultOutput = success ? QString::fromUtf8(data).trimmed() : QString();
            m_state.busy = false;
            emit changed();
            if (!success) emit message(PirateUi::text("Nie ustalono domyślnego wyjścia. Możesz odświeżyć listę."), true);
            else if (!successMessage.isEmpty()) emit message(successMessage, false);
        });
    });
}

void PulseService::refresh()
{
    if (!m_closing && !m_state.busy && !m_state.testing) load();
}

void PulseService::request(Action action, const QString &name, int volume)
{
    if (m_closing) return;
    if (action == Action::StopTest) {
        if (m_state.testing) {
            m_testStopped = true;
            m_player.kill();
        }
        return;
    }
    if (m_state.busy || m_state.testing) {
        emit message(PirateUi::text("Poczekaj na zakończenie bieżącej operacji."), true);
        return;
    }
    const auto output = std::find_if(m_state.outputs.cbegin(), m_state.outputs.cend(),
                                    [&](const Output &o) { return o.name == name; });
    if (!m_state.available || output == m_state.outputs.cend()) {
        emit message(PirateUi::text("Wyjście jest już niedostępne. Odśwież listę."), true);
        return;
    }
    if (action == Action::TestStereo) {
        if (output->muted) { emit message(PirateUi::text("Najpierw wyłącz wyciszenie."), true); return; }
        const QString file = QDir::homePath() + "/.local/share/pirate-box/audio-test.wav";
        if (!QFileInfo::exists(file)) {
            emit message(PirateUi::text("Brak istniejącego pliku testu stereo. Nie odtworzono dźwięku."), true);
            return;
        }
        m_state.testing = true;
        m_testStopped = false;
        emit changed();
        emit message(PirateUi::text("Test stereo: lewy, następnie prawy kanał."), false);
        m_testTimeout.start();
        m_player.start("/usr/bin/paplay", testArguments(name, file));
        return;
    }
    m_state.busy = true;
    emit changed();
    emit message(PirateUi::text("Trwa stosowanie ustawień dźwięku…"), false);
    run(actionArguments(action, name, volume), [this, action](bool success, const QByteArray &) {
        if (!success) {
            m_state.busy = false;
            emit changed();
            emit message(PirateUi::text("Nie udało się zastosować ustawienia. Sprawdź urządzenie i odśwież listę."), true);
            return;
        }
        load(action == Action::SetDefault ? PirateUi::text("Zmieniono domyślne wyjście audio.")
            : action == Action::SetVolume ? PirateUi::text("Głośność została ustawiona.") : PirateUi::text("Zmieniono stan wyciszenia."));
    });
}

void PulseService::finishTest(bool success, const QString &error)
{
    if (!m_state.testing) return;
    m_testTimeout.stop();
    m_state.testing = false;
    if (m_closing) return;
    emit changed();
    emit message(m_testStopped ? PirateUi::text("Test dźwięku zatrzymany.")
        : success ? PirateUi::text("Test dźwięku zakończony.")
        : error.isEmpty() ? PirateUi::text("Test dźwięku nie powiódł się lub przekroczył limit czasu.") : error,
        !m_testStopped && !success);
}

void PulseService::shutdown()
{
    m_closing = true;
    m_completion = {};
    m_timeout.stop();
    m_testTimeout.stop();
    if (m_command.state() != QProcess::NotRunning) m_command.kill();
    if (m_player.state() != QProcess::NotRunning) m_player.kill();
    deleteLater();
}

void setServiceFactory(ServiceFactory value) { factory = std::move(value); }
Service *createService(QObject *parent) { return factory ? factory(parent) : new PulseService(parent); }

} // namespace PirateAudioOutput
