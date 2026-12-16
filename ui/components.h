#pragma once

#include "theme.h"
#include "confirmation.h"
#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <functional>

namespace PirateUi {

class ActionButton final : public QPushButton {
public:
    using QPushButton::QPushButton;
    QSize sizeHint() const override { return {px(600), px(116)}; }
    QSize minimumSizeHint() const override { return {px(300), px(116)}; }
};

// Only small headings fade; never allocate a fullscreen opacity surface.
inline void transition(QWidget *heading)
{
    auto *effect = qobject_cast<QGraphicsOpacityEffect *>(heading->graphicsEffect());
    if (!effect) {
        effect = new QGraphicsOpacityEffect(heading);
        heading->setGraphicsEffect(effect);
    }
    auto *animation = effect->findChild<QPropertyAnimation *>();
    if (!animation) {
        animation = new QPropertyAnimation(effect, "opacity", effect);
        animation->setDuration(140);
        animation->setEasingCurve(QEasingCurve::OutCubic);
    }
    animation->stop();
    animation->setStartValue(0.55);
    animation->setEndValue(1.0);
    animation->start();
}

inline QLabel *label(const QString &text, const char *name, QWidget *parent = nullptr)
{
    auto *result = new QLabel(text, parent);
    result->setTextFormat(Qt::PlainText);
    result->setWordWrap(true);
    role(result, name);
    return result;
}

inline QScrollArea *scrollArea(QWidget *content, QWidget *parent = nullptr)
{
    auto *scroll = new QScrollArea(parent);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFocusPolicy(Qt::NoFocus);
    content->setProperty("uiRole", "content");
    scroll->setWidget(content);
    return scroll;
}

// Existing dialogs keep their lifetimes, signals and busy guards. Only the
// presentation is wrapped, so long forms remain usable at every logical size.
inline QVBoxLayout *dialogLayout(QDialog &dialog, const QString &iconName = "settings")
{
    dialog.setWindowFlag(Qt::FramelessWindowHint);
    dialog.setWindowState(Qt::WindowFullScreen);
    dialog.setProperty("uiRole", "root");
    dialog.setProperty("tvDialog", true);
    auto *outer = new QVBoxLayout(&dialog);
    outer->setContentsMargins(px(64), px(36), px(64), px(36));
    outer->setSpacing(px(24));
    auto *header = new QHBoxLayout;
    auto *symbol = new QLabel(&dialog);
    symbol->setProperty("uiIcon", iconName);
    symbol->setPixmap(icon(iconName).pixmap(QSize(px(28), px(28))));
    header->addWidget(symbol);
    header->addWidget(label("PIRATE-BOX 2.0", "muted", &dialog));
    header->addStretch();
    auto *back = new QPushButton(PirateUi::text("Powrót · Esc / Wstecz"), &dialog);
    back->setObjectName("dialogBack");
    back->setAccessibleName(PirateUi::text("Powrót"));
    QObject::connect(back, &QPushButton::clicked, &dialog, &QDialog::reject);
    header->addWidget(back);
    outer->addLayout(header);
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(px(8), px(8), px(24), px(8));
    layout->setSpacing(px(20));
    outer->addWidget(scrollArea(content, &dialog), 1);
    return layout;
}

inline QPushButton *action(const QString &title, const QString &description,
                           const QString &iconName, QWidget *parent,
                           const std::function<void()> &callback)
{
    auto *button = new ActionButton(parent);
    button->setProperty("uiRole", "action");
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *row = new QHBoxLayout(button);
    row->setContentsMargins(px(24), px(16), px(24), px(16));
    row->setSpacing(px(20));
    auto *symbol = new QLabel(button);
    symbol->setProperty("uiIcon", iconName);
    symbol->setPixmap(icon(iconName).pixmap(QSize(px(28), px(28))));
    symbol->setAttribute(Qt::WA_TransparentForMouseEvents);
    row->addWidget(symbol);
    auto *text = new QVBoxLayout;
    text->setSpacing(px(4));
    auto *heading = label(title, "sectionTitle", button);
    auto *detail = label(description, "muted", button);
    heading->setAttribute(Qt::WA_TransparentForMouseEvents);
    detail->setAttribute(Qt::WA_TransparentForMouseEvents);
    text->addWidget(heading);
    text->addWidget(detail);
    row->addLayout(text, 1);
    auto *arrow = label("›", "sectionTitle", button);
    arrow->setAttribute(Qt::WA_TransparentForMouseEvents);
    row->addWidget(arrow);
    button->setAccessibleName(title);
    button->setAccessibleDescription(description);
    button->setCursor(Qt::PointingHandCursor);
    QObject::connect(button, &QPushButton::clicked, parent, [button, callback] {
        callback();
        if (button->isVisible() && button->isEnabled())
            button->setFocus(Qt::OtherFocusReason);
    });
    return button;
}

inline void tuneLayout(QLayout *layout)
{
    if (!layout) return;
    layout->setSpacing(px(20));
    if (auto *form = qobject_cast<QFormLayout *>(layout)) {
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    }
    for (int i = 0; i < layout->count(); ++i)
        if (layout->itemAt(i)->layout()) tuneLayout(layout->itemAt(i)->layout());
}

} // namespace PirateUi
