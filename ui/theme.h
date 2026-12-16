#pragma once
#include "i18n.h"

#include <QApplication>
#include <QColor>
#include <QFile>
#include <QFont>
#include <QIcon>
#include <QPalette>
#include <QPainter>
#include <QHash>
#include <QScreen>
#include <QStyle>
#include <QWidget>
#include <QAbstractButton>
#include <QLabel>
#include <QListWidget>
#include <QLayout>
#include <algorithm>

namespace PirateUi {

// All sizes are logical pixels. Qt applies the screen DPR exactly once.
inline qreal &scaleStorage() { static qreal value = 1.0; return value; }
inline bool &darkStorage() { static bool value = true; return value; }
inline int px(qreal value) { return qRound(value * scaleStorage()); }
inline QColor color(const char *role)
{
    const bool dark = darkStorage();
    const QByteArray key(role);
    if (key == "background") return QColor(dark ? "#0b1018" : "#edf2f7");
    if (key == "surface") return QColor(dark ? "#151d29" : "#ffffff");
    if (key == "raised") return QColor(dark ? "#202b3a" : "#dce5ef");
    if (key == "text") return QColor(dark ? "#f4f7fb" : "#142235");
    if (key == "muted") return QColor(dark ? "#b3c0d2" : "#4c6078");
    if (key == "border") return QColor(dark ? "#354357" : "#a8b7c8");
    if (key == "focus") return QColor(dark ? "#f4f7fb" : "#126b65");
    if (key == "success") return QColor(dark ? "#76e0ab" : "#176c45");
    if (key == "warning") return QColor(dark ? "#ffd17c" : "#805000");
    if (key == "error") return QColor(dark ? "#ff9caa" : "#a72d42");
    return QColor(dark ? "#63ded1" : "#126b65");
}

inline QFont font(int size, bool bold = false)
{
    QFont result = QApplication::font();
    result.setPixelSize(px(size));
    result.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    return result;
}

inline QColor chartColor(int index)
{
    static const char *dark[] = {"#8bbcff", "#c5b0ff", "#ffd17c", "#76e0ab", "#7edcf4", "#ffa9d7"};
    static const char *light[] = {"#225fa6", "#7046b8", "#805000", "#176c45", "#126979", "#9e356b"};
    return QColor(darkStorage() ? dark[index % 6] : light[index % 6]);
}

inline QIcon icon(const QString &name, bool onAccent = false)
{
    const QString path = ":/pirate/icons/" + name + ".svg";
    const QIcon source(QFile::exists(path) ? path : ":/pirate/icons/app.svg");
    if (darkStorage() || onAccent) return source;
    static QHash<QString, QIcon> lightIcons;
    if (lightIcons.contains(path)) return lightIcons.value(path);
    QIcon result;
    for (int size : {24, 32, 48, 64, 96, 128}) {
        QPixmap pixmap = source.pixmap(size, size);
        QPainter painter(&pixmap);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(pixmap.rect(), color("text"));
        painter.end();
        result.addPixmap(pixmap);
    }
    lightIcons.insert(path, result);
    return result;
}

inline void role(QWidget *widget, const char *name)
{
    widget->setProperty("uiRole", name);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

inline void severity(QWidget *widget, const char *name)
{
    widget->setProperty("severity", name);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

inline void applyTheme(bool dark, const QSize &logicalSize = {})
{
    darkStorage() = dark;
    const qreal previousScale = scaleStorage();
    QSize size = logicalSize;
    if (size.isEmpty() && qApp->primaryScreen())
        size = qApp->primaryScreen()->availableGeometry().size();
    scaleStorage() = std::clamp(std::min(size.width() / 1920.0,
                                       size.height() / 1080.0), 0.65, 2.0);
    if (!qFuzzyCompare(previousScale, scaleStorage())) {
        const qreal ratio = scaleStorage() / previousScale;
        auto scaleLayout = [ratio](auto &&self, QLayout *layout) -> void {
            if (!layout) return;
            const QMargins m = layout->contentsMargins();
            layout->setContentsMargins(qRound(m.left() * ratio), qRound(m.top() * ratio),
                                       qRound(m.right() * ratio), qRound(m.bottom() * ratio));
            if (layout->spacing() >= 0) layout->setSpacing(qRound(layout->spacing() * ratio));
            for (int i = 0; i < layout->count(); ++i)
                if (layout->itemAt(i)->layout()) self(self, layout->itemAt(i)->layout());
        };
        for (auto *widget : QApplication::allWidgets()) {
            scaleLayout(scaleLayout, widget->layout());
            if (!widget->isWindow()) {
                const QSize minimum = widget->minimumSize(), maximum = widget->maximumSize();
                widget->setMaximumSize(maximum.width() == QWIDGETSIZE_MAX ? QWIDGETSIZE_MAX : qRound(maximum.width() * ratio),
                                       maximum.height() == QWIDGETSIZE_MAX ? QWIDGETSIZE_MAX : qRound(maximum.height() * ratio));
                widget->setMinimumSize(qRound(minimum.width() * ratio), qRound(minimum.height() * ratio));
            }
        }
    }
    QFile file(":/pirate/styles/theme.qss");
    if (!file.open(QIODevice::ReadOnly)) return;
    QString sheet = QString::fromUtf8(file.readAll());
    sheet.replace("@check@", dark ? "check" : "check-light");
    for (const char *key : {"background", "surface", "raised", "text", "muted",
                            "border", "focus", "accent", "success", "warning", "error"})
        sheet.replace(QString("@%1@").arg(key), color(key).name());
    // Explicit placeholders keep QSS and custom-painted widgets on one size system.
    for (int value : {1, 2, 3, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24,
                      26, 28, 30, 32, 36, 40, 44, 48, 52, 56, 64, 72, 96, 112})
        sheet.replace(QString("@%1@").arg(value), QString::number(px(value)));
    QPalette palette;
    palette.setColor(QPalette::Window, color("background"));
    palette.setColor(QPalette::WindowText, color("text"));
    palette.setColor(QPalette::Base, color("surface"));
    palette.setColor(QPalette::AlternateBase, color("raised"));
    palette.setColor(QPalette::Text, color("text"));
    palette.setColor(QPalette::Button, color("surface"));
    palette.setColor(QPalette::ButtonText, color("text"));
    palette.setColor(QPalette::Highlight, color("accent"));
    palette.setColor(QPalette::HighlightedText, dark ? QColor("#0b1018") : QColor("#ffffff"));
    palette.setColor(QPalette::Disabled, QPalette::Text, color("muted"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, color("muted"));
    qApp->setPalette(palette);
    qApp->setStyleSheet(sheet);
    for (QWidget *widget : QApplication::allWidgets()) {
        const QString symbol = widget->property("uiIcon").toString();
        if (!symbol.isEmpty()) {
            if (auto *button = qobject_cast<QAbstractButton *>(widget)) {
                button->setIcon(icon(symbol));
                button->setIconSize(QSize(px(24), px(24)));
            }
            if (auto *label = qobject_cast<QLabel *>(widget))
                label->setPixmap(icon(symbol).pixmap(QSize(px(28), px(28))));
        }
        if (auto *list = qobject_cast<QListWidget *>(widget)) {
            for (int i = 0; i < list->count(); ++i) {
                const QString name = list->item(i)->data(Qt::UserRole + 20).toString();
                if (!name.isEmpty()) list->item(i)->setIcon(icon(name));
            }
        }
        widget->update();
    }
}

} // namespace PirateUi
