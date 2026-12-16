#pragma once
#include "../ui/components.h"
#include <QDialog>
#include <QCloseEvent>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QGroupBox>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace PirateUpdate {
class Dialog final : public QDialog {
public:
    explicit Dialog(QWidget *parent) : QDialog(parent) {
        setWindowTitle("Pirate-Box — " + t("Aktualizacje", "Updates"));
        auto *layout = PirateUi::dialogLayout(*this, "settings");
        auto *heading = new QLabel(t("Aktualizacje systemu Debian", "Debian system updates"), this);
        heading->setObjectName("pageTitle");
        layout->addWidget(heading);
        status = new QLabel(t("Sprawdź dostępne aktualizacje.", "Check for available updates."), this);
        status->setWordWrap(true);
        layout->addWidget(status);
        auto *buttons = new QHBoxLayout;
        check = new QPushButton(t("Sprawdź aktualizacje", "Check for updates"), this);
        upgrade = new QPushButton(t("Zainstaluj aktualizacje", "Install updates"), this);
        close = new QPushButton(t("Powrót", "Back"), this);
        upgrade->setEnabled(false);
        for (auto *b : {check, upgrade, close}) buttons->addWidget(b);
        layout->addLayout(buttons);
        log = new QPlainTextEdit(this);
        log->setReadOnly(true);
        log->setAccessibleName(t("Przebieg aktualizacji", "Update log"));
        PirateUi::role(status, "status");
        layout->addWidget(log, 1);
        auto *hint = new QLabel(t("Nie wyłączaj urządzenia podczas instalacji. Usługi mogą zostać chwilowo zrestartowane.", "Do not power off during installation. Services may restart briefly."), this);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        proc.setProcessChannelMode(QProcess::MergedChannels);
        timer.setInterval(750);
        connect(&timer, &QTimer::timeout, this, [this] { readLog(); });
        connect(check, &QPushButton::clicked, this, [this] { start("check"); });
        connect(upgrade, &QPushButton::clicked, this, [this] {
            if (PirateUi::question(this, t("Potwierdzenie", "Confirmation"),
                    t("Zainstalować aktualizacje APT? Nie wyłączaj urządzenia. Docker i inne usługi mogą zostać chwilowo zrestartowane.",
                      "Install APT updates? Do not power off. Docker and other services may restart briefly."),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
                start("upgrade");
        });
        connect(close, &QPushButton::clicked, this, &QDialog::reject);
        connect(&proc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this](int code, QProcess::ExitStatus state) { finish(state == QProcess::NormalExit && code == 0); });
        connect(&proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) finish(false);
        });
        check->setFocus();
    }
    void done(int result) override { if (!busy) QDialog::done(result); }
protected:
    void closeEvent(QCloseEvent *event) override {
        if (busy) event->ignore(); else QDialog::closeEvent(event);
    }
private:
    static QString t(const char *pl, const char *en) {
        return QString::fromUtf8(QLocale().language() == QLocale::Polish ? pl : en);
    }
    void readLog() {
        QFileInfo info(logPath);
        if (!info.exists()) return;
        if (!logStarted && info.lastModified() == before) return;
        QFile file(logPath);
        if (!file.open(QIODevice::ReadOnly)) return;
        logStarted = true;
        if (file.size() > 262144) file.seek(file.size() - 262144);
        const QString content = QString::fromUtf8(file.readAll());
        if (content != lastLog) {
            lastLog = content;
            log->setPlainText(content);
            log->verticalScrollBar()->setValue(log->verticalScrollBar()->maximum());
        }
    }
    void start(const QString &action) {
        if (busy) return;
        mode = action;
        before = QFileInfo(logPath).lastModified();
        logStarted = false;
        lastLog.clear();
        log->clear();
        busy = true;
        check->setEnabled(false);
        upgrade->setEnabled(false);
        close->setEnabled(false);
        status->setText(t("Oczekiwanie na autoryzację / wykonywanie zadania…", "Waiting for authorization / running task…"));
        proc.start("/usr/bin/pkexec", {"--disable-internal-agent", "/usr/local/sbin/pirate-update", action});
        timer.start();
    }
    void finish(bool ok) {
        if (!busy) return;
        timer.stop();
        readLog();
        QString output = QString::fromUtf8(proc.readAll());
        if (!ok) {
            if (!output.trimmed().isEmpty()) log->appendPlainText(output);
            else if (!logStarted) log->appendPlainText(proc.errorString());
        }
        busy = false;
        check->setEnabled(true);
        close->setEnabled(true);
        upgrade->setEnabled(ok && mode == "check");
        if (!ok) status->setText(t("Operacja nie powiodła się lub została anulowana. Sprawdź log.", "Operation failed or was cancelled. See the log."));
        else if (mode == "check") status->setText(t("Sprawdzanie zakończone. Przejrzyj listę pakietów przed instalacją.", "Check complete. Review package list before installing."));
        else if (QFileInfo::exists("/run/reboot-required")) status->setText(t("Aktualizacje zakończone. Wymagany restart systemu.", "Updates completed. System reboot required."));
        else status->setText(t("Aktualizacje zakończone. Po aktualizacji jądra zalecany jest restart.", "Updates completed. Reboot recommended after a kernel update."));
    }
    QLabel *status = nullptr;
    QPushButton *check = nullptr, *upgrade = nullptr, *close = nullptr;
    QPlainTextEdit *log = nullptr;
    QProcess proc;
    QTimer timer;
    bool busy = false, logStarted = false;
    QString mode, lastLog;
    QDateTime before;
    const QString logPath = "/var/log/pirate-update/task.log";
};
inline QWidget *makeGroup(QWidget *parent) {
    const bool pl = QLocale().language() == QLocale::Polish;
    auto *box = new QGroupBox(pl ? PirateUi::text("Aktualizacje systemu") : "System updates", parent);
    box->setObjectName("settingsGroup");
    auto *layout = new QVBoxLayout(box);
    auto *button = new QPushButton(pl ? PirateUi::text("Otwórz menedżer aktualizacji") : "Open update manager", box);
    layout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, box, [box] {
        Dialog dialog(box);
        dialog.exec();
    });
    return box;
}
}
