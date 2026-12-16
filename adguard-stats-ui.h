#include "recovery-ui.h"
#include "notification-center-ui.h"
#pragma once

#include <QLabel>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QStringList>
#include <QLocale>

namespace PirateAdguardStats {

inline QString statusLine()
{
    QFile watchdog(
        "/run/pirate-dns-watchdog/status");

    if (watchdog.open(QIODevice::ReadOnly)) {

        QStringList lines =
            QString::fromUtf8(watchdog.readAll())
            .trimmed().split('\n');

        if (lines.mid(2).contains("1.1.1.1")) {
            return PirateUi::text("AdGuard: awaryjny DNS");
        }
    }

    QFile file(
        "/run/pirate-adguard-stats/stats.json");

    if (!file.open(QIODevice::ReadOnly))
        return PirateUi::text("AdGuard: brak danych");

    auto data = QJsonDocument::fromJson(
        file.readAll()).object();

    if (!data.value("available").toBool())
        return PirateUi::text("AdGuard: statystyki niedostępne");

    qint64 updated =
        data.value("updated").toVariant().toLongLong();

    qint64 age =
        QDateTime::currentSecsSinceEpoch() - updated;

    if (age < 0 || age > 120)
        return PirateUi::text("AdGuard: nieaktualne dane");

    qint64 blocked =
        data.value("blocked").toVariant().toLongLong();

    double percent =
        data.value("percent").toDouble();

    return QString(PirateUi::text("AdGuard: %1 zabl. (%2%)"))
        .arg(QLocale().toString(blocked))
        .arg(QLocale().toString(percent, 'f', 1));
}

inline void setText(
    QLabel *label,
    const QString &original)
{
    QString text = original;

    int position = text.indexOf('\n');

    if (position >= 0)
        text.insert(position, "\n" + statusLine());
    else
        text += "\n" + statusLine();

    int lastLine = text.lastIndexOf('\n');

    if (lastLine >= 0)
        text.insert(lastLine,
            "\n" + PirateNotifications::statusLine());
    else
        text += "\n" + PirateNotifications::statusLine();

    if (PirateRecovery::active())
        text.prepend("RECOVERY MODE\n");

    label->setText(text);
}

}
