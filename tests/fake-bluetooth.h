#pragma once

#include "../ui/bluetooth-service.h"
#include <algorithm>

class FakeBluetooth final : public PirateBluetooth::Service {
public:
    using Action = PirateBluetooth::Action;
    explicit FakeBluetooth(QObject *parent = nullptr) : Service(parent) {
        state.available = true;
        state.adapters.append({"/org/bluez/hci0", "Raspberry Pi", true, false});
        state.devices.append({"/org/bluez/hci0/dev_TEST_1", "/org/bluez/hci0",
                              "Słuchawki salon", "00:00:00:00:00:01", "audio-headphones", true, true, true, 82});
        state.devices.append({"/org/bluez/hci0/dev_TEST_2", "/org/bluez/hci0",
                              "Kontroler", "00:00:00:00:00:02", "input-gaming", true, false, false, -1});
        state.devices.append({"/org/bluez/hci0/dev_TEST_3", "/org/bluez/hci0",
                              "Głośnik przenośny", "00:00:00:00:00:03", "audio-card", false, false, false, -1});
    }
    PirateBluetooth::Snapshot snapshot() const override { return state; }
    void refresh() override { ++refreshes; emit changed(); }
    void request(Action action, const QString &path) override {
        calls.append({action, path});
        if (defer) {
            state.busy = true;
            emit changed();
            return;
        }
        apply(action, path);
    }
    void apply(Action action, const QString &path) {
        state.busy = false;
        for (auto &adapter : state.adapters) {
            if (adapter.path != path) continue;
            if (action == Action::PowerOn) adapter.powered = true;
            if (action == Action::PowerOff) {
                adapter.powered = false;
                state.scanningAdapter.clear();
                for (auto &device : state.devices)
                    if (device.adapter == path) device.connected = false;
            }
            if (action == Action::Discover) state.scanningAdapter = path;
            if (action == Action::StopDiscovery) state.scanningAdapter.clear();
        }
        for (auto &device : state.devices) {
            if (device.path != path) continue;
            if (action == Action::Pair) device.paired = true;
            if (action == Action::Connect) device.connected = true;
            if (action == Action::Disconnect) device.connected = false;
            if (action == Action::Trust) device.trusted = true;
            if (action == Action::Untrust) device.trusted = false;
        }
        if (action == Action::Forget)
            state.devices.erase(std::remove_if(state.devices.begin(), state.devices.end(),
                                [&](const auto &device) { return device.path == path; }), state.devices.end());
        emit changed();
        emit message("Operacja testowa zakończona.", false);
    }
    void shutdown() override {
        state.scanningAdapter.clear();
        deleteLater();
    }
    PirateBluetooth::Snapshot state;
    QVector<QPair<Action, QString>> calls;
    int refreshes = 0;
    bool defer = false;
};
