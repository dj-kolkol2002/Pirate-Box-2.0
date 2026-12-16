#include "bluetooth-panel.h"
#include <QPointer>
#include <QScrollBar>
#include <QSignalBlocker>
#include <algorithm>

namespace PirateBluetooth {
namespace {
QPushButton *button(const QString &text, const char *name, QWidget *parent, const char *role = "")
{
    auto *result = new QPushButton(text, parent);
    result->setObjectName(name);
    result->setAccessibleName(text);
    result->setAutoDefault(false);
    if (*role) result->setProperty("uiRole", role);
    return result;
}

QFrame *card(QWidget *parent)
{
    auto *result = new QFrame(parent);
    result->setProperty("uiRole", "bluetoothCard");
    return result;
}
}

Dialog::Dialog(Service &service, QWidget *parent) : QDialog(parent), m_service(service)
{
    using namespace PirateUi;
    setObjectName("bluetoothPanel");
    setWindowTitle("Pirate-Box — Bluetooth");
    auto *layout = dialogLayout(*this, "bluetooth");
    layout->addWidget(label("Bluetooth", "heading", this));
    layout->addWidget(label(PirateUi::text("Słuchawki, piloty i kontrolery — wszystko w jednym miejscu."), "muted", this));

    auto *summary = card(this);
    auto *summaryRow = new QHBoxLayout(summary);
    summaryRow->setContentsMargins(px(24), px(20), px(24), px(20));
    summaryRow->setSpacing(px(20));
    auto *symbol = new QLabel(summary);
    symbol->setProperty("uiIcon", "bluetooth");
    symbol->setPixmap(icon("bluetooth").pixmap(QSize(px(28), px(28))));
    summaryRow->addWidget(symbol);
    auto *adapterInfo = new QVBoxLayout;
    m_radio = label(PirateUi::text("Odczytywanie stanu…"), "sectionTitle", summary);
    m_radio->setObjectName("bluetoothRadioStatus");
    m_adapters = new QComboBox(summary);
    m_adapters->setObjectName("bluetoothAdapters");
    m_adapters->setAccessibleName(PirateUi::text("Adapter Bluetooth"));
    adapterInfo->addWidget(m_radio);
    adapterInfo->addWidget(m_adapters);
    summaryRow->addLayout(adapterInfo, 1);
    m_power = button(PirateUi::text("Włącz Bluetooth"), "bluetoothPower", summary);
    m_scan = button(PirateUi::text("Wyszukaj urządzenia"), "bluetoothScan", summary, "primary");
    m_refresh = button(PirateUi::text("Odśwież"), "bluetoothRefresh", summary);
    summaryRow->addWidget(m_power);
    summaryRow->addWidget(m_scan);
    summaryRow->addWidget(m_refresh);
    layout->addWidget(summary);

    auto *body = new QHBoxLayout;
    body->setSpacing(px(24));
    auto *left = new QVBoxLayout;
    left->setSpacing(px(12));
    m_count = label(PirateUi::text("Twoje urządzenia"), "sectionTitle", this);
    left->addWidget(m_count);
    m_devices = new QListWidget(this);
    m_devices->setObjectName("bluetoothDevices");
    m_devices->setAccessibleName(PirateUi::text("Urządzenia Bluetooth"));
    m_devices->setIconSize(QSize(px(32), px(32)));
    m_devices->setMinimumHeight(px(320));
    m_devices->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_devices->setTextElideMode(Qt::ElideRight);
    left->addWidget(m_devices, 1);
    m_empty = label(PirateUi::text("Brak urządzeń. Włącz Bluetooth i wybierz Wyszukaj urządzenia."), "muted", this);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setMinimumHeight(px(320));
    left->addWidget(m_empty, 1);
    body->addLayout(left, 2);

    auto *detailsCard = card(this);
    auto *detailLayout = new QVBoxLayout(detailsCard);
    detailLayout->setContentsMargins(px(24), px(20), px(24), px(20));
    m_details = new QStackedWidget(detailsCard);
    auto *devicePage = new QWidget;
    auto *deviceLayout = new QVBoxLayout(devicePage);
    deviceLayout->setContentsMargins(0, 0, 0, 0);
    deviceLayout->setSpacing(px(12));
    auto *identity = new QHBoxLayout;
    identity->setSpacing(px(16));
    m_symbol = new QLabel(devicePage);
    m_symbol->setFixedSize(px(56), px(56));
    m_name = label(PirateUi::text("Wybierz urządzenie"), "sectionTitle", devicePage);
    m_name->setObjectName("bluetoothDeviceTitle");
    identity->addWidget(m_symbol);
    identity->addWidget(m_name, 1);
    deviceLayout->addLayout(identity);
    auto *properties = new QGridLayout;
    properties->setHorizontalSpacing(px(24));
    properties->setVerticalSpacing(px(8));
    auto field = [&](int row, const QString &name, const char *id) {
        properties->addWidget(label(name, "muted", devicePage), row, 0);
        auto *value = label("—", "body", devicePage);
        value->setObjectName(id);
        properties->addWidget(value, row, 1);
        return value;
    };
    m_connection = field(0, PirateUi::text("Połączenie"), "bluetoothConnection");
    m_pairing = field(1, PirateUi::text("Parowanie"), "bluetoothPairing");
    m_trusted = field(2, PirateUi::text("Zaufanie"), "bluetoothTrusted");
    m_address = field(3, PirateUi::text("Adres urządzenia"), "bluetoothAddress");
    properties->setColumnStretch(1, 1);
    deviceLayout->addLayout(properties);
    m_batteryText = label(PirateUi::text("Poziom baterii"), "muted", devicePage);
    m_battery = new QProgressBar(devicePage);
    m_battery->setRange(0, 100);
    m_battery->setTextVisible(false);
    m_battery->setAccessibleName(PirateUi::text("Poziom baterii urządzenia"));
    deviceLayout->addWidget(m_batteryText);
    deviceLayout->addWidget(m_battery);
    deviceLayout->addStretch();
    auto *primary = new QHBoxLayout;
    primary->setSpacing(px(12));
    m_pair = button(PirateUi::text("Sparuj urządzenie"), "bluetoothPair", devicePage, "primary");
    m_connect = button(PirateUi::text("Połącz"), "bluetoothConnect", devicePage, "primary");
    m_pair->setProperty("focusLeft", "bluetoothDevices");
    m_connect->setProperty("focusLeft", "bluetoothDevices");
    primary->addWidget(m_pair, 1);
    primary->addWidget(m_connect, 1);
    deviceLayout->addLayout(primary);
    auto *secondary = new QHBoxLayout;
    secondary->setSpacing(px(12));
    m_trust = button(PirateUi::text("Zaufaj urządzeniu"), "bluetoothTrust", devicePage);
    m_trust->setProperty("focusLeft", "bluetoothDevices");
    m_forget = button(PirateUi::text("Zapomnij"), "bluetoothForget", devicePage, "danger");
    secondary->addWidget(m_trust, 1);
    secondary->addWidget(m_forget, 1);
    deviceLayout->addLayout(secondary);
    deviceLayout->addWidget(label(
        PirateUi::text("Parowanie może wymagać potwierdzenia przez systemowego agenta Bluetooth. Panel nie pobiera ani nie zapisuje PIN-ów."),
        "muted", devicePage));
    m_details->addWidget(devicePage);

    auto *confirmation = new QWidget;
    auto *confirmationLayout = new QVBoxLayout(confirmation);
    confirmationLayout->setContentsMargins(0, 0, 0, 0);
    confirmationLayout->setSpacing(px(24));
    confirmationLayout->addStretch();
    m_confirmTitle = label({}, "heading", confirmation);
    m_confirmText = label({}, "body", confirmation);
    m_confirmTitle->setObjectName("bluetoothConfirmTitle");
    m_confirmText->setObjectName("bluetoothConfirmText");
    confirmationLayout->addWidget(m_confirmTitle);
    confirmationLayout->addWidget(m_confirmText);
    auto *choices = new QHBoxLayout;
    choices->setSpacing(px(16));
    m_confirmCancel = button(PirateUi::text("Anuluj"), "bluetoothConfirmCancel", confirmation, "primary");
    m_confirmAccept = button(PirateUi::text("Potwierdź"), "bluetoothConfirmAccept", confirmation, "danger");
    choices->addWidget(m_confirmCancel, 1);
    choices->addWidget(m_confirmAccept, 1);
    confirmationLayout->addLayout(choices);
    confirmationLayout->addStretch();
    m_details->addWidget(confirmation);
    detailLayout->addWidget(m_details);
    body->addWidget(detailsCard, 3);
    layout->addLayout(body, 1);

    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 0);
    m_progress->setTextVisible(false);
    m_progress->setAccessibleName(PirateUi::text("Operacja Bluetooth w toku"));
    layout->addWidget(m_progress);
    m_status = label(PirateUi::text("Odczytywanie Bluetooth…"), "status", this);
    m_status->setObjectName("bluetoothStatus");
    layout->addWidget(m_status);

