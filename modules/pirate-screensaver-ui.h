#pragma once
#include "../ui/components.h"
#include <QGroupBox>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QProcess>
#include <QLocale>
#include <QDir>
#include <QRegularExpression>
#include <QVariant>
#include <initializer_list>

namespace PirateScreensaver {
inline QWidget *makeGroup(QWidget *parent) {
    const bool pl = QLocale().language() == QLocale::Polish;
    auto t = [pl](const char *a, const char *b) { return QString::fromUtf8(pl ? a : b); };
    auto *box = new QGroupBox(t("Wygaszacz ekranu", "Screensaver"), parent);
    box->setObjectName("settingsGroup");
    auto *layout = new QVBoxLayout(box);
    auto *enabled = new QCheckBox(t("Automatyczny wygaszacz", "Automatic screensaver"), box);
    auto *duration = new QComboBox(box);
    duration->addItem(t("30 sekund (test)", "30 seconds (test)"), 30);
    for (int mins : {1, 3, 5, 10, 15, 30, 60})
        duration->addItem(t("%1 min", "%1 min").arg(mins), mins * 60);
    auto *form = new QFormLayout;
    form->addRow(t("Czas bezczynności:", "Idle timeout:"), duration);
    auto *apply = new QPushButton(t("Zastosuj ustawienia", "Apply settings"), box);
    auto *preview = new QPushButton(t("Podgląd wygaszacza (10 s)", "Preview screensaver (10 s)"), box);
    auto *status = new QLabel(box);
    status->setWordWrap(true);
    status->setObjectName("hint");
    layout->addWidget(enabled); layout->addLayout(form);
    layout->addWidget(apply); layout->addWidget(preview); layout->addWidget(status);
    const QString helper = QDir::homePath() + "/.local/bin/pirate-screensaver-settings";
    auto *proc = new QProcess(box);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    QProcess reader;
    reader.start(helper, {"get"});
    bool loaded = false;
    if (reader.waitForFinished(2000) && reader.exitStatus() == QProcess::NormalExit && reader.exitCode() == 0) {
        auto match = QRegularExpression("^([01]) ([0-9]+)$").match(QString::fromUtf8(reader.readAllStandardOutput()).trimmed());
        if (match.hasMatch()) {
            int secs = match.captured(2).toInt();
            int ix = duration->findData(secs);
            if (ix < 0) { duration->addItem(t("%1 s (obecnie)", "%1 s (current)").arg(secs), secs); ix = duration->count() - 1; }
            duration->setCurrentIndex(ix);
            enabled->setChecked(match.captured(1) == "1");
            loaded = true;
        }
    }
    if (!loaded) status->setText(t("Nie można odczytać obecnej konfiguracji. Zapis zablokowany.", "Cannot read current configuration. Saving disabled."));
    apply->setEnabled(loaded); enabled->setEnabled(loaded); duration->setEnabled(loaded && enabled->isChecked());
    QObject::connect(enabled, &QCheckBox::toggled, duration, &QComboBox::setEnabled);
    auto finish = [=](bool ok) {
        const bool test = proc->property("preview").toBool();
        const QString output = QString::fromUtf8(proc->readAll()).trimmed();
        status->setText(ok ? (test ? t("Podgląd zakończony.", "Preview finished.") : t("Zapisano. Ustawienia działają od teraz.", "Saved. Settings are active now.")) : t("Błąd: ", "Error: ") + (output.isEmpty() ? proc->errorString() : output));
        enabled->setEnabled(loaded); duration->setEnabled(loaded && enabled->isChecked());
        apply->setEnabled(loaded); preview->setEnabled(true);
    };
    QObject::connect(proc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), box, [=](int code, QProcess::ExitStatus state) { finish(code == 0 && state == QProcess::NormalExit); });
    QObject::connect(proc, &QProcess::errorOccurred, box, [=](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) finish(false); });
    auto run = [=](bool test) {
        if (proc->state() != QProcess::NotRunning) return;
        proc->setProperty("preview", test);
        enabled->setEnabled(false); duration->setEnabled(false); apply->setEnabled(false); preview->setEnabled(false);
        status->setText(test ? t("Podgląd przez 10 sekund…", "Preview for 10 seconds…") : t("Zapisywanie…", "Saving…"));
        if (test) proc->start(helper, {"preview"});
        else proc->start(helper, {"set", enabled->isChecked() ? "1" : "0", QString::number(duration->currentData().toInt())});
    };
    QObject::connect(apply, &QPushButton::clicked, box, [=] { run(false); });
    QObject::connect(preview, &QPushButton::clicked, box, [=] { run(true); });
    return box;
}
}
