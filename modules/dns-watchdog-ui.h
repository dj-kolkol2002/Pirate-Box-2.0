#pragma once
#include "../ui/components.h"

#include <QApplication>
#include <QLabel>
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QProcess>
#include <QStringList>

namespace PirateDnsWatchdog {

struct Status
{
    QString state = "UNKNOWN";
    QString description = PirateUi::text("Brak danych");
    QString dns = "--";
    QString failures = "--";
    QString updated = "--";
};

inline Status readStatus()
{
    Status result;

    const QString path =
        "/run/pirate-dns-watchdog/status";

    QFile file(path);

    if (!file.open(QIODevice::ReadOnly))
        return result;

    QStringList lines =
        QString::fromUtf8(file.readAll())
        .trimmed().split('\n');

    if (lines.size() < 3)
        return result;

    const QDateTime modified =
        QFileInfo(path).lastModified();

    result.updated =
        modified.toString("dd.MM.yyyy HH:mm:ss");

    result.failures = lines.value(1);
    result.dns = lines.mid(2).join(", ");
    result.description = lines.value(0);

    if (!modified.isValid() ||
        modified.secsTo(
            QDateTime::currentDateTime()) > 150) {

        result.state = "STALE";
        result.description =
            PirateUi::text("Brak aktualnych pomiarów Watchdoga");

        return result;
    }

    if (result.dns == "1.1.1.1") {
        result.state = "FALLBACK";
    }
    else if (result.description.startsWith("ONLINE")
             && result.dns == "127.0.0.1") {
        result.state = "ONLINE";
    }
    else if (result.description.startsWith("ERROR")) {
        result.state = "ERROR";
    }
    else if (result.description.startsWith("WARNING")) {
        result.state = "WARNING";
    }
    else if (result.description.startsWith("RECOVERY")) {
        result.state = "RECOVERY";
    }

    return result;
}

inline QString stateName(const QString &state)
{
    if (state == "ONLINE")
        return PirateUi::text("Aktywny");

    if (state == "FALLBACK")
        return PirateUi::text("Awaryjny DNS Cloudflare");

    if (state == "WARNING")
        return PirateUi::text("Wykryto problem z DNS");

    if (state == "RECOVERY")
        return PirateUi::text("Odzyskiwanie AdGuard");

    if (state == "ERROR")
        return PirateUi::text("Awaria DNS");

    if (state == "STALE")
        return PirateUi::text("Nieaktualne dane");

    return PirateUi::text("Nieznany");
}

inline void updateLabel(QLabel *label)
{
    Status status = readStatus();

    const char *level = "warning";

    if (status.state == "ONLINE")
        level = "success";

    if (status.state == "ERROR" ||
        status.state == "FALLBACK")
        level = "error";

    PirateUi::role(label, "status");
    PirateUi::severity(label, level);

    label->setText(
        "WATCHDOG DNS / ADGUARD HOME\n\n"
        "Status: " + stateName(status.state) +
        PirateUi::text("\nAktualny DNS: ") + status.dns +
        PirateUi::text("\nNieudane kontrole: ") +
        status.failures + " / 3" +
        PirateUi::text("\nOstatnia kontrola: ") + status.updated +
        PirateUi::text("\nPowiadomienia: włączone"));
}

inline void notify(
    const QString &title,
    const QString &message,
    const QString &urgency = "normal")
{
    QProcess::startDetached(
        "/usr/bin/notify-send",
        {
            "--app-name=Pirate-Box",
            "--urgency=" + urgency,
            "--icon=network-wireless",
            title,
            message
        });
}

inline void startNotifications(QApplication *app)
{
    auto *timer = new QTimer(app);

    QObject::connect(
        timer, &QTimer::timeout,
        app, [previous = QString()]() mutable {

        Status status = readStatus();

        if (status.state == previous)
            return;

        if (status.state == "UNKNOWN" &&
            previous.isEmpty())
            return;

        if (status.state == "ONLINE") {

            if (!previous.isEmpty()) {
                notify(
                    PirateUi::text("AdGuard Home odzyskany"),
                    PirateUi::text("Przywrócono lokalny serwer DNS."));
            }

        } else if (status.state == "FALLBACK") {

            notify(
                PirateUi::text("Awaryjny DNS"),
                PirateUi::text("AdGuard nie działa. Używany jest "
                "publiczny DNS Cloudflare."),
                "critical");

        } else if (status.state == "WARNING") {

            notify(
                PirateUi::text("Problem z AdGuard Home"),
                PirateUi::text("Watchdog wykrył brak odpowiedzi DNS."));

        } else if (status.state == "ERROR") {

            notify(
                PirateUi::text("Awaria DNS"),
                PirateUi::text("Sprawdź połączenie internetowe "
                "i stan AdGuard Home."),
                "critical");

        } else if (status.state == "STALE") {

            notify(
                "Watchdog DNS",
                PirateUi::text("Brak aktualnych wyników kontroli."));

        }

        previous = status.state;
    });

    timer->start(5000);
}

}
