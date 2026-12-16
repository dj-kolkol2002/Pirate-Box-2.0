#pragma once

#include "../ui/audio-output-service.h"
#include <algorithm>

class FakeAudioOutput final : public PirateAudioOutput::Service {
public:
    using Action = PirateAudioOutput::Action;
    explicit FakeAudioOutput(QObject *parent = nullptr) : Service(parent) {
        state.available = true;
        state.defaultOutput = "alsa_output.hdmi";
        state.outputs = {
            {"alsa_output.hdmi", "Telewizor w salonie", "HDMI", "display", "RUNNING", "s16le 2ch 48000Hz", 45, 2, false},
            {"alsa_output.usb", "Głośniki USB", "USB", "audio", "SUSPENDED", "s16le 2ch 48000Hz", 30, 2, false},
            {"bluez_output.test", "Słuchawki bezprzewodowe", "Bluetooth", "bluetooth", "IDLE", "s16le 2ch 44100Hz", 60, 2, false}
        };
    }
    PirateAudioOutput::Snapshot snapshot() const override { return state; }
    void refresh() override { ++refreshes; emit changed(); }
    void request(Action action, const QString &name, int volume = 0) override {
        calls.append({action, name, volume});
        if (defer) {
            state.busy = true;
            emit changed();
            return;
        }
        apply(action, name, volume);
    }
    void apply(Action action, const QString &name, int volume = 0) {
        state.busy = false;
        if (action == Action::StopTest) state.testing = false;
        for (auto &output : state.outputs) {
            if (output.name != name) continue;
            if (action == Action::SetDefault) state.defaultOutput = name;
            if (action == Action::SetVolume) output.volume = std::clamp(volume, 0, 100);
            if (action == Action::ToggleMute) output.muted = !output.muted;
            if (action == Action::TestStereo) state.testing = true;
        }
        emit changed();
        emit message("Operacja testowa zakończona.", false);
    }
    void shutdown() override {
        state.testing = false;
        deleteLater();
    }
    struct Call { Action action; QString name; int volume; };
    PirateAudioOutput::Snapshot state;
    QVector<Call> calls;
    int refreshes = 0;
    bool defer = false;
};
