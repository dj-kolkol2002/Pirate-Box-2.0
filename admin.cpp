#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>

namespace {
int fail(const QString &message) {
    QTextStream(stderr) << message << '\n';
    return 2;
}

bool matches(const QString &value, const QString &pattern) {
    return QRegularExpression(pattern).match(value).hasMatch();
}

int run(const QString &program, const QStringList &arguments) {
    QProcess process;
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    process.start(program, arguments);
    if (!process.waitForStarted())
        return fail(QString("Nie udało się uruchomić: %1").arg(program));
    process.waitForFinished(-1);
    return process.exitStatus() == QProcess::NormalExit ? process.exitCode() : 1;
}

bool installedLocale(const QString &locale) {
    QProcess process;
    process.start("locale", {"-a"});
    if (!process.waitForFinished())
        return false;
    return QString::fromUtf8(process.readAllStandardOutput())
        .split('\n', Qt::SkipEmptyParts).contains(locale, Qt::CaseInsensitive);
}
}

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    const QStringList arguments = app.arguments().sliced(1);
    if (arguments.isEmpty())
        return fail("Brak operacji.");
    const QString operation = arguments.first();
    const QStringList values = arguments.sliced(1);

    if (operation == "set-locale") {
        if (values.size() != 1) return fail("Nieprawidłowa liczba argumentów.");
        const QString locale = values.first();
        if (!matches(locale, "^[A-Za-z0-9_.@-]+$") || !installedLocale(locale))
            return fail("Wybrany język nie jest zainstalowany.");
        return run("localectl", {"set-locale", "LANG=" + locale});
    }
    if (operation == "set-timezone") {
        if (values.size() != 1) return fail("Nieprawidłowa liczba argumentów.");
        const QString zone = values.first();
        if (zone.startsWith('/') || zone.contains("..") || zone.contains("//")
            || !QFileInfo::exists("/usr/share/zoneinfo/" + zone))
            return fail("Nieznana strefa czasowa.");
        return run("timedatectl", {"set-timezone", zone});
    }
    if (operation == "set-hostname") {
        if (values.size() != 1) return fail("Nieprawidłowa liczba argumentów.");
        const QString host = values.first();
        if (!matches(host, "^[A-Za-z0-9]([A-Za-z0-9-]{0,61}[A-Za-z0-9])?$"))
            return fail("Nazwa hosta może zawierać litery, cyfry i myślniki (do 63 znaków).");
        return run("hostnamectl", {"set-hostname", host});
    }
    if (operation == "wifi-connect") {
        if (values.size() != 1 || values.first().isEmpty() || values.first().size() > 128)
            return fail("Nieprawidłowa nazwa sieci.");
        QTextStream input(stdin);
        const QString password = input.readLine();
        if (password.size() > 256)
            return fail("Nieprawidłowe hasło.");
        QStringList nmcli{"--wait", "30", "device", "wifi", "connect", values.first()};
        if (!password.isEmpty()) nmcli << "password" << password;
        return run("nmcli", nmcli);
    }
    if (operation == "set-service") {
        if (values.size() != 2) return fail("Nieprawidłowa liczba argumentów.");
        const QString service = values.first();
        if (!QStringList{"ssh", "smbd", "avahi-daemon", "bluetooth"}.contains(service))
            return fail("Ta usługa nie może być zmieniona z Pirate-Box.");
        if (values.at(1) == "enable") return run("systemctl", {"enable", "--now", service});
        if (values.at(1) == "disable") return run("systemctl", {"disable", "--now", service});
        return fail("Nieprawidłowy stan usługi.");
    }
    return fail("Nieznana operacja.");
}
