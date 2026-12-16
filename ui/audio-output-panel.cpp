#include "audio-output-panel.h"
#include <QGridLayout>
#include <QPointer>
#include <QScrollBar>
#include <QSignalBlocker>
#include <algorithm>

namespace PirateAudioOutput {
namespace {
QPushButton *button(const QString &text, const char *name, QWidget *parent, bool primary = false)
{
    auto *result = new QPushButton(text, parent);
    result->setObjectName(name);
    result->setAutoDefault(false);
    if (primary) result->setProperty("uiRole", "primary");
    return result;
}

QFrame *card(QWidget *parent)
{
    auto *result = new QFrame(parent);
    result->setProperty("uiRole", "audioOutputCard");
    return result;
}
}

Dialog::Dialog(Service &service, QWidget *parent) : QDialog(parent), m_service(service)
{
    using namespace PirateUi;
    setObjectName("audioOutputPanel");
    setWindowTitle(PirateUi::text("Pirate-Box — Dźwięk"));
    auto *layout = dialogLayout(*this, "audio");
    layout->setSpacing(px(16));
    layout->addWidget(label(PirateUi::text("Dźwięk"), "heading", this));
    layout->addWidget(label(PirateUi::text("Twój dźwięk, Twoje urządzenie — HDMI, USB i Bluetooth."), "muted", this));

    auto *summary = card(this);
    auto *summaryLayout = new QHBoxLayout(summary);
    summaryLayout->setContentsMargins(px(24), px(16), px(24), px(16));
    summaryLayout->setSpacing(px(20));
    auto *symbol = new QLabel(summary);
    symbol->setProperty("uiIcon", "audio");
    symbol->setPixmap(icon("audio").pixmap(QSize(px(32), px(32))));
    summaryLayout->addWidget(symbol);
    auto *summaryText = new QVBoxLayout;
    summaryText->setSpacing(px(4));
    summaryText->addWidget(label(PirateUi::text("DOMYŚLNE WYJŚCIE"), "muted", summary));
    m_current = label(PirateUi::text("Odczytywanie urządzeń…"), "sectionTitle", summary);
    m_current->setObjectName("audioCurrentOutput");
    summaryText->addWidget(m_current);
    summaryLayout->addLayout(summaryText, 1);
    m_refresh = button(PirateUi::text("Odśwież urządzenia"), "audioRefresh", summary);
    summaryLayout->addWidget(m_refresh);
    layout->addWidget(summary);

    auto *body = new QHBoxLayout;
    body->setSpacing(px(24));
    auto *left = new QVBoxLayout;
    left->setSpacing(px(12));
    m_count = label(PirateUi::text("Dostępne wyjścia"), "sectionTitle", this);
    left->addWidget(m_count);
    m_outputs = new QListWidget(this);
    m_outputs->setObjectName("audioOutputs");
    m_outputs->setAccessibleName(PirateUi::text("Dostępne wyjścia dźwięku"));
    m_outputs->setProperty("focusRight", "audioMute");
    m_outputs->setIconSize(QSize(px(32), px(32)));
    m_outputs->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_outputs->setTextElideMode(Qt::ElideRight);
    m_outputs->setMinimumHeight(px(320));
    left->addWidget(m_outputs, 1);
    m_empty = label(PirateUi::text("Nie wykryto wyjść dźwięku.\nPodłącz urządzenie i odśwież listę."), "muted", this);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setMinimumHeight(px(320));
    left->addWidget(m_empty, 1);
    left->addWidget(label(PirateUi::text("Wybór na liście nie przełącza dźwięku."),
                          "muted", this));
    body->addLayout(left, 2);

    auto *details = card(this);
    auto *detailLayout = new QVBoxLayout(details);
    detailLayout->setContentsMargins(px(24), px(16), px(24), px(16));
    detailLayout->setSpacing(px(8));
    auto *identity = new QHBoxLayout;
    identity->setSpacing(px(16));
    m_symbol = new QLabel(details);
    m_symbol->setFixedSize(px(48), px(48));
    m_name = label(PirateUi::text("Wybierz wyjście"), "sectionTitle", details);
    m_name->setObjectName("audioOutputTitle");
    identity->addWidget(m_symbol);
    identity->addWidget(m_name, 1);
    detailLayout->addLayout(identity);
    auto *properties = new QGridLayout;
    properties->setHorizontalSpacing(px(24));
    properties->setVerticalSpacing(px(4));
    auto field = [&](int row, const QString &name, const char *id) {
        properties->addWidget(label(name, "muted", details), row, 0);
        auto *value = label("—", "body", details);
        value->setObjectName(id);
        properties->addWidget(value, row, 1);
        return value;
    };
    m_kind = field(0, PirateUi::text("Rodzaj wyjścia"), "audioOutputKind");
    m_stateText = field(1, PirateUi::text("Stan"), "audioOutputState");
    m_format = field(2, PirateUi::text("Format dźwięku"), "audioOutputFormat");
    properties->setColumnStretch(1, 1);
    detailLayout->addLayout(properties);
    m_default = button(PirateUi::text("Ustaw jako domyślne"), "audioSetDefault", details, true);
    m_default->setProperty("focusLeft", "audioOutputs");
    detailLayout->addWidget(m_default);
    detailLayout->addStretch();
    auto *volumeTitle = new QHBoxLayout;
    volumeTitle->addWidget(label(PirateUi::text("Głośność wyjścia"), "sectionTitle", details));
    volumeTitle->addStretch();
    m_volumeText = label("—", "largeMetric", details);
    m_volumeText->setObjectName("audioVolumeValue");
    volumeTitle->addWidget(m_volumeText);
    detailLayout->addLayout(volumeTitle);
    m_volume = new QSlider(Qt::Horizontal, details);
    m_volume->setObjectName("audioVolume");
    m_volume->setRange(0, 100);
    m_volume->setSingleStep(5);
    m_volume->setPageStep(10);
    m_volume->setAccessibleName(PirateUi::text("Głośność wybranego wyjścia"));
    detailLayout->addWidget(m_volume);
    m_volumeHint = label(PirateUi::text("Zmiana suwaka wymaga zastosowania."), "muted", details);
    m_volumeHint->setObjectName("audioVolumeHint");
    detailLayout->addWidget(m_volumeHint);
    auto *volumeButtons = new QHBoxLayout;
    volumeButtons->setSpacing(px(12));
    m_minus = button("− 5%", "audioVolumeMinus", details);
    m_minus->setAccessibleName(PirateUi::text("Zmniejsz głośność o 5 procent"));
    m_minus->setProperty("focusLeft", "audioOutputs");
    m_apply = button(PirateUi::text("Zastosuj głośność"), "audioApplyVolume", details, true);
    m_plus = button("+ 5%", "audioVolumePlus", details);
    m_plus->setAccessibleName(PirateUi::text("Zwiększ głośność o 5 procent"));
    volumeButtons->addWidget(m_minus);
    volumeButtons->addWidget(m_apply, 1);
    volumeButtons->addWidget(m_plus);
    detailLayout->addLayout(volumeButtons);
    auto *actions = new QHBoxLayout;
    actions->setSpacing(px(12));
    m_mute = button(PirateUi::text("Wycisz"), "audioMute", details);
    m_mute->setProperty("focusLeft", "audioOutputs");
    m_test = button(PirateUi::text("Test stereo"), "audioTestStereo", details);
    actions->addWidget(m_mute, 1);
    actions->addWidget(m_test, 1);
    detailLayout->addLayout(actions);
    detailLayout->addWidget(label(PirateUi::text("Test odtwarza istniejący plik: lewy, potem prawy kanał. Nie zmienia ustawionej głośności."),
                                  "muted", details));
    body->addWidget(details, 3);
    layout->addLayout(body, 1);
    m_progress = new QProgressBar(summary);
    m_progress->setRange(0, 0);
    m_progress->setTextVisible(false);
    m_progress->setAccessibleName(PirateUi::text("Operacja audio w toku"));
    m_progress->setFixedWidth(px(120));
    summaryLayout->insertWidget(summaryLayout->count() - 1, m_progress);
    m_status = label(PirateUi::text("Odczytywanie wyjść dźwięku…"), "status", this);
    m_status->setObjectName("audioOutputStatus");
    layout->addWidget(m_status);

    connect(&service, &Service::changed, this, [this] { render(); });
    connect(&service, &Service::message, this, [this](const QString &text, bool error) {
        m_lastMessage = text;
        m_messageError = error;
        m_status->setText(text);
        severity(m_status, error ? "error" : "info");
    });
    connect(m_outputs, &QListWidget::currentRowChanged, this, [this] { renderDetails(); });
    connect(m_refresh, &QPushButton::clicked, &service, &Service::refresh);
    connect(m_volume, &QSlider::valueChanged, this, [this](int value) { updateDraft(value); });
    connect(m_minus, &QPushButton::clicked, this, [this] { m_volume->setValue(m_volume->value() - 5); });
    connect(m_plus, &QPushButton::clicked, this, [this] { m_volume->setValue(m_volume->value() + 5); });
    connect(m_apply, &QPushButton::clicked, this, [this] {
        if (auto output = selectedOutput()) m_service.request(Action::SetVolume, output->name, m_draftVolume);
    });
    connect(m_default, &QPushButton::clicked, this, [this] {
        if (auto output = selectedOutput()) m_service.request(Action::SetDefault, output->name);
    });
    connect(m_mute, &QPushButton::clicked, this, [this] {
        if (auto output = selectedOutput()) m_service.request(Action::ToggleMute, output->name);
    });
    connect(m_test, &QPushButton::clicked, this, [this] {
        if (m_state.testing) m_service.request(Action::StopTest, {});
        else if (auto output = selectedOutput()) m_service.request(Action::TestStereo, output->name);
    });
    render();
    m_service.refresh(); // Opening is read-only: no routing, volume or playback command.
}

std::optional<Output> Dialog::selectedOutput() const
{
    const auto *item = m_outputs->currentItem();
    if (item) for (const auto &output : m_state.outputs)
        if (output.name == item->data(Qt::UserRole).toString()) return output;
    return {};
}

void Dialog::render()
{
    using namespace PirateUi;
    const QString previous = selectedOutput() ? selectedOutput()->name : QString();
    const int scroll = m_outputs->verticalScrollBar()->value();
    m_state = m_service.snapshot();
    {
        const QSignalBlocker blocker(m_outputs);
        m_outputs->clear();
        int selected = -1, defaultIndex = -1;
        for (const auto &output : m_state.outputs) {
            const bool isDefault = output.name == m_state.defaultOutput;
            QString subtitle = output.kind + (isDefault ? PirateUi::text(" · Domyślne") : "");
            subtitle += output.muted ? PirateUi::text(" · Wyciszone")
                : output.volume >= 0 ? QString(" · %1%").arg(output.volume) : "";
            auto *item = new QListWidgetItem(icon(output.icon), output.description + "\n" + subtitle, m_outputs);
            item->setData(Qt::UserRole, output.name);
            item->setData(Qt::UserRole + 20, output.icon);
            item->setSizeHint(QSize(0, px(112)));
            if (output.name == previous) selected = m_outputs->count() - 1;
            if (isDefault) defaultIndex = m_outputs->count() - 1;
        }
        m_outputs->setCurrentRow(selected >= 0 ? selected : defaultIndex >= 0 ? defaultIndex
                                : m_outputs->count() ? 0 : -1);
        m_outputs->verticalScrollBar()->setValue(scroll);
    }
    QString defaultName;
    for (const auto &output : m_state.outputs)
        if (output.name == m_state.defaultOutput) defaultName = output.description;
    m_current->setText(!m_state.available ? (m_state.busy ? PirateUi::text("Odczytywanie urządzeń…") : PirateUi::text("Dźwięk niedostępny"))
        : defaultName.isEmpty() ? PirateUi::text("Nie ustalono domyślnego wyjścia") : defaultName);
    severity(m_current, !defaultName.isEmpty() ? "success" : "info");
    const bool idle = !m_state.busy && !m_state.testing;
    m_refresh->setEnabled(idle);
    m_outputs->setEnabled(idle && m_state.available);
    m_outputs->setVisible(!m_state.outputs.isEmpty());
    m_empty->setVisible(m_state.outputs.isEmpty());
    m_count->setText(QString(PirateUi::text("Dostępne wyjścia · %1")).arg(m_state.outputs.size()));
    m_progress->setVisible(m_state.busy || m_state.testing);
    if (!m_state.problem.isEmpty()) {
        m_status->setText(m_state.problem);
        severity(m_status, "error");
    } else {
        m_status->setText(m_state.busy ? PirateUi::text("Trwa odczyt lub stosowanie ustawień…")
            : !m_lastMessage.isEmpty() ? m_lastMessage
            : m_state.outputs.isEmpty() ? PirateUi::text("Podłącz wyjście audio i odśwież listę.")
            : PirateUi::text("Wybierz wyjście. Ustawienia zmienią się dopiero po użyciu odpowiedniego przycisku."));
        severity(m_status, m_messageError ? "error" : "info");
    }
    renderDetails();
}

void Dialog::renderDetails()
{
    using namespace PirateUi;
    const auto output = selectedOutput();
    const bool ready = output && m_state.available;
    const bool idle = ready && !m_state.busy && !m_state.testing;
    if (!output || m_draftName != output->name || !m_dirty || output->volume == m_draftVolume) {
        m_draftName = output ? output->name : QString();
        m_draftVolume = output ? std::clamp(output->volume, 0, 100) : 0;
        m_dirty = false;
    }
    {
        const QSignalBlocker blocker(m_volume);
        m_volume->setValue(m_draftVolume);
    }
    m_name->setText(output ? output->description.left(120) : PirateUi::text("Wybierz wyjście"));
    m_symbol->setPixmap(icon(output ? output->icon : "audio").pixmap(QSize(px(48), px(48))));
    m_kind->setText(output ? output->kind : "—");
    m_stateText->setText(!output ? "—" : output->muted ? PirateUi::text("Wyciszone")
        : output->state == "RUNNING" ? PirateUi::text("Odtwarzanie")
        : output->state == "SUSPENDED" ? PirateUi::text("Gotowe · uśpione")
        : PirateUi::text("Gotowe"));
    severity(m_stateText, output && output->muted ? "warning" : "info");
    m_format->setText(output && !output->sampleSpec.isEmpty() ? output->sampleSpec : "—");
    m_default->setEnabled(idle && output->name != m_state.defaultOutput);
    m_default->setText(output && output->name == m_state.defaultOutput ? PirateUi::text("To jest domyślne wyjście") : PirateUi::text("Ustaw jako domyślne"));
    m_volume->setEnabled(idle);
    m_minus->setEnabled(idle && m_draftVolume > 0);
    m_plus->setEnabled(idle && m_draftVolume < 100);
    m_apply->setEnabled(idle && m_dirty);
    m_volumeText->setText(!output || (output->volume < 0 && !m_dirty) ? "—"
        : QString("%1%").arg(m_dirty ? m_draftVolume : output->volume));
    m_volumeHint->setText(m_dirty ? PirateUi::text("Podgląd zmiany — wybierz „Zastosuj głośność”.")
        : output && output->volume > 100 ? PirateUi::text("Obecna głośność przekracza 100%. Panel pozwala ustawić bezpieczniejszy zakres 0–100%.")
        : PirateUi::text("Zmiana suwaka wymaga zastosowania."));
    m_mute->setEnabled(idle);
    m_mute->setText(output && output->muted ? PirateUi::text("Włącz dźwięk") : PirateUi::text("Wycisz"));
    m_test->setEnabled(m_state.testing || (idle && !output->muted));
    m_test->setText(m_state.testing ? PirateUi::text("Zatrzymaj test") : PirateUi::text("Test stereo"));
}

void Dialog::updateDraft(int value)
{
    const auto output = selectedOutput();
    if (!output) return;
    m_draftName = output->name;
    m_draftVolume = value;
    m_dirty = output->volume != value;
    renderDetails();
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

} // namespace PirateAudioOutput
