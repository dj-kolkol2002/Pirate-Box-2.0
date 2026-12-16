#include "bluetooth-service.h"
#include "i18n.h"
#include <QDBusError>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QUuid>
#include <algorithm>

namespace PirateBluetooth {
namespace {
const QString bluez = QStringLiteral("org.bluez");
const QString adapterInterface = QStringLiteral("org.bluez.Adapter1");
const QString deviceInterface = QStringLiteral("org.bluez.Device1");
ServiceFactory factory;

QVariant property(const QVariantMap &properties, const QString &key)
{
    const QVariant result = properties.value(key);
    return result.metaType() == QMetaType::fromType<QDBusVariant>()
        ? result.value<QDBusVariant>().variant() : result;
}

QDBusMessage method(const QString &path, const QString &interface, const QString &name)
{
    return QDBusMessage::createMethodCall(bluez, path, interface, name);
}

QString completedText(Action action)
{
    switch (action) {
    case Action::PowerOn: return PirateUi::text("Bluetooth włączony.");
    case Action::PowerOff: return PirateUi::text("Bluetooth wyłączony.");
    case Action::Discover: return PirateUi::text("Wyszukiwanie urządzeń — maksymalnie 20 sekund.");
    case Action::StopDiscovery: return PirateUi::text("Wyszukiwanie zakończone.");
    case Action::Pair: return PirateUi::text("Urządzenie sparowane. Możesz teraz wybrać Połącz.");
    case Action::Connect: return PirateUi::text("Urządzenie połączone.");
    case Action::Disconnect: return PirateUi::text("Urządzenie rozłączone.");
    case Action::Trust: return PirateUi::text("Urządzenie oznaczono jako zaufane.");
    case Action::Untrust: return PirateUi::text("Cofnięto zaufanie do urządzenia.");
    case Action::Forget: return PirateUi::text("Usunięto zapisane urządzenie.");
    }
    return {};
}
}

QString deviceName(const Device &device)
{
    const QString name = device.name.simplified();
    return name.isEmpty() ? (device.address.isEmpty() ? QString(PirateUi::text("Urządzenie Bluetooth")) : device.address) : name;
}

QString deviceIcon(const Device &device)
{
    if (device.icon.contains("audio") || device.icon.contains("headset"))
        return "headphones";
    if (device.icon.contains("keyboard") || device.icon.contains("mouse"))
        return "keyboard";
    if (device.icon.contains("gaming") || device.icon.contains("joystick"))
        return "game";
    if (device.icon.contains("computer")) return "display";
    return "bluetooth";
}

Snapshot parseObjects(const Objects &objects)
{
    Snapshot result;
    result.available = true;
    for (auto object = objects.cbegin(); object != objects.cend(); ++object) {
        const auto &interfaces = object.value();
        if (interfaces.contains(adapterInterface)) {
            const auto &p = interfaces[adapterInterface];
            QString name = property(p, "Alias").toString().simplified();
            if (name.isEmpty()) name = property(p, "Name").toString().simplified();
            result.adapters.append({object.key().path(), name.isEmpty() ? QString(PirateUi::text("Adapter Bluetooth")) : name,
                                   property(p, "Powered").toBool(), property(p, "Discovering").toBool()});
        }
        if (interfaces.contains(deviceInterface)) {
            const auto &p = interfaces[deviceInterface];
            Device device;
            device.path = object.key().path();
            const QVariant adapter = property(p, "Adapter");
            device.adapter = adapter.canConvert<QDBusObjectPath>()
                ? adapter.value<QDBusObjectPath>().path() : adapter.toString();
            device.name = property(p, "Alias").toString();
            if (device.name.isEmpty()) device.name = property(p, "Name").toString();
            device.address = property(p, "Address").toString();
            device.icon = property(p, "Icon").toString();
            device.paired = property(p, "Paired").toBool();
            device.connected = property(p, "Connected").toBool();
            device.trusted = property(p, "Trusted").toBool();
            const auto battery = interfaces.value("org.bluez.Battery1");
            if (battery.contains("Percentage")) {
                bool ok = false;
                const int percentage = property(battery, "Percentage").toInt(&ok);
                if (ok && percentage >= 0 && percentage <= 100) device.battery = percentage;
            }
            result.devices.append(device);
        }
    }
    std::sort(result.adapters.begin(), result.adapters.end(),
              [](const Adapter &a, const Adapter &b) { return a.path < b.path; });
    std::sort(result.devices.begin(), result.devices.end(), [](const Device &a, const Device &b) {
        if (a.connected != b.connected) return a.connected;
        if (a.paired != b.paired) return a.paired;
        return QString::localeAwareCompare(deviceName(a), deviceName(b)) < 0;
    });
    return result;
}

QString errorText(const QString &name)
{
    if (name.endsWith("NotReady")) return PirateUi::text("Adapter jest wyłączony lub niegotowy.");
    if (name.endsWith("InProgress")) return PirateUi::text("Inna operacja Bluetooth jest jeszcze w toku.");
    if (name.endsWith("AuthenticationCanceled")) return PirateUi::text("Parowanie zostało anulowane.");
    if (name.endsWith("AuthenticationRejected")) return PirateUi::text("Urządzenie odrzuciło parowanie.");
    if (name.endsWith("AuthenticationTimeout")) return PirateUi::text("Upłynął czas na potwierdzenie parowania.");
    if (name.endsWith("AuthenticationFailed"))
        return PirateUi::text("Parowanie nie powiodło się. Sprawdź potwierdzenie na urządzeniu i systemowego agenta Bluetooth.");
    if (name.endsWith("NotAuthorized") || name.endsWith("AccessDenied"))
        return PirateUi::text("System nie zezwolił na tę operację Bluetooth.");
    if (name.endsWith("NoReply") || name.endsWith("Timeout")) return PirateUi::text("Urządzenie nie odpowiedziało na czas.");
    if (name.endsWith("ServiceUnknown") || name.endsWith("NameHasNoOwner"))
        return PirateUi::text("Usługa BlueZ jest niedostępna. Panel nie zmienia konfiguracji usług.");
    return PirateUi::text("Operacja Bluetooth nie powiodła się. Sprawdź zasilanie i dostępność urządzenia.");
}

QDBusMessage actionCall(Action action, const QString &path, const QString &adapterPath)
{
    switch (action) {
    case Action::PowerOn:
    case Action::PowerOff:
    case Action::Trust:
    case Action::Untrust: {
        const bool power = action == Action::PowerOn || action == Action::PowerOff;
        auto call = method(path, "org.freedesktop.DBus.Properties", "Set");
        call << (power ? adapterInterface : deviceInterface)
             << (power ? QString("Powered") : QString("Trusted"))
             << QVariant::fromValue(QDBusVariant(action == Action::PowerOn || action == Action::Trust));
        return call;
    }
    case Action::Discover: return method(path, adapterInterface, "StartDiscovery");
    case Action::StopDiscovery: return method(path, adapterInterface, "StopDiscovery");
    case Action::Pair: return method(path, deviceInterface, "Pair");
    case Action::Connect: return method(path, deviceInterface, "Connect");
    case Action::Disconnect: return method(path, deviceInterface, "Disconnect");
    case Action::Forget: {
        auto call = method(adapterPath, adapterInterface, "RemoveDevice");
        call << QVariant::fromValue(QDBusObjectPath(path));
        return call;
    }
    }
    return {};
}

BluezService::BluezService(QObject *parent)
    : Service(parent),
      m_connectionName("pirate-bluetooth-" + QUuid::createUuid().toString(QUuid::WithoutBraces)),
      m_bus(QDBusConnection::connectToBus(QDBusConnection::SystemBus, m_connectionName))
{
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(180);
    connect(&m_refreshTimer, &QTimer::timeout, this, &BluezService::refresh);
    m_scanTimer.setSingleShot(true);
    m_scanTimer.setInterval(20000);
    connect(&m_scanTimer, &QTimer::timeout, this, [this] {
        if (!m_state.scanningAdapter.isEmpty()) {
            releaseDiscovery();
            emit changed();
            emit message(PirateUi::text("Wyszukiwanie zakończone."), false);
        }
    });
    m_bus.connect(bluez, "/", "org.freedesktop.DBus.ObjectManager", "InterfacesAdded",
                  this, SLOT(objectsAdded(QDBusObjectPath,PirateBluetooth::Interfaces)));
    m_bus.connect(bluez, "/", "org.freedesktop.DBus.ObjectManager", "InterfacesRemoved",
                  this, SLOT(objectsRemoved(QDBusObjectPath,QStringList)));
    m_bus.connect(bluez, QString(), "org.freedesktop.DBus.Properties", "PropertiesChanged",
                  this, SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
    auto *watcher = new QDBusServiceWatcher(bluez, m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &owner) {
        if (m_closing) return;
        if (owner.isEmpty()) {
            m_scanTimer.stop();
            m_state.scanningAdapter.clear();
            m_state.available = false;
            m_state.adapters.clear();
            m_state.devices.clear();
            m_state.problem = PirateUi::text("Usługa Bluetooth jest niedostępna.");
            emit changed();
        } else {
            scheduleRefresh();
        }
    });
}

BluezService::~BluezService()
{
    QDBusConnection::disconnectFromBus(m_connectionName);
}

void BluezService::scheduleRefresh()
{
    if (!m_closing && !m_refreshTimer.isActive()) m_refreshTimer.start();
}

void BluezService::objectsAdded(const QDBusObjectPath &, const Interfaces &) { scheduleRefresh(); }
void BluezService::objectsRemoved(const QDBusObjectPath &, const QStringList &) { scheduleRefresh(); }
void BluezService::propertiesChanged(const QString &interface, const QVariantMap &, const QStringList &)
{
    if (interface == adapterInterface || interface == deviceInterface || interface == "org.bluez.Battery1")
        scheduleRefresh();
}

void BluezService::refresh()
{
    if (m_closing) return;
    if (m_refreshing) { m_refreshAgain = true; return; }
    m_refreshTimer.stop();
    m_refreshing = m_state.loading = true;
    emit changed();
    auto call = method("/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects");
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(call, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<Objects> reply = *watcher;
        m_refreshing = m_state.loading = false;
        if (!m_closing) {
            if (reply.isError()) {
                m_state.available = false;
                m_state.problem = errorText(reply.error().name());
                m_state.adapters.clear();
                m_state.devices.clear();
            } else {
                Snapshot updated = parseObjects(reply.value());
                updated.busy = m_state.busy;
                updated.scanningAdapter = m_state.scanningAdapter;
                if (!updated.scanningAdapter.isEmpty() &&
                    std::none_of(updated.adapters.cbegin(), updated.adapters.cend(), [&](const Adapter &adapter) {
                        return adapter.path == updated.scanningAdapter && adapter.powered;
                    })) {
                    updated.scanningAdapter.clear();
                    m_scanTimer.stop();
                }
                m_state = updated;
            }
            emit changed();
        }
        watcher->deleteLater();
        if (m_refreshAgain && !m_closing) {
            m_refreshAgain = false;
            scheduleRefresh();
        }
        disposeIfIdle();
    });
}

