#pragma once

#include "audio-output-service.h"
#include "components.h"
#include <QListWidget>
#include <QProgressBar>
#include <QSlider>
#include <optional>

namespace PirateAudioOutput {

class Dialog final : public QDialog {
public:
    explicit Dialog(Service &service, QWidget *parent = nullptr);
private:
    void render();
    void renderDetails();
    void updateDraft(int value);
    std::optional<Output> selectedOutput() const;
    Service &m_service;
    Snapshot m_state;
    QString m_draftName, m_lastMessage;
    int m_draftVolume = 0;
    bool m_dirty = false, m_messageError = false;
    QLabel *m_current = nullptr, *m_count = nullptr, *m_empty = nullptr, *m_status = nullptr;
    QLabel *m_symbol = nullptr, *m_name = nullptr, *m_kind = nullptr, *m_stateText = nullptr;
    QLabel *m_format = nullptr, *m_volumeText = nullptr, *m_volumeHint = nullptr;
    QListWidget *m_outputs = nullptr;
    QSlider *m_volume = nullptr;
    QPushButton *m_default = nullptr, *m_minus = nullptr, *m_plus = nullptr, *m_apply = nullptr;
    QPushButton *m_mute = nullptr, *m_test = nullptr, *m_refresh = nullptr;
    QProgressBar *m_progress = nullptr;
};

void open(QWidget *parent);

} // namespace PirateAudioOutput
