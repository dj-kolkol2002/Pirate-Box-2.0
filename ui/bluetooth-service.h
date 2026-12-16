#pragma once

#include <QObject>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QTimer>
#include <QVariantMap>
#include <QVector>
#include <functional>

namespace PirateBluetooth {

struct Adapter {
    QString path, name;
    bool powered = false;
    bool discovering = false;
};

struct Device {
    QString path, adapter, name, address, icon;
    bool paired = false;
    bool connected = false;
    bool trusted = false;
    int battery = -1;
};

struct Snapshot {
    bool available = false;
    bool loading = false;
    bool busy = false;
    QString problem;
    QString scanningAdapter;
    QVector<Adapter> adapters;
    QVector<Device> devices;
};

enum class Action {
    PowerOn, PowerOff, Discover, StopDiscovery, Pair, Connect, Disconnect,
    Trust, Untrust, Forget
};
QDBusMessage actionCall(Action action, const QString &path, const QString &adapterPath = {});

using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;
Snapshot parseObjects(const Objects &objects);
QString deviceIcon(const Device &device);
QString deviceName(const Device &device);
QString errorText(const QString &errorName);

class Service : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual Snapshot snapshot() const = 0;
    virtual void refresh() = 0;
    virtual void request(Action action, const QString &path) = 0;
    // Called by open() after the dialog exits. Releases only this client's
    // discovery/pairing session, then disposes of the service asynchronously.
    virtual void shutdown() = 0;
signals:
    void changed();
    void message(const QString &text, bool error);
};

class BluezService final : public Service {
    Q_OBJECT
public:
    explicit BluezService(QObject *parent = nullptr);
    ~BluezService() override;
    Snapshot snapshot() const override { return m_state; }
    void refresh() override;
    void request(Action action, const QString &path) override;
    void shutdown() override;
private slots:
    void objectsAdded(const QDBusObjectPath &, const PirateBluetooth::Interfaces &);
    void objectsRemoved(const QDBusObjectPath &, const QStringList &);
    void propertiesChanged(const QString &, const QVariantMap &, const QStringList &);
private:
    void scheduleRefresh();
    void releaseDiscovery();
    void disposeIfIdle();
    void send(Action action, const QString &path, const QDBusMessage &call);
    QString m_connectionName;
    QDBusConnection m_bus;
    Snapshot m_state;
    QTimer m_refreshTimer, m_scanTimer;
    bool m_refreshing = false;
    bool m_refreshAgain = false;
    bool m_closing = false;
    QString m_pairingPath;
};

// Dependency injection for isolated UI tests/previews; empty means real BlueZ.
using ServiceFactory = std::function<Service *(QObject *)>;
void setServiceFactory(ServiceFactory factory);
Service *createService(QObject *parent);

} // namespace PirateBluetooth

Q_DECLARE_METATYPE(PirateBluetooth::Interfaces)
Q_DECLARE_METATYPE(PirateBluetooth::Objects)