void BluezService::request(Action action, const QString &path)
{
    if (m_closing) return;
    if (m_state.busy) { emit message(PirateUi::text("Poczekaj na zakończenie bieżącej operacji."), true); return; }
    const auto adapter = std::find_if(m_state.adapters.cbegin(), m_state.adapters.cend(),
                                    [&](const Adapter &a) { return a.path == path; });
    const auto device = std::find_if(m_state.devices.cbegin(), m_state.devices.cend(),
                                   [&](const Device &d) { return d.path == path; });
    const bool adapterAction = action == Action::PowerOn || action == Action::PowerOff ||
                               action == Action::Discover || action == Action::StopDiscovery;
    if (!m_state.available || (adapterAction ? adapter == m_state.adapters.cend() : device == m_state.devices.cend())) {
        emit message(PirateUi::text("Urządzenie jest już niedostępne. Odśwież listę."), true);
        return;
    }
    if (adapterAction && action == Action::StopDiscovery && m_state.scanningAdapter != path) {
        emit message(PirateUi::text("Ten panel nie uruchomił wyszukiwania na tym adapterze."), true);
        return;
    }
    if (!adapterAction) {
        const auto owner = std::find_if(m_state.adapters.cbegin(), m_state.adapters.cend(),
                                       [&](const Adapter &a) { return a.path == device->adapter; });
        if (owner == m_state.adapters.cend() || !owner->powered) {
            emit message(PirateUi::text("Najpierw włącz adapter Bluetooth."), true);
            return;
        }
    }
    if (action == Action::Discover) {
        if (!adapter->powered) { emit message(PirateUi::text("Najpierw włącz Bluetooth."), true); return; }
        if (!m_state.scanningAdapter.isEmpty()) {
            emit message(PirateUi::text("Zakończ poprzednie wyszukiwanie przed zmianą adaptera."), true); return;
        }
    }
    send(action, path, actionCall(action, path, adapterAction ? QString() : device->adapter));
}

