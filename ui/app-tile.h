#pragma once

#include "theme.h"
#include <QAbstractButton>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QVariantAnimation>

namespace PirateUi {

class AppTile final : public QAbstractButton {
    Q_OBJECT
public:
    AppTile(const QString &name, const QString &description, const QString &iconName,
            const QColor &accent, QWidget *parent = nullptr)
        : QAbstractButton(parent), m_name(name), m_description(description),
          m_icon(PirateUi::icon(iconName, true)), m_accent(accent.isValid() ? accent : color("accent"))
    {
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setAccessibleName(name);
        setAccessibleDescription(description);
        setProperty("homeNavigation", true);
        setMinimumSize(px(230), px(174));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_animation.setDuration(140);
        m_animation.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            m_focus = value.toReal();
            update();
        });
    }

    QSize sizeHint() const override { return {px(370), px(190)}; }
    QSize minimumSizeHint() const override { return {px(230), px(174)}; }

signals:
    void focused();

protected:
    void focusInEvent(QFocusEvent *event) override {
        QAbstractButton::focusInEvent(event);
        animate(1.0);
        emit focused();
    }
    void focusOutEvent(QFocusEvent *event) override {
        QAbstractButton::focusOutEvent(event);
        animate(0.0);
    }
    void enterEvent(QEnterEvent *event) override { QAbstractButton::enterEvent(event); update(); }
    void leaveEvent(QEvent *event) override { QAbstractButton::leaveEvent(event); update(); }
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter ||
            event->key() == Qt::Key_Select) {
            if (!event->isAutoRepeat()) click();
            event->accept();
            return;
        }
        QAbstractButton::keyPressEvent(event);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal inset = px(isDown() ? 9 : 6);
        QRectF card = QRectF(rect()).adjusted(inset, inset, -inset, -inset);
        QColor surface = color("surface");
        QColor raised = color("raised");
        auto blend = [](const QColor &a, const QColor &b, qreal t) {
            return QColor::fromRgbF(a.redF() * (1-t) + b.redF() * t,
                                   a.greenF() * (1-t) + b.greenF() * t,
                                   a.blueF() * (1-t) + b.blueF() * t);
        };
        p.setBrush(blend(surface, raised, underMouse() ? 0.6 : m_focus * 0.7));
        p.setPen(QPen(hasFocus() ? color("focus") :
                      (underMouse() ? color("muted") : color("border")), px(2)));
        p.drawRoundedRect(card, px(18), px(18));
        QRectF badge(card.left() + px(22), card.top() + px(20), px(54), px(54));
        p.setPen(Qt::NoPen);
        p.setBrush(m_accent.darker(150));
        p.drawRoundedRect(badge, px(14), px(14));
        m_icon.paint(&p, badge.adjusted(px(11), px(11), -px(11), -px(11)).toRect());
        p.setPen(color("text"));
        p.setFont(PirateUi::font(26, true));
        const int textWidth = qMax(0, qRound(card.width()) - px(44));
        p.drawText(QRectF(card.left() + px(22), card.top() + px(88), textWidth, px(36)),
                   Qt::AlignVCenter, p.fontMetrics().elidedText(m_name, Qt::ElideRight, textWidth));
        p.setFont(PirateUi::font(20));
        p.setPen(color("muted"));
        p.drawText(QRectF(card.left() + px(22), card.top() + px(128), textWidth, px(28)),
                   Qt::AlignVCenter, p.fontMetrics().elidedText(m_description, Qt::ElideRight, textWidth));
        p.setPen(Qt::NoPen);
        p.setBrush(m_accent.lighter(140));
        p.drawRoundedRect(QRectF(card.right() - px(44), card.top() + px(24),
                                px(18) + px(4) * m_focus, px(4)), px(2), px(2));
    }

private:
    void animate(qreal target) {
        m_animation.stop();
        m_animation.setStartValue(m_focus);
        m_animation.setEndValue(target);
        m_animation.start();
    }
    QString m_name, m_description;
    QIcon m_icon;
    QColor m_accent;
    QVariantAnimation m_animation;
    qreal m_focus = 0;
};

} // namespace PirateUi
