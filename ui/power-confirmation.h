#pragma once

#include "components.h"
#include <QKeyEvent>
#include <QPointer>
#include <QResizeEvent>
#include <QShowEvent>

namespace PirateUi {

// Presentation only: an accepted result is returned to the existing power
// handler. This component never starts a process or performs a system action.
class PowerConfirmation final : public QDialog {
public:
    PowerConfirmation(bool reboot, const QString &title, const QString &question,
                      QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setObjectName("powerConfirmation");
        setWindowTitle(title);
        setAccessibleName(title);
        setAccessibleDescription(question);
        setWindowFlag(Qt::FramelessWindowHint);
        setWindowState(Qt::WindowFullScreen);
        setWindowModality(Qt::WindowModal);
        setProperty("uiRole", "root");

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(px(48), px(48), px(48), px(48));
        outer->addStretch();
        auto *center = new QHBoxLayout;
        center->addStretch();
        m_card = new QFrame(this);
        m_card->setObjectName("confirmationCard");
        m_card->setFixedWidth(px(800));
        auto *content = new QVBoxLayout(m_card);
        content->setContentsMargins(px(36), px(36), px(36), px(36));
        content->setSpacing(px(24));

        auto *header = new QHBoxLayout;
        header->setSpacing(px(16));
        auto *symbol = new QLabel(m_card);
        symbol->setFixedSize(px(56), px(56));
        symbol->setPixmap(icon(reboot ? "restart" : "power").pixmap(QSize(px(56), px(56))));
        header->addWidget(symbol);
        header->addWidget(label("PIRATE-BOX 2.0", "muted", m_card));
        header->addStretch();
        content->addLayout(header);

        auto *heading = label(title, "heading", m_card);
        heading->setObjectName("confirmationTitle");
        content->addWidget(heading);
        auto *message = label(question, "body", m_card);
        message->setObjectName("confirmationMessage");
        content->addWidget(message);
        content->addWidget(label(reboot
            ? PirateUi::text("Urządzenie uruchomi się ponownie. Bieżące aplikacje zostaną zamknięte.")
            : PirateUi::text("Poczekaj na zakończenie wyłączania przed odłączeniem zasilania."),
            "muted", m_card));

        auto *buttons = new QHBoxLayout;
        buttons->setSpacing(px(20));
        m_cancel = new QPushButton(PirateUi::text("Anuluj"), m_card);
        m_cancel->setObjectName("confirmationCancel");
        m_cancel->setProperty("uiRole", "primary");
        m_cancel->setAutoDefault(false);
        m_cancel->setDefault(true);
        m_accept = new QPushButton(reboot ? PirateUi::text("Uruchom ponownie") : PirateUi::text("Wyłącz urządzenie"), m_card);
        m_accept->setObjectName("confirmationAccept");
        m_accept->setProperty("uiRole", "danger");
        m_accept->setAutoDefault(false);
        m_accept->setDefault(false);
        buttons->addWidget(m_cancel, 1);
        buttons->addWidget(m_accept, 1);
        content->addLayout(buttons);
        content->addWidget(label(PirateUi::text("← →  Wybierz     OK / Enter  Zatwierdź     Wstecz  Anuluj"),
                                 "muted", m_card));
        connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
        connect(m_accept, &QPushButton::clicked, this, &QDialog::accept);
        setTabOrder(m_cancel, m_accept);
        m_cancel->setFocus(Qt::OtherFocusReason);

        center->addWidget(m_card);
        center->addStretch();
        outer->addLayout(center);
        outer->addStretch();
    }

protected:
    void showEvent(QShowEvent *event) override {
        QDialog::showEvent(event);
        m_cancel->setFocus(Qt::OtherFocusReason);
    }

    void resizeEvent(QResizeEvent *event) override {
        QDialog::resizeEvent(event);
        if (m_card)
            m_card->setFixedWidth(qMax(0, qMin(px(800), event->size().width() - px(96))));
    }

    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Back) {
            reject();
            event->accept();
        } else if (event->key() == Qt::Key_Select || event->key() == Qt::Key_Return ||
                   event->key() == Qt::Key_Enter) {
            if (!event->isAutoRepeat())
                (m_accept->hasFocus() ? m_accept : m_cancel)->click();
            event->accept();
        } else {
            QDialog::keyPressEvent(event);
        }
    }

private:
    QFrame *m_card = nullptr;
    QPushButton *m_cancel = nullptr;
    QPushButton *m_accept = nullptr;
};

inline bool confirmPower(QWidget *parent, bool reboot, const QString &title, const QString &question)
{
    const QPointer<QWidget> previousFocus = QApplication::focusWidget();
    bool accepted = false;
    {
        PowerConfirmation dialog(reboot, title, question, parent);
        accepted = dialog.exec() == QDialog::Accepted;
    }
    if (previousFocus && previousFocus->isVisible() && previousFocus->isEnabled()) {
        previousFocus->window()->activateWindow();
        previousFocus->setFocus(Qt::OtherFocusReason);
    }
    return accepted;
}

} // namespace PirateUi
