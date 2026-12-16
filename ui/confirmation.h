#pragma once

#include "theme.h"
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMap>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QShowEvent>
#include <QVBoxLayout>

namespace PirateUi {

// Presentation only. Preserve QMessageBox result codes so callers retain
// their existing confirmation checks, rollback timers and operation guards.
class Confirmation final : public QDialog {
public:
    explicit Confirmation(QWidget *parent = nullptr) : QDialog(parent) {
        setObjectName("globalConfirmation");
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
        m_card->setFixedWidth(px(900));
        auto *content = new QVBoxLayout(m_card);
        content->setContentsMargins(px(36), px(36), px(36), px(36));
        content->setSpacing(px(24));
        auto *header = new QHBoxLayout;
        header->setSpacing(px(16));
        auto *symbol = new QLabel(m_card);
        symbol->setProperty("uiIcon", "shield");
        symbol->setFixedSize(px(56), px(56));
        symbol->setPixmap(icon("shield").pixmap(QSize(px(56), px(56))));
        header->addWidget(symbol);
        header->addWidget(textLabel("PIRATE-BOX 2.0", "muted"));
        header->addStretch();
        content->addLayout(header);
        m_title = textLabel({}, "heading");
        m_title->setObjectName("confirmationTitle");
        content->addWidget(m_title);
        m_message = textLabel({}, "body");
        m_message->setObjectName("confirmationMessage");
        m_scroll = new QScrollArea(m_card);
        m_scroll->setFrameShape(QFrame::NoFrame);
        m_scroll->setWidgetResizable(true);
        m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_scroll->setFocusPolicy(Qt::NoFocus);
        m_scroll->setWidget(m_message);
        content->addWidget(m_scroll);
        m_buttonLayout = new QHBoxLayout;
        m_buttonLayout->setSpacing(px(20));
        content->addLayout(m_buttonLayout);
        content->addWidget(textLabel(PirateUi::text("← →  Wybierz     OK / Enter  Zatwierdź     Wstecz  Anuluj"), "muted"));
        center->addWidget(m_card);
        center->addStretch();
        outer->addLayout(center);
        outer->addStretch();
        setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    }

    void setText(const QString &text) {
        m_message->setText(text);
        setAccessibleDescription(text);
        fitMessage();
    }
    QString text() const { return m_message->text(); }

    void setStandardButtons(QMessageBox::StandardButtons buttons) {
        for (auto *button : m_buttons) delete button;
        m_buttons.clear();
        // Safe choices are always on the left, independently of system theme.
        for (const auto standard : {QMessageBox::Cancel, QMessageBox::No, QMessageBox::Ok,
                                    QMessageBox::Yes, QMessageBox::Apply}) {
            if (!buttons.testFlag(standard)) continue;
            const QString text = standard == QMessageBox::Cancel ? PirateUi::text("Anuluj")
                : standard == QMessageBox::No ? PirateUi::text("Nie") : standard == QMessageBox::Yes ? PirateUi::text("Tak")
                : standard == QMessageBox::Apply ? PirateUi::text("Zastosuj") : "OK";
            auto *choice = new QPushButton(text, m_card);
            choice->setAutoDefault(false);
            choice->setProperty("uiRole", standard == QMessageBox::Yes || standard == QMessageBox::Apply
                                ? "danger" : "primary");
            choice->setObjectName(standard == QMessageBox::No || standard == QMessageBox::Cancel
                                  ? "confirmationCancel" : "confirmationAccept");
            m_buttons.insert(standard, choice);
            m_buttonLayout->addWidget(choice, 1);
            connect(choice, &QPushButton::clicked, this, [this, standard] { done(int(standard)); });
        }
        setDefaultButton(QMessageBox::NoButton);
    }

    QPushButton *button(QMessageBox::StandardButton standard) const { return m_buttons.value(standard); }
    void setDefaultButton(QMessageBox::StandardButton requested) {
        // A destructive/positive default is never selected implicitly.
        m_default = m_buttons.contains(QMessageBox::Cancel) ? QMessageBox::Cancel
            : m_buttons.contains(QMessageBox::No) ? QMessageBox::No
            : m_buttons.contains(requested) ? requested : QMessageBox::Ok;
        for (auto it = m_buttons.cbegin(); it != m_buttons.cend(); ++it)
            it.value()->setDefault(it.key() == m_default);
    }

    void reject() override {
        done(int(m_buttons.contains(QMessageBox::Cancel) ? QMessageBox::Cancel
            : m_buttons.contains(QMessageBox::No) ? QMessageBox::No : QMessageBox::NoButton));
    }

protected:
    void showEvent(QShowEvent *event) override {
        m_title->setText(windowTitle());
        setAccessibleName(windowTitle());
        fitMessage();
        QDialog::showEvent(event);
        if (auto *safe = button(m_default)) safe->setFocus(Qt::OtherFocusReason);
    }
    void resizeEvent(QResizeEvent *event) override {
        QDialog::resizeEvent(event);
        m_card->setFixedWidth(qMax(0, qMin(px(900), event->size().width() - px(96))));
        fitMessage();
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Back) {
            reject();
            event->accept();
        } else if (event->key() == Qt::Key_Select || event->key() == Qt::Key_Return ||
                   event->key() == Qt::Key_Enter) {
            if (!event->isAutoRepeat())
                if (auto *focused = qobject_cast<QPushButton *>(focusWidget())) focused->click();
            event->accept();
        } else {
            QDialog::keyPressEvent(event);
        }
    }

private:
    QLabel *textLabel(const QString &text, const char *name) {
        auto *result = new QLabel(text, m_card);
        result->setTextFormat(Qt::PlainText);
        result->setWordWrap(true);
        role(result, name);
        return result;
    }
    void fitMessage() {
        const int width = qMax(px(200), m_card->width() - px(96));
        const int wanted = m_message->heightForWidth(width) + px(8);
        m_scroll->setFixedHeight(qBound(px(72), wanted, qMax(px(72), height() - px(480))));
    }
    QFrame *m_card = nullptr;
    QLabel *m_title = nullptr, *m_message = nullptr;
    QScrollArea *m_scroll = nullptr;
    QHBoxLayout *m_buttonLayout = nullptr;
    QMap<QMessageBox::StandardButton, QPushButton *> m_buttons;
    QMessageBox::StandardButton m_default = QMessageBox::No;
};

inline QMessageBox::StandardButton question(QWidget *parent, const QString &title, const QString &text,
    QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No,
    QMessageBox::StandardButton defaultButton = QMessageBox::No)
{
    const QPointer<QWidget> previous = QApplication::focusWidget();
    int result;
    {
        Confirmation dialog(parent);
        dialog.setWindowTitle(title);
        dialog.setText(text);
        dialog.setStandardButtons(buttons);
        dialog.setDefaultButton(defaultButton);
        result = dialog.exec();
    }
    if (previous && previous->isVisible() && previous->isEnabled()) {
        previous->window()->activateWindow();
        previous->setFocus(Qt::OtherFocusReason);
    }
    return QMessageBox::StandardButton(result);
}

} // namespace PirateUi