    connect(&m_service, &Service::changed, this, [this] { render(); });
    connect(&m_service, &Service::message, this, [this](const QString &text, bool error) {
        m_lastMessage = text;
        m_messageError = error;
        setStatus(text, error);
    });
    connect(m_adapters, &QComboBox::currentIndexChanged, this, [this] {
        m_adapterPath = m_adapters->currentData().toString();
        render();
    });
    connect(m_devices, &QListWidget::currentRowChanged, this, [this] { renderDetails(); });
    connect(m_refresh, &QPushButton::clicked, &m_service, &Service::refresh);
    connect(m_power, &QPushButton::clicked, this, [this] {
        const auto adapter = selectedAdapter();
        if (!adapter) return;
        if (adapter->powered)
            confirm(Action::PowerOff, adapter->path, PirateUi::text("Wyłączyć Bluetooth?"),
                    PirateUi::text("Wszystkie urządzenia zostaną rozłączone. Jeśli korzystasz z pilota Bluetooth, przygotuj klawiaturę lub mysz."));
        else m_service.request(Action::PowerOn, adapter->path);
    });
    connect(m_scan, &QPushButton::clicked, this, [this] {
        if (auto adapter = selectedAdapter())
            m_service.request(m_state.scanningAdapter.isEmpty() ? Action::Discover : Action::StopDiscovery, adapter->path);
    });
    connect(m_pair, &QPushButton::clicked, this, [this] {
        if (auto device = selectedDevice()) m_service.request(Action::Pair, device->path);
    });
    connect(m_connect, &QPushButton::clicked, this, [this] {
        if (auto device = selectedDevice()) {
            if (device->connected)
                confirm(Action::Disconnect, device->path, PirateUi::text("Rozłączyć urządzenie?"),
                        deviceName(*device) + PirateUi::text("\nJeśli to Twój pilot, do dalszej obsługi może być potrzebna klawiatura lub mysz."));
            else m_service.request(Action::Connect, device->path);
        }
    });
    connect(m_trust, &QPushButton::clicked, this, [this] {
        if (auto device = selectedDevice())
            m_service.request(device->trusted ? Action::Untrust : Action::Trust, device->path);
    });
    connect(m_forget, &QPushButton::clicked, this, [this] {
        if (auto device = selectedDevice())
            confirm(Action::Forget, device->path, PirateUi::text("Zapomnieć urządzenie?"),
                    deviceName(*device) + PirateUi::text("\nZapisane parowanie zostanie usunięte. Ponowne połączenie będzie wymagało sparowania."));
    });
    connect(m_confirmCancel, &QPushButton::clicked, this, [this] { cancelConfirmation(); });
    connect(m_confirmAccept, &QPushButton::clicked, this, [this] {
        if (!m_pending) return;
        const auto pending = *m_pending;
        cancelConfirmation();
        m_service.request(pending.action, pending.path);
    });
    render();
    m_service.refresh(); // Read only. Opening the panel never starts discovery.
}