void BluezService::send(Action action, const QString &path, const QDBusMessage &call)
{
    m_state.busy = true;
    if (action == Action::Pair) m_pairingPath = path;
    emit changed();
    emit message(action == Action::Pair
        ? PirateUi::text("Trwa parowanie. Jeśli system poprosi o potwierdzenie, wykonaj je na urządzeniu.")
        : PirateUi::text("Trwa wykonywanie operacji Bluetooth…"), false);
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(call, action == Action::Pair ? 90000 : 25000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, action, path] {
        const QDBusPendingReply<> reply = *watcher;
        m_state.busy = false;
        m_pairingPath.clear();
        if (!reply.isError()) {
            if (action == Action::Discover) {
                m_state.scanningAdapter = path;
                if (!m_closing) m_scanTimer.start();
            } else if (action == Action::StopDiscovery) {
                m_state.scanningAdapter.clear();
                m_scanTimer.stop();
            } else if (action == Action::PowerOff && m_state.scanningAdapter == path) {
                releaseDiscovery();
            }
        }
        watcher->deleteLater();
        if (m_closing) {
            releaseDiscovery();
            disposeIfIdle();
        } else {
            emit changed();
            emit message(reply.isError() ? errorText(reply.error().name()) : completedText(action), reply.isError());
            refresh();
        }
    });
}

void BluezService::releaseDiscovery()
{
    m_scanTimer.stop();
    if (m_state.scanningAdapter.isEmpty()) return;
    // Stop only the discovery session acquired by this D-Bus client.
    m_bus.asyncCall(method(m_state.scanningAdapter, adapterInterface, "StopDiscovery"), 5000);
    m_state.scanningAdapter.clear();
}

void BluezService::shutdown()
{
    m_closing = true;
    m_refreshTimer.stop();
    releaseDiscovery();
    if (!m_pairingPath.isEmpty())
        m_bus.asyncCall(method(m_pairingPath, deviceInterface, "CancelPairing"), 5000);
    // A dedicated connection makes discovery ownership local to this panel.
    // Disconnecting releases its BlueZ client resources even if StopDiscovery
    // cannot reply; other applications' D-Bus/discovery sessions are untouched.
    QDBusConnection::disconnectFromBus(m_connectionName);
    disposeIfIdle();
}

void BluezService::disposeIfIdle()
{
    if (m_closing && !m_state.busy && !m_refreshing) deleteLater();
}

void setServiceFactory(ServiceFactory value) { factory = std::move(value); }
Service *createService(QObject *parent) { return factory ? factory(parent) : new BluezService(parent); }

} // namespace PirateBluetooth
