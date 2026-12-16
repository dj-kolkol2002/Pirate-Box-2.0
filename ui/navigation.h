#pragma once

#include "components.h"
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScrollBar>
#include <QSlider>
#include <QSpinBox>
#include <QTabBar>
#include <QTimer>
#include <QTreeWidget>
#include <limits>

namespace PirateUi {

class Sidebar final : public QListWidget {
    Q_OBJECT
public:
    explicit Sidebar(QWidget *parent = nullptr) : QListWidget(parent) {
        setObjectName("settingsSidebar");
        setAccessibleName(PirateUi::text("Kategorie ustawień"));
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWordWrap(true);
        setIconSize(QSize(px(26), px(26)));
        setSpacing(px(4));
    }
signals:
    void contentRequested();
protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Right || event->key() == Qt::Key_Return ||
            event->key() == Qt::Key_Enter || event->key() == Qt::Key_Select) {
            if (!event->isAutoRepeat()) emit contentRequested();
            event->accept();
            return;
        }
        QListWidget::keyPressEvent(event);
    }
};

// Presentation-only input routing. No helper, process, configuration or service access.
class Navigation final : public QObject {
public:
    explicit Navigation(QObject *parent = nullptr) : QObject(parent) {
        qApp->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        auto *widget = qobject_cast<QWidget *>(object);
        if (!widget) return false;
        if (event->type() == QEvent::EnabledChange && widget->property("tvBackSource").toBool()) {
            if (auto *back = widget->window()->findChild<QPushButton *>("dialogBack"))
                back->setEnabled(widget->isEnabled());
        }
        if (event->type() == QEvent::FocusIn) {
            for (QWidget *p = widget->parentWidget(); p; p = p->parentWidget())
                if (auto *scroll = qobject_cast<QScrollArea *>(p))
                    scroll->ensureWidgetVisible(widget, px(24), px(24));
        }
        if (event->type() == QEvent::Show) {
            if (auto *dialog = qobject_cast<QDialog *>(widget)) {
                if (dialog->property("tvDialog").toBool()) {
                    tuneLayout(dialog->layout());
                    auto *headerBack = dialog->findChild<QPushButton *>("dialogBack");
                    for (auto *button : dialog->findChildren<QPushButton *>()) {
                        if (button != headerBack &&
                            (button->text() == PirateUi::text("Powrót") || button->text() == PirateUi::text("Powrot") || button->text() == "Back")) {
                            button->setProperty("tvBackSource", true);
                            headerBack->setEnabled(button->isEnabled());
                        }
                    }
                    QTimer::singleShot(0, dialog, [dialog, headerBack] {
                        if (headerBack->isEnabled()) headerBack->setFocus(Qt::OtherFocusReason);
                        if (auto *scroll = dialog->findChild<QScrollArea *>())
                            scroll->verticalScrollBar()->setValue(0);
                    });
                }
                if (!qobject_cast<QMessageBox *>(dialog)) {
                    for (auto *button : dialog->findChildren<QPushButton *>())
                        button->setAutoDefault(false);
                }
            }
        }
        if (event->type() != QEvent::KeyPress) return false;
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
            return false;
        if (key->key() == Qt::Key_Back) {
            QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QCoreApplication::sendEvent(widget, &escape);
            return true;
        }
        if (key->key() == Qt::Key_Select && QApplication::activePopupWidget()) {
            if (!key->isAutoRepeat()) {
                QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                QCoreApplication::sendEvent(widget, &enter);
            }
            return true;
        }
        auto *button = qobject_cast<QAbstractButton *>(widget);
        if (button && (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter ||
                       key->key() == Qt::Key_Select)) {
            if (!key->isAutoRepeat() && button->isEnabled()) button->click();
            return true;
        }
        if (auto *combo = qobject_cast<QComboBox *>(widget)) {
            if (key->key() == Qt::Key_Select || key->key() == Qt::Key_Return ||
                key->key() == Qt::Key_Enter) {
                if (!key->isAutoRepeat()) combo->showPopup();
                return true;
            }
        }
        const int direction = key->key();
        if (direction != Qt::Key_Left && direction != Qt::Key_Right &&
            direction != Qt::Key_Up && direction != Qt::Key_Down) return false;
        if (widget->property("homeNavigation").toBool() && widget->window() != widget) {
            QKeyEvent forwarded(QEvent::KeyPress, direction, Qt::NoModifier);
            QCoreApplication::sendEvent(widget->window(), &forwarded);
            return true;
        }
        if (qobject_cast<Sidebar *>(widget)) return false;
        if (QApplication::activePopupWidget()) return false;
        const char *targetProperty = direction == Qt::Key_Left ? "focusLeft" :
                                     direction == Qt::Key_Right ? "focusRight" : "";
        const QString targetName = widget->property(targetProperty).toString();
        if (!targetName.isEmpty()) {
            if (auto *target = widget->window()->findChild<QWidget *>(targetName))
                if (target->isVisible() && target->isEnabled()) {
                    target->setFocus(Qt::OtherFocusReason);
                    return true;
                }
        }
        if (!(button || qobject_cast<QComboBox *>(widget) || qobject_cast<QLineEdit *>(widget) ||
              qobject_cast<QAbstractSpinBox *>(widget) || qobject_cast<QSlider *>(widget) ||
              qobject_cast<QTabBar *>(widget) || qobject_cast<QAbstractItemView *>(widget) ||
              qobject_cast<QPlainTextEdit *>(widget))) return false;
        if (qobject_cast<QMessageBox *>(widget->window())) return false;
        if (qobject_cast<QLineEdit *>(widget) &&
            (direction == Qt::Key_Left || direction == Qt::Key_Right)) return false;
        if (qobject_cast<QAbstractSpinBox *>(widget)) return false;
        if (qobject_cast<QSlider *>(widget) &&
            (direction == Qt::Key_Left || direction == Qt::Key_Right)) return false;
        if (qobject_cast<QTabBar *>(widget) &&
            (direction == Qt::Key_Left || direction == Qt::Key_Right)) return false;
        if (auto *view = qobject_cast<QAbstractItemView *>(widget)) {
            if (direction == Qt::Key_Left || direction == Qt::Key_Right) return false;
            auto index = view->currentIndex();
            if (auto *tree = qobject_cast<QTreeWidget *>(view)) {
                auto *item = tree->currentItem();
                if (item && ((direction == Qt::Key_Down && tree->itemBelow(item)) ||
                             (direction == Qt::Key_Up && tree->itemAbove(item)))) return false;
            } else if (index.isValid() &&
                       ((direction == Qt::Key_Up && index.row() > 0) ||
                        (direction == Qt::Key_Down &&
                         index.row() + 1 < view->model()->rowCount(index.parent())))) return false;
        }
        if (auto *text = qobject_cast<QPlainTextEdit *>(widget)) {
            if (!text->isReadOnly()) return false;
            auto *bar = text->verticalScrollBar();
            if ((direction == Qt::Key_Up && bar->value() > bar->minimum()) ||
                (direction == Qt::Key_Down && bar->value() < bar->maximum())) return false;
        }
        return moveFocus(widget, direction);
    }

private:
    static bool moveFocus(QWidget *source, int direction) {
        const QRect origin(source->mapToGlobal(QPoint()), source->size());
        QWidget *best = nullptr;
        double bestScore = std::numeric_limits<double>::max();
        for (auto *target : source->window()->findChildren<QWidget *>()) {
            if (target == source || !target->isVisible() || !target->isEnabled() ||
                target->window() != source->window() || target->focusPolicy() == Qt::NoFocus)
                continue;
            if (!(qobject_cast<QAbstractButton *>(target) || qobject_cast<QComboBox *>(target) ||
                  qobject_cast<QLineEdit *>(target) || qobject_cast<QSlider *>(target) ||
                  qobject_cast<QAbstractItemView *>(target) || qobject_cast<QPlainTextEdit *>(target) ||
                  qobject_cast<QTabBar *>(target))) continue;
            const QRect rect(target->mapToGlobal(QPoint()), target->size());
            const int dx = rect.center().x() - origin.center().x();
            const int dy = rect.center().y() - origin.center().y();
            const bool horizontal = direction == Qt::Key_Left || direction == Qt::Key_Right;
            const int along = horizontal ? dx : dy;
            if ((direction == Qt::Key_Left || direction == Qt::Key_Up) ? along >= 0 : along <= 0)
                continue;
            const int across = horizontal
                ? std::max({0, rect.top() - origin.bottom(), origin.top() - rect.bottom()})
                : std::max({0, rect.left() - origin.right(), origin.left() - rect.right()});
            const int gap = horizontal
                ? std::max({0, rect.left() - origin.right(), origin.left() - rect.right()})
                : std::max({0, rect.top() - origin.bottom(), origin.top() - rect.bottom()});
            const double score = gap + 3.0 * across + 0.001 * std::abs(along);
            if (score < bestScore) { bestScore = score; best = target; }
        }
        if (!best) return false;
        best->setFocus(Qt::OtherFocusReason);
        return true;
    }
};

} // namespace PirateUi