QString Dialog::selectedPath() const
{
    const auto *item = m_devices->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

std::optional<Device> Dialog::selectedDevice() const
{
    const QString path = selectedPath();
    for (const auto &device : m_state.devices)
        if (device.path == path && device.adapter == m_adapterPath) return device;
    return {};
}

std::optional<Adapter> Dialog::selectedAdapter() const
{
    for (const auto &adapter : m_state.adapters)
        if (adapter.path == m_adapterPath) return adapter;
    return {};
}

void Dialog::render()
{
    using namespace PirateUi;
    m_state = m_service.snapshot();
    {
        const QSignalBlocker block(m_adapters);
        m_adapters->clear();
        for (const auto &adapter : m_state.adapters) m_adapters->addItem(adapter.name, adapter.path);
        int index = m_adapters->findData(m_adapterPath);
        if (index < 0 && !m_state.adapters.isEmpty()) index = 0;
        m_adapters->setCurrentIndex(index);
        m_adapterPath = m_adapters->currentData().toString();
    }
    const auto adapter = selectedAdapter();
    if (m_pending) {
        const bool stillExists = m_pending->action == Action::PowerOff
            ? bool(adapter) && adapter->path == m_pending->path
            : std::any_of(m_state.devices.cbegin(), m_state.devices.cend(),
                          [this](const Device &d) { return d.path == m_pending->path; });
        if (!stillExists || !m_state.available) {
            m_pending.reset();
            m_details->setCurrentIndex(0);
        }
    }
    const bool ready = m_state.available && bool(adapter);
    const bool powered = ready && adapter->powered;
    const bool idle = !m_state.busy && !m_pending;
    m_adapters->setVisible(m_state.adapters.size() > 1);
    m_adapters->setEnabled(idle && m_state.scanningAdapter.isEmpty());
    m_power->setEnabled(ready && idle);
    m_power->setText(powered ? PirateUi::text("Wyłącz Bluetooth") : PirateUi::text("Włącz Bluetooth"));
    m_scan->setText(m_state.scanningAdapter.isEmpty() ? PirateUi::text("Wyszukaj urządzenia") : PirateUi::text("Zakończ wyszukiwanie"));
    m_scan->setEnabled(powered && idle);
    m_refresh->setEnabled(!m_state.busy && !m_pending && !m_state.loading);
    m_devices->setEnabled(idle && ready);
    m_progress->setVisible(m_state.busy || !m_state.scanningAdapter.isEmpty());
    m_radio->setText(!m_state.available ? (m_state.loading ? PirateUi::text("Odczytywanie stanu…") : PirateUi::text("Bluetooth niedostępny"))
        : !adapter ? PirateUi::text("Nie wykryto adaptera Bluetooth")
        : QString("%1 · %2").arg(powered ? PirateUi::text("Bluetooth włączony") : PirateUi::text("Bluetooth wyłączony"), adapter->name));
    severity(m_radio, powered ? "success" : "info");

    const QString previous = selectedPath();
    const int scroll = m_devices->verticalScrollBar()->value();
    int count = 0, selected = -1, first = -1;
    {
        const QSignalBlocker block(m_devices);
        m_devices->clear();
        for (bool paired : {true, false}) {
            bool heading = false;
            for (const auto &device : m_state.devices) {
                if (device.adapter != m_adapterPath || device.paired != paired) continue;
                if (!heading) {
                    auto *title = new QListWidgetItem(paired ? PirateUi::text("ZAPISANE URZĄDZENIA") : PirateUi::text("W POBLIŻU"), m_devices);
                    title->setFlags(Qt::NoItemFlags);
                    title->setForeground(color("muted"));
                    title->setFont(PirateUi::font(18, true));
                    heading = true;
                }
                QString state = device.connected ? PirateUi::text("Połączono") : device.paired ? PirateUi::text("Niepołączone") : PirateUi::text("Gotowe do parowania");
                if (device.connected && device.battery >= 0) state += QString(PirateUi::text(" · %1% baterii")).arg(device.battery);
                auto *item = new QListWidgetItem(icon(deviceIcon(device)), deviceName(device) + "\n" + state, m_devices);
                item->setData(Qt::UserRole, device.path);
                item->setData(Qt::UserRole + 20, deviceIcon(device));
                item->setSizeHint(QSize(0, px(112)));
                if (first < 0) first = m_devices->count() - 1;
                if (device.path == previous) selected = m_devices->count() - 1;
                ++count;
            }
        }
        m_devices->setCurrentRow(selected >= 0 ? selected : first);
        m_devices->verticalScrollBar()->setValue(scroll);
    }
    m_count->setText(QString(PirateUi::text("Twoje urządzenia · %1")).arg(count));
    m_devices->setVisible(count > 0);
    m_empty->setVisible(count == 0);
    m_empty->setText(!ready ? PirateUi::text("Brak dostępnego adaptera Bluetooth.")
                           : !powered ? PirateUi::text("Włącz Bluetooth, aby połączyć urządzenia.")
                                      : PirateUi::text("Brak urządzeń. Włącz tryb parowania na urządzeniu i wybierz Wyszukaj urządzenia."));
    if (!m_state.problem.isEmpty()) setStatus(m_state.problem, true);
    else if (!ready && !m_state.loading) setStatus(PirateUi::text("Podłącz dostępny adapter Bluetooth. Panel nie uruchamia ani nie rekonfiguruje usług."), false);
    else if (ready && !powered && !m_state.busy) setStatus(PirateUi::text("Bluetooth jest wyłączony. Wybierz Włącz Bluetooth, aby korzystać z urządzeń."), false);
    else if (!m_lastMessage.isEmpty()) setStatus(m_lastMessage, m_messageError);
    else setStatus(m_state.loading ? PirateUi::text("Odczytywanie Bluetooth…") : PirateUi::text("Wybierz urządzenie lub rozpocznij wyszukiwanie."), false);
    renderDetails();
}

void Dialog::renderDetails()
{
    using namespace PirateUi;
    const auto device = selectedDevice();
    const auto adapter = selectedAdapter();
    const bool ready = device && adapter && adapter->powered && m_state.available;
    const bool enabled = ready && !m_state.busy && !m_pending;
    m_devices->setProperty("focusRight", device && !device->paired ? "bluetoothPair" : "bluetoothConnect");
    m_name->setText(device ? deviceName(*device).left(96) : PirateUi::text("Wybierz urządzenie"));
    m_symbol->setPixmap(icon(device ? deviceIcon(*device) : "bluetooth").pixmap(QSize(px(56), px(56))));
    m_connection->setText(device ? (device->connected ? PirateUi::text("Połączono") : PirateUi::text("Niepołączone")) : "—");
    severity(m_connection, device && device->connected ? "success" : "info");
    m_pairing->setText(device ? (device->paired ? PirateUi::text("Sparowano") : PirateUi::text("Niesparowane")) : "—");
    m_trusted->setText(device ? (device->trusted ? PirateUi::text("Zaufane") : PirateUi::text("Niezaufane")) : "—");
    m_address->setText(device ? device->address : "—");
    const bool battery = device && device->battery >= 0;
    m_battery->setVisible(battery);
    m_batteryText->setVisible(battery);
    m_batteryText->setText(battery ? QString(PirateUi::text("Bateria · %1%")).arg(device->battery) : QString());
    if (battery) m_battery->setValue(device->battery);
    m_pair->setVisible(device && !device->paired);
    m_pair->setEnabled(enabled);
    m_connect->setVisible(device && device->paired);
    m_connect->setText(device && device->connected ? PirateUi::text("Rozłącz") : PirateUi::text("Połącz"));
    m_connect->setEnabled(enabled);
    m_trust->setText(device && device->trusted ? PirateUi::text("Cofnij zaufanie") : PirateUi::text("Zaufaj urządzeniu"));
    m_trust->setEnabled(enabled && device->paired);
    m_forget->setEnabled(enabled && (device->paired || device->trusted));
}

void Dialog::setStatus(const QString &text, bool error)
{
    m_status->setText(text);
    PirateUi::severity(m_status, error ? "error" : "info");
}

void Dialog::confirm(Action action, const QString &path, const QString &title, const QString &text)
{
    m_pending = Pending{action, path};
    m_confirmTitle->setText(title);
    m_confirmText->setText(text);
    m_details->setCurrentIndex(1);
    render();
    m_confirmCancel->setFocus(Qt::OtherFocusReason);
}

void Dialog::cancelConfirmation()
{
    m_pending.reset();
    m_details->setCurrentIndex(0);
    render();
    if (m_devices->isVisible()) m_devices->setFocus(Qt::OtherFocusReason);
    else m_power->setFocus(Qt::OtherFocusReason);
}

void Dialog::reject()
{
    if (m_pending) cancelConfirmation();
    else QDialog::reject();
}

void open(QWidget *parent)
{
    const QPointer<QWidget> previous = QApplication::focusWidget();
    Service *service = createService(qApp);
    {
        Dialog dialog(*service, parent);
        dialog.exec();
    }
    service->shutdown();
    if (previous && previous->isVisible() && previous->isEnabled()) {
        previous->window()->activateWindow();
        previous->setFocus(Qt::OtherFocusReason);
    }
}

} // namespace PirateBluetooth
