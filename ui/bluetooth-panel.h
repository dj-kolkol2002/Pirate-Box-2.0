#pragma once

#include "bluetooth-service.h"
#include "components.h"
#include <QComboBox>
#include <QGridLayout>
#include <QListWidget>
#include <QProgressBar>
#include <QStackedWidget>
#include <optional>

namespace PirateBluetooth {

class Dialog final : public QDialog {
public:
    explicit Dialog(Service &service, QWidget *parent = nullptr);
protected:
    void reject() override;
private:
    void render();
    void renderDetails();
    void setStatus(const QString &text, bool error);
    void confirm(Action action, const QString &path, const QString &title, const QString &text);
    void cancelConfirmation();
    QString selectedPath() const;
    std::optional<Device> selectedDevice() const;
    std::optional<Adapter> selectedAdapter() const;
    Service &m_service;
    Snapshot m_state;
    QString m_adapterPath;
    QString m_lastMessage;
    bool m_messageError = false;
    struct Pending { Action action; QString path; };
    std::optional<Pending> m_pending;
    QComboBox *m_adapters = nullptr;
    QLabel *m_radio = nullptr, *m_count = nullptr, *m_empty = nullptr, *m_status = nullptr;
    QPushButton *m_power = nullptr, *m_scan = nullptr, *m_refresh = nullptr;
    QListWidget *m_devices = nullptr;
    QStackedWidget *m_details = nullptr;
    QLabel *m_symbol = nullptr, *m_name = nullptr, *m_connection = nullptr;
    QLabel *m_pairing = nullptr, *m_trusted = nullptr, *m_address = nullptr, *m_batteryText = nullptr;
    QProgressBar *m_battery = nullptr, *m_progress = nullptr;
    QPushButton *m_pair = nullptr, *m_connect = nullptr, *m_trust = nullptr, *m_forget = nullptr;
    QLabel *m_confirmTitle = nullptr, *m_confirmText = nullptr;
    QPushButton *m_confirmCancel = nullptr, *m_confirmAccept = nullptr;
};

void open(QWidget *parent);

} // namespace PirateBluetooth
