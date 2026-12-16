#include <QApplication>
#include <QDir>
#include <QProcess>
#include <QSettings>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QTest>
#include <QTimer>
#include <QDBusVariant>
#include "../ui/bluetooth-panel.h"
#include "fake-bluetooth.h"
#include "../ui/audio-output-panel.h"
#include "fake-audio-output.h"
#include <optional>

// Compile the actual UI against an inert process boundary. These overloads
// NEVER forward to QProcess: opening a page cannot launch any system command.
// The production binary does not contain this class or a test/preview mode.
class PresentationProcess final : public QProcess {
public:
    using QProcess::QProcess;
    inline static QStringList requests;
    struct Reply {
        QString program;
        QStringList arguments;
        QByteArray output, error;
        bool started = true;
        int code = 0;
        bool hold = false;
        bool completed = true;
    };
    inline static QList<Reply> replies;
    inline static PresentationProcess *heldPlayer = nullptr;
    std::optional<Reply> reply;
    bool holding = false;
    void start(const QString &program, const QStringList &arguments = {},
               QIODevice::OpenMode = QIODevice::ReadWrite) {
        requests << program + " " + arguments.join(' ');
        if (!replies.isEmpty() && replies.first().program == program && replies.first().arguments == arguments) {
            reply = replies.takeFirst();
            holding = reply->hold;
            if (holding) heldPlayer = this;
        }
    }
    void start(QIODevice::OpenMode = QIODevice::ReadWrite) {
        requests << program() + " " + arguments().join(' ');
    }
    bool waitForStarted(int = 30000) { return reply && reply->started; }
    bool waitForFinished(int = 30000) { return reply && reply->completed; }
    QByteArray readAll() { return reply ? reply->output + (processChannelMode() == MergedChannels ? reply->error : QByteArray()) : QByteArray(); }
    QByteArray readAllStandardOutput() { return reply ? reply->output : QByteArray(); }
    QByteArray readAllStandardError() { return reply ? reply->error : QByteArray(); }
    int exitCode() const { return reply ? reply->code : QProcess::exitCode(); }
    QProcess::ExitStatus exitStatus() const { return reply ? NormalExit : QProcess::exitStatus(); }
    QProcess::ProcessState state() const { return holding ? Running : QProcess::state(); }
    void kill() {
        if (holding) finishHeld(9, CrashExit);
    }
    void finishHeld(int code = 0, QProcess::ExitStatus status = NormalExit) {
        holding = false;
        if (heldPlayer == this) heldPlayer = nullptr;
        emit finished(code, status);
    }
    ~PresentationProcess() override { if (heldPlayer == this) heldPlayer = nullptr; }
    qint64 write(const QByteArray &data) { return data.size(); }
    static bool startDetached(const QString &program, const QStringList &arguments = {},
                              const QString & = {}, qint64 * = nullptr) {
        requests << program + " " + arguments.join(' ');
        return false;
    }
};

#define QProcess PresentationProcess
// The retired dialog is tested in isolation, not included by the launcher.
#include "../modules/audio-ui.h"
#define main pirateBoxProductionEntryPoint
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsubobject-linkage"
#include "../main.cpp"
#pragma GCC diagnostic pop
#undef main
#undef QProcess

class PaintCounter final : public QObject {
public:
    int paints = 0;
    bool eventFilter(QObject *, QEvent *event) override {
        if (event->type() == QEvent::Paint) ++paints;
        return false;
    }
};

class UiTests final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QLocale::setDefault(QLocale("pl_PL"));
        PirateBluetooth::setServiceFactory([](QObject *parent) { return new FakeBluetooth(parent); });
        PirateAudioOutput::setServiceFactory([](QObject *parent) { return new FakeAudioOutput(parent); });
        PirateUi::applyTheme(true);
        m_navigation = new PirateUi::Navigation(this);
        QCOMPARE(qApp->primaryScreen()->devicePixelRatio(),
                 qEnvironmentVariable("PIRATE_TEST_DPR", "1").toDouble());
    }

    void englishCatalogAndUserData() {
        const QLocale previous;
        const auto restore = qScopeGuard([&] { QLocale::setDefault(previous); });
        QLocale::setDefault(QLocale("en_US"));
        QVERIFY(PirateUi::englishCatalog().size() >= 600);
        QCOMPARE(PirateUi::text("Dźwięk"), QString("Audio"));
        QCOMPARE(PirateUi::text("Nie"), QString("No"));
        QCOMPARE(PirateUi::text("Bateria · %1%").arg(82), QString("Battery · 82%"));
        QVERIFY(PirateBluetooth::errorText("org.bluez.Error.NotReady").contains("adapter"));
        const auto outputs = PirateAudioOutput::parseOutputs(
            R"([{"name":"test","description":"Ustawienia","volume":{"mono":{"value":32768}}}])");
        QCOMPARE(outputs.first().description, QString("Ustawienia")); // User data, not a UI template.
        QCOMPARE(outputs.first().kind, QString("Audio output"));
        PirateBluetooth::Device device;
        device.name = "Urządzenia Bluetooth";
        QCOMPARE(PirateBluetooth::deviceName(device), device.name);
        QLocale::setDefault(QLocale("pl_PL"));
        QCOMPARE(PirateUi::text("Dźwięk"), QString("Dźwięk"));
    }

    void tvGardenTileTranslation_data() {
        QTest::addColumn<QString>("locale");
        QTest::addColumn<QString>("description");
        QTest::newRow("english-us") << QString("en_US") << QString("Polish and international live TV");
        QTest::newRow("english-gb") << QString("en_GB") << QString("Polish and international live TV");
        QTest::newRow("polish") << QString("pl_PL") << QString("Polska i światowa telewizja na żywo");
    }

    void tvGardenTileTranslation() {
        QFETCH(QString, locale);
        QFETCH(QString, description);
        const QLocale previous;
        QLocale::setDefault(QLocale(locale));
        PirateUi::EnglishTranslator translator;
        qApp->installTranslator(&translator);
        const auto restore = qScopeGuard([&] {
            qApp->removeTranslator(&translator);
            QLocale::setDefault(previous);
        });
        // Installed tile metadata differs from the protected source apps.json.
        // Keep this fixture in memory; never rewrite either configuration.
        const QString source = "Polska i światowa telewizja na żywo";
        QCOMPARE(pirateTranslate(source), description);
        QCOMPARE(pirateTranslate("TV Garden"), QString("TV Garden"));
        AppTile tile(pirateTranslate("TV Garden"), pirateTranslate(source), "film", QColor("#4f75d9"));
        QCOMPARE(tile.accessibleName(), QString("TV Garden"));
        QCOMPARE(tile.accessibleDescription(), description);
        // Unknown custom descriptions must still pass through untouched.
        const QString custom = "Moja własna telewizja — TV Garden";
        QCOMPARE(pirateTranslate(custom), custom);
    }

    void englishHomeAndSettings_data() {
        QTest::addColumn<QString>("locale");
        QTest::newRow("english-us") << QString("en_US");
        QTest::newRow("english-gb") << QString("en_GB");
    }

    void englishHomeAndSettings() {
        QFETCH(QString, locale);
        const QLocale previous;
        PirateUi::EnglishTranslator translator;
        QLocale::setDefault(QLocale(locale));
        qApp->installTranslator(&translator);
        const auto restore = qScopeGuard([&] {
            qApp->removeTranslator(&translator);
            QLocale::setDefault(previous);
            PirateUi::applyTheme(true);
        });
        Launcher launcher;
        launcher.resize(qApp->primaryScreen()->size());
        launcher.show();
        launcher.activateWindow();
        QTest::qWait(20);
        AppTile *settings = nullptr;
        for (auto *tile : launcher.findChildren<AppTile *>())
            if (tile->accessibleName() == "Settings") settings = tile;
        QVERIFY(settings);
        QCOMPARE(launcher.findChild<QLabel *>("subtitle")->text(), QString("Your entertainment center"));
        if (locale == "en_US")
            QVERIFY(launcher.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + "/english-home.png"));
        settings->click();
        auto *sidebar = launcher.findChild<PirateUi::Sidebar *>();
        QVERIFY(sidebar);
        const QStringList expected = {"Display and\nappearance", "Audio and Bluetooth", "Network and access",
                                     "Drives and devices", "System", "Status and\ndiagnostics", "Protection and\nrecovery"};
        QCOMPARE(sidebar->count(), expected.size());
        for (int page = 0; page < expected.size(); ++page) {
            sidebar->setCurrentRow(page);
            QTest::qWait(160);
            QCOMPARE(sidebar->item(page)->text(), expected[page]);
            for (auto *widget : launcher.findChildren<QWidget *>()) {
                if (!widget->isVisible()) continue;
                QString value;
                if (auto *label = qobject_cast<QLabel *>(widget)) value = label->text();
                if (auto *button = qobject_cast<QAbstractButton *>(widget)) value = button->text();
                if (auto *group = qobject_cast<QGroupBox *>(widget)) value = group->title();
                const auto translated = PirateUi::englishCatalog().value(value);
                QVERIFY2(translated.isEmpty() || translated == value, qPrintable("Untranslated: " + value));
            }
            if (locale == "en_US")
                QVERIFY(launcher.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                        QString("/english-settings-%1.png").arg(page)));
        }
    }

    void englishModules_data() {
        QTest::addColumn<int>("module");
        for (int i = 0; i < 15; ++i) QTest::newRow(qPrintable(QString::number(i))) << i;
    }

    void englishModules() {
        QFETCH(int, module);
        const QLocale previous;
        QLocale::setDefault(QLocale("en_GB"));
        PirateUi::EnglishTranslator translator;
        qApp->installTranslator(&translator);
        const auto restore = qScopeGuard([&] {
            qApp->removeTranslator(&translator);
            QLocale::setDefault(previous);
        });
        QWidget parent;
        parent.show();
        bool inspected = false;
        QTimer::singleShot(20, &parent, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            const auto close = qScopeGuard([&] { dialog->QDialog::done(QDialog::Rejected); });
            for (auto *widget : dialog->findChildren<QWidget *>()) {
                if (!widget->isVisible()) continue;
                QString value;
                if (auto *label = qobject_cast<QLabel *>(widget)) value = label->text();
                if (auto *button = qobject_cast<QAbstractButton *>(widget)) value = button->text();
                if (auto *group = qobject_cast<QGroupBox *>(widget)) value = group->title();
                const auto translated = PirateUi::englishCatalog().value(value);
                QVERIFY2(translated.isEmpty() || translated == value, qPrintable("Untranslated: " + value));
            }
            QVERIFY(!dialog->windowTitle().contains(QRegularExpression("[ąćęłńóśźżĄĆĘŁŃÓŚŹŻ]")));
            if (module == 0 || module == 14)
                QVERIFY(dialog->grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                        QString("/english-module-%1.png").arg(module)));
            inspected = true;
        });
        switch (module) {
        case 0: PirateAudioOutput::open(&parent); break;
        case 1: PirateDisplay::open(&parent); break;
        case 2: PirateNetwork::open(&parent); break;
        case 3: PirateUsb::open(&parent); break;
        case 4: PirateDiskManager::open(&parent); break;
        case 5: PirateSystemInfo::open(&parent); break;
        case 6: PirateMonitor::open(&parent); break;
        case 7: PirateDiagnostics::open(&parent); break;
        case 8: PirateNotifications::open(&parent); break;
        case 9: PirateAdguardBackup::open(&parent); break;
        case 10: PirateRecovery::open(&parent, "not-a-production-config.json"); break;
        case 11: pirateOpenWatchdog(&parent); break;
        case 12: { PirateUpdate::Dialog dialog(&parent); dialog.exec(); break; }
        case 13: PirateSpeedtest::open(&parent); break;
        case 14: PirateBluetooth::open(&parent); break;
        }
        QVERIFY(inspected);
    }

    void englishConfirmation() {
        const QLocale previous;
        const auto restore = qScopeGuard([&] { QLocale::setDefault(previous); });
        QLocale::setDefault(QLocale("en_US"));
        PirateUi::Confirmation dialog;
        dialog.setWindowTitle(PirateUi::text("Potwierdź zmianę"));
        dialog.setText(PirateUi::text("Usunąć dotychczasowe powiadomienia?"));
        dialog.show();
        QTest::qWait(20);
        QCOMPARE(dialog.button(QMessageBox::No)->text(), QString("No"));
        QCOMPARE(dialog.button(QMessageBox::Yes)->text(), QString("Yes"));
        QCOMPARE(dialog.text(), QString("Delete previous notifications?"));
        QVERIFY(dialog.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + "/english-confirmation.png"));
        QTest::keyClick(dialog.button(QMessageBox::No), Qt::Key_Return);
        QCOMPARE(dialog.result(), int(QMessageBox::No));
    }

    void svgResources() {
        for (const QString &name : {"app", "film", "play", "skull", "music", "globe",
                                    "steam", "game", "folder", "shield", "terminal",
                                    "speedtest", "settings", "display", "audio", "disk",
                                    "bell", "activity", "power", "restart", "check", "check-light", "chevron-down",
                                    "bluetooth", "headphones", "keyboard"}) {
            const QPixmap image = PirateUi::icon(name).pixmap({64, 64});
            QVERIFY2(!image.isNull(), qPrintable(name));
            const QImage rgba = image.toImage();
            bool painted = false;
            for (int y = 0; y < rgba.height(); ++y)
                for (int x = 0; x < rgba.width(); ++x)
                    painted |= qAlpha(rgba.pixel(x, y)) != 0;
            QVERIFY2(painted, qPrintable(name));
        }
        QVERIFY(!PirateUi::icon("unknown-custom-application").pixmap({32, 32}).isNull());
    }

    void tokensAndScale() {
        for (const QSize size : {QSize(1920, 1080), QSize(3840, 2160),
                                  QSize(2560, 1440), QSize(1280, 720)}) {
            for (bool dark : {true, false}) {
                PirateUi::applyTheme(dark, size);
                QVERIFY(!qApp->styleSheet().contains('@'));
                QVERIFY(PirateUi::px(24) >= 16);
                QVERIFY(PirateUi::color("text") != PirateUi::color("background"));
            }
        }
        PirateUi::applyTheme(true);
    }

    void buttonAndEditorNavigation() {
        QWidget window;
        auto *layout = new QVBoxLayout(&window);
        auto *first = new QPushButton("Pierwszy");
        auto *edit = new QLineEdit("Tekst");
        auto *last = new QPushButton("Ostatni");
        layout->addWidget(first);
        layout->addWidget(edit);
        layout->addWidget(last);
        window.show();
        window.activateWindow();
        first->setFocus();
        QTRY_VERIFY(first->hasFocus());
        QSignalSpy clicks(first, &QPushButton::clicked);
        QTest::keyClick(first, Qt::Key_Select);
        QCOMPARE(clicks.count(), 1);
        QKeyEvent repeated(QEvent::KeyPress, Qt::Key_Select, Qt::NoModifier, {}, true);
        QApplication::sendEvent(first, &repeated);
        QCOMPARE(clicks.count(), 1);
        QTest::keyClick(first, Qt::Key_Down);
        QTRY_VERIFY(edit->hasFocus());
        edit->setCursorPosition(2);
        QTest::keyClick(edit, Qt::Key_Left);
        QCOMPARE(edit->cursorPosition(), 1);
        QVERIFY(edit->hasFocus());
        QTest::keyClick(edit, Qt::Key_Down);
        QTRY_VERIFY(last->hasFocus());
    }

    void actualHomeAndSettings() {
        Launcher launcher;
        launcher.resize(qApp->primaryScreen()->geometry().size());
        launcher.show();
        launcher.activateWindow();
        QTest::qWait(160);
        const auto tiles = launcher.findChildren<AppTile *>();
        QCOMPARE(tiles.size(), 12);
        tiles.first()->setFocus();
        QTRY_VERIFY(tiles.first()->hasFocus());
        QTest::keyClick(tiles.first(), Qt::Key_Right);
        QTRY_VERIFY(tiles.at(1)->hasFocus());
        QCOMPARE(launcher.findChild<QLabel *>("spotlight")->text(), QString("YouTube"));
        QTest::keyClick(tiles.at(1), Qt::Key_Down);
        QTRY_VERIFY(tiles.at(5)->hasFocus());
        QTest::keyClick(tiles.at(5), Qt::Key_Up);
        QTRY_VERIFY(tiles.at(1)->hasFocus());
        QVERIFY(launcher.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + "/home.png"));
        auto *settingsTile = tiles.last();
        QTest::keyClick(settingsTile, Qt::Key_Select);
        auto *sidebar = launcher.findChild<PirateUi::Sidebar *>();
        QVERIFY(sidebar);
        QTRY_VERIFY(sidebar->isVisible());
        QCOMPARE(sidebar->count(), 7);
        for (int i = 0; i < sidebar->count(); ++i) {
            sidebar->setCurrentRow(i);
            QTest::qWait(160);
            for (auto *button : launcher.findChildren<QPushButton *>()) {
                if (!button->isVisible() || button->property("uiRole").toString() != "action") continue;
                QVERIFY2(button->height() >= PirateUi::px(112),
                         qPrintable(QString("height=%1 hint=%2 minimum=%3 maximum=%4 scale=%5")
                                    .arg(button->height()).arg(button->sizeHint().height())
                                    .arg(button->minimumHeight()).arg(button->maximumHeight())
                                    .arg(PirateUi::scaleStorage())));
                for (auto *text : button->findChildren<QLabel *>())
                    if (!text->text().isEmpty())
                        QVERIFY2(text->height() >= text->fontMetrics().height(), qPrintable(text->text()));
            }
            QVERIFY(launcher.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                                         QString("/settings-%1.png").arg(i)));
        }
        sidebar->setCurrentRow(3);
        QTest::keyClick(sidebar, Qt::Key_Right);
        QTRY_VERIFY(qobject_cast<QPushButton *>(QApplication::focusWidget()));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Back);
        QTRY_VERIFY(tiles.last()->isVisible());
        QTRY_VERIFY(tiles.last()->hasFocus());

        const auto areas = launcher.findChildren<QScrollArea *>();
        for (auto *area : areas)
            QVERIFY2(area->horizontalScrollBar()->maximum() == 0, "Horizontal overflow");
        PirateUi::applyTheme(false);
        QVERIFY(launcher.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + "/home-light.png"));
        QTest::keyClick(tiles.last(), Qt::Key_Select);
        sidebar->setCurrentRow(0);
        QTest::qWait(160);
        QVERIFY(launcher.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + "/settings-light.png"));
        PirateUi::applyTheme(true);
    }

    void remoteComboBoxSelection() {
        QWidget window;
        auto *layout = new QVBoxLayout(&window);
        auto *combo = new QComboBox;
        combo->addItems({"Pierwsza opcja", "Druga opcja"});
        layout->addWidget(combo);
        window.show();
        window.activateWindow();
        combo->setFocus();
        QTest::keyClick(combo, Qt::Key_Select);
        QTRY_VERIFY(QApplication::activePopupWidget());
        QTest::keyClick(combo->view(), Qt::Key_Down);
        QTest::keyClick(combo->view(), Qt::Key_Select);
        QTRY_VERIFY(!QApplication::activePopupWidget());
        QCOMPARE(combo->currentIndex(), 1);
    }

    void sharedConfirmations_data() {
        QTest::addColumn<bool>("dark");
        QTest::addColumn<bool>("apply");
        QTest::addColumn<QString>("response");
        for (bool dark : {true, false})
            for (bool apply : {true, false})
                for (const QString &response : {"enter", "back", "escape", "accept"})
                    QTest::newRow(qPrintable(QString("%1-%2-%3").arg(dark ? "dark" : "light",
                        apply ? "apply" : "yes", response))) << dark << apply << response;
    }

    void sharedConfirmations() {
        QFETCH(bool, dark);
        QFETCH(bool, apply);
        QFETCH(QString, response);
        QWidget parent;
        auto *layout = new QVBoxLayout(&parent);
        auto *invoker = new QPushButton("Otwórz potwierdzenie", &parent);
        layout->addWidget(invoker);
        parent.show();
        parent.activateWindow();
        invoker->setFocus();
        PirateUi::applyTheme(dark);
        const QString title = "Potwierdzenie operacji";
        const QString text = "Czy kontynuować wybraną operację?\nZmiana wymaga potwierdzenia.";
        bool inspected = false;
        QTimer::singleShot(20, &parent, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            const auto cleanup = qScopeGuard([&] { if (dialog->isVisible()) dialog->reject(); });
            QCOMPARE(dialog->objectName(), QString("globalConfirmation"));
            QVERIFY(dialog->windowFlags().testFlag(Qt::FramelessWindowHint));
            QVERIFY(dialog->windowState().testFlag(Qt::WindowFullScreen));
            auto *cancel = dialog->findChild<QPushButton *>("confirmationCancel");
            auto *accept = dialog->findChild<QPushButton *>("confirmationAccept");
            auto *card = dialog->findChild<QFrame *>("confirmationCard");
            QVERIFY(cancel && accept && card);
            QVERIFY(cancel->hasFocus());
            QVERIFY(cancel->isDefault());
            QVERIFY(!accept->isDefault());
            QCOMPARE(cancel->text(), apply ? QString("Anuluj") : QString("Nie"));
            QCOMPARE(accept->text(), apply ? QString("Zastosuj") : QString("Tak"));
            QCOMPARE(dialog->findChild<QLabel *>("confirmationMessage")->text(), text);
            QCOMPARE(dialog->findChild<QLabel *>("confirmationTitle")->text(), title);
            QVERIFY(dialog->rect().contains(QRect(card->mapTo(dialog, QPoint()), card->size())));
            if (response == "escape")
                QVERIFY(dialog->grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                    QString("/shared-confirm-%1-%2.png").arg(apply ? "apply" : "yes", dark ? "dark" : "light")));
            inspected = true;
            if (response == "accept") {
                QTest::keyClick(cancel, Qt::Key_Right);
                QVERIFY(accept->hasFocus());
                QKeyEvent repeated(QEvent::KeyPress, Qt::Key_Select, Qt::NoModifier, {}, true);
                QApplication::sendEvent(accept, &repeated);
                QVERIFY(dialog->isVisible());
                QTest::keyClick(accept, Qt::Key_Select);
            } else {
                QTest::keyClick(cancel, response == "enter" ? Qt::Key_Return
                    : response == "back" ? Qt::Key_Back : Qt::Key_Escape);
            }
        });
        const auto result = PirateUi::question(&parent, title, text,
            apply ? QMessageBox::StandardButtons(QMessageBox::Apply | QMessageBox::Cancel)
                  : QMessageBox::StandardButtons(QMessageBox::Yes | QMessageBox::No),
            apply ? QMessageBox::Cancel : QMessageBox::No);
        QVERIFY(inspected);
        QCOMPARE(int(result), int(response == "accept" ? (apply ? QMessageBox::Apply : QMessageBox::Yes)
                                                    : (apply ? QMessageBox::Cancel : QMessageBox::No)));
        QTRY_VERIFY(invoker->hasFocus());
        PirateUi::applyTheme(true);
    }

    void timedConfirmationRetainsCustomButtons() {
        PirateUi::Confirmation dialog;
        dialog.setWindowTitle("Potwierdź ustawienia");
        dialog.setText("Czy obraz jest wyświetlany prawidłowo?\nPotwierdź w ciągu 15 sekund.");
        dialog.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        dialog.button(QMessageBox::Yes)->setText("Zachowaj ustawienia");
        dialog.button(QMessageBox::No)->setText("Przywróć poprzednie");
        dialog.setDefaultButton(QMessageBox::No);
        QTimer::singleShot(30, &dialog, &QDialog::reject);
        QCOMPARE(dialog.exec(), int(QMessageBox::No)); // Timer remains tied to the actual dialog.
        QCOMPARE(dialog.button(QMessageBox::Yes)->text(), QString("Zachowaj ustawienia"));
        QCOMPARE(dialog.button(QMessageBox::No)->text(), QString("Przywróć poprzednie"));
    }

    void longConfirmationFits() {
        PirateUi::Confirmation dialog;
        dialog.setWindowTitle("Dłuższe potwierdzenie");
        dialog.setText(QString("Treść operacji wymagającej potwierdzenia. ").repeated(100));
        dialog.show();
        QTest::qWait(20);
        auto *card = dialog.findChild<QFrame *>("confirmationCard");
        auto *scroll = dialog.findChild<QScrollArea *>();
        QVERIFY(card && scroll);
        QVERIFY(dialog.rect().contains(QRect(card->mapTo(&dialog, QPoint()), card->size())));
        QVERIFY(scroll->verticalScrollBar()->maximum() > 0);
    }

    void moduleConfirmationsCancel_data() {
        QTest::addColumn<int>("module");
        QTest::addColumn<bool>("dark");
        for (int module = 0; module < 3; ++module)
            for (bool dark : {true, false})
                QTest::newRow(qPrintable(QString("%1-%2").arg(module).arg(dark ? "dark" : "light"))) << module << dark;
    }

    void moduleConfirmationsCancel() {
        QFETCH(int, module);
        QFETCH(bool, dark);
        const auto resetReplies = qScopeGuard([] { PresentationProcess::replies.clear(); });
        if (module == 0) {
            PresentationProcess::replies = {
                {"systemctl", {"--user", "show", "pirate-box.service",
                    "-p", "ActiveState", "-p", "WatchdogUSec", "-p", "NRestarts",
                    "-p", "Restart", "-p", "WatchdogTimestamp"},
                    "ActiveState=active\nWatchdogUSec=30s\nNRestarts=0\nRestart=always\n", {}}
            };
        }
        QFile history(QDir::homePath() + "/.local/state/pirate-box/notifications/history.json");
        const bool existed = history.exists();
        QByteArray previous;
        if (module == 1) {
            if (existed) {
                QVERIFY(history.open(QIODevice::ReadOnly));
                previous = history.readAll();
                history.close();
            }
            QDir().mkpath(QFileInfo(history).absolutePath());
            QVERIFY(history.open(QIODevice::WriteOnly | QIODevice::Truncate));
            history.write(R"({"items":[{"id":1,"title":"Test","body":"Treść testowa","read":false}]})");
            history.close();
        }
        const auto restoreHistory = qScopeGuard([&] {
            if (module != 1) return;
            if (existed) {
                if (history.open(QIODevice::WriteOnly | QIODevice::Truncate)) history.write(previous);
                history.close();
            } else history.remove();
        });
        PirateUi::applyTheme(dark);
        QWidget parent;
        parent.show();
        bool inspected = false;
        QTimer::singleShot(20, &parent, [&] {
            auto *moduleDialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!moduleDialog) return;
            const auto closeModule = qScopeGuard([&] { moduleDialog->reject(); });
            const QString target = module == 0 ? "Test Watchdoga"
                : module == 1 ? "Wyczyść historię" : "Wykonaj kopię zapasową teraz";
            QPushButton *action = nullptr;
            for (auto *button : moduleDialog->findChildren<QPushButton *>())
                if (button->text() == target) action = button;
            QVERIFY(action && action->isEnabled());
            action->setFocus();
            const QStringList before = PresentationProcess::requests;
            QTimer::singleShot(20, moduleDialog, [&] {
                auto *confirmation = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!confirmation || confirmation == moduleDialog) return;
                const auto cleanup = qScopeGuard([&] { if (confirmation->isVisible()) confirmation->reject(); });
                QCOMPARE(confirmation->objectName(), QString("globalConfirmation"));
                auto *safe = confirmation->findChild<QPushButton *>("confirmationCancel");
                QVERIFY(safe && safe->hasFocus());
                QCOMPARE(safe->text(), QString("Nie"));
                QVERIFY(confirmation->grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                    QString("/module-confirm-%1-%2.png").arg(module).arg(dark ? "dark" : "light")));
                inspected = true;
                QTest::keyClick(safe, Qt::Key_Return); // NEVER exercise real SIGSTOP/backup/clear.
            });
            action->click();
            QCOMPARE(PresentationProcess::requests, before);
            QTRY_VERIFY(action->hasFocus());
        });
        if (module == 0) pirateOpenWatchdog(&parent);
        else if (module == 1) PirateNotifications::open(&parent);
        else PirateAdguardBackup::open(&parent);
        QVERIFY(inspected);
        PirateUi::applyTheme(true);
    }

    void powerConfirmations_data() {
        QTest::addColumn<bool>("reboot");
        QTest::addColumn<bool>("dark");
        QTest::addColumn<QString>("response");
        for (bool reboot : {true, false})
            for (bool dark : {true, false})
                for (const QString &response : {"escape", "back", "cancel", "confirm"}) {
                    const QString name = QString("%1-%2-%3")
                        .arg(reboot ? "restart" : "poweroff", dark ? "dark" : "light", response);
                    QTest::newRow(qPrintable(name)) << reboot << dark << response;
                }
    }

    void powerConfirmations() {
        QFETCH(bool, reboot);
        QFETCH(bool, dark);
        QFETCH(QString, response);
        Launcher launcher;
        launcher.resize(qApp->primaryScreen()->geometry().size());
        launcher.show();
        launcher.activateWindow();
        PirateUi::applyTheme(dark);
        auto *invoker = launcher.findChild<QPushButton *>(reboot ? "secondaryAction" : "dangerAction");
        QVERIFY(invoker);
        invoker->setFocus();
        QTRY_VERIFY(invoker->hasFocus());
        PresentationProcess::requests.clear();
        bool inspected = false;
        QTimer::singleShot(20, &launcher, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            auto cleanup = qScopeGuard([dialog] {
                if (dialog->isVisible()) dialog->reject();
            });
            QCOMPARE(dialog->objectName(), QString("powerConfirmation"));
            QVERIFY(dialog->windowFlags().testFlag(Qt::FramelessWindowHint));
            QVERIFY(dialog->windowState().testFlag(Qt::WindowFullScreen));
            auto *cancel = dialog->findChild<QPushButton *>("confirmationCancel");
            auto *accept = dialog->findChild<QPushButton *>("confirmationAccept");
            QVERIFY(cancel && accept);
            QVERIFY(cancel->hasFocus());
            QVERIFY(cancel->isDefault());
            QVERIFY(!accept->isDefault());
            for (auto *text : dialog->findChildren<QLabel *>())
                if (!text->text().isEmpty())
                    QVERIFY2(text->height() >= text->fontMetrics().height(), qPrintable(text->text()));
            if (response == "escape") {
                const QString filename = QString("/confirm-%1-%2.png")
                    .arg(reboot ? "restart" : "poweroff", dark ? "dark" : "light");
                QVERIFY(dialog->grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + filename));
            }
            inspected = true;
            if (response == "confirm") {
                QTest::keyClick(cancel, Qt::Key_Right);
                QVERIFY(accept->hasFocus());
                QKeyEvent repeated(QEvent::KeyPress, Qt::Key_Select, Qt::NoModifier, {}, true);
                QApplication::sendEvent(accept, &repeated);
                QVERIFY(dialog->isVisible());
                QVERIFY(!PresentationProcess::requests.contains("systemctl " + QString(reboot ? "reboot" : "poweroff")));
                QTest::keyClick(accept, Qt::Key_Select);
            } else if (response == "cancel") {
                QTest::keyClick(cancel, Qt::Key_Return);
            } else {
                QTest::keyClick(cancel, response == "back" ? Qt::Key_Back : Qt::Key_Escape);
            }
        });
        QTest::keyClick(invoker, Qt::Key_Select);
        QVERIFY(inspected);
        QStringList powerCalls;
        for (const QString &request : PresentationProcess::requests)
            if (request == "systemctl reboot" || request == "systemctl poweroff") powerCalls << request;
        QCOMPARE(powerCalls, response == "confirm"
                 ? QStringList{"systemctl " + QString(reboot ? "reboot" : "poweroff")} : QStringList{});
        QTRY_VERIFY(invoker->hasFocus());
        PirateUi::applyTheme(true);
    }

    void applicationExitFeedback_data() {
        QTest::addColumn<QString>("application");
        QTest::addColumn<int>("code");
        QTest::addColumn<bool>("crashed");
        QTest::addColumn<bool>("failedToStart");
        QTest::addColumn<bool>("expectWarning");
        QTest::newRow("terminal-success") << QString("Terminal") << 0 << false << false << false;
        QTest::newRow("terminal-last-command-failed") << QString("Terminal") << 1 << false << false << false;
        QTest::newRow("terminal-command-not-found") << QString("Terminal") << 127 << false << false << false;
        QTest::newRow("terminal-interrupted-command") << QString("Terminal") << 130 << false << false << false;
        QTest::newRow("terminal-crash") << QString("Terminal") << 11 << true << false << true;
        QTest::newRow("terminal-failed-to-start") << QString("Terminal") << 0 << false << true << true;
        QTest::newRow("browser-success") << QString("Firefox") << 0 << false << false << false;
        QTest::newRow("browser-error") << QString("Firefox") << 1 << false << false << true;
        QTest::newRow("browser-crash") << QString("Firefox") << 11 << true << false << true;
    }

    void applicationExitFeedback() {
        QFETCH(QString, application);
        QFETCH(int, code);
        QFETCH(bool, crashed);
        QFETCH(bool, failedToStart);
        QFETCH(bool, expectWarning);
        Launcher launcher;
        launcher.resize(qApp->primaryScreen()->geometry().size());
        launcher.show();
        launcher.activateWindow();
        AppTile *tile = nullptr;
        for (auto *candidate : launcher.findChildren<AppTile *>())
            if (candidate->accessibleName() == application) tile = candidate;
        QVERIFY(tile);
        tile->setFocus();
        QTRY_VERIFY(tile->hasFocus());
        QTest::keyClick(tile, Qt::Key_Select);
        // The real launcher is compiled with PresentationProcess. This only
        // configures an inert process object; no terminal/browser is started.
        const auto processes = launcher.findChildren<QProcess *>(QString(), Qt::FindDirectChildrenOnly);
        QCOMPARE(processes.size(), 1);
        auto *process = processes.first();
        const QString program = QFileInfo(process->program()).fileName();
        if (application == "Terminal")
            QCOMPARE(program, QString("foot"));
        else
            QVERIFY(program == "firefox" || program == "firefox-esr");
        QString warningText;
        QTimer::singleShot(20, &launcher, [&] {
            if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                warningText = message->text();
                message->accept();
            } else if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                dialog->reject();
            }
        });
        if (failedToStart)
            process->errorOccurred(QProcess::FailedToStart);
        else
            process->finished(code, crashed ? QProcess::CrashExit : QProcess::NormalExit);
        QTest::qWait(30);
        QCOMPARE(!warningText.isEmpty(), expectWarning);
        if (expectWarning) {
            if (failedToStart)
                QCOMPARE(warningText, QString("Nie udało się uruchomić aplikacji."));
            else {
                QVERIFY(warningText.contains(QString::number(code)));
                QVERIFY(warningText.contains("Log:"));
            }
        }
        QVERIFY(!QApplication::activeModalWidget());
        if (!expectWarning)
            QTRY_VERIFY(tile->hasFocus());
        QVERIFY(launcher.findChildren<QProcess *>(QString(), Qt::FindDirectChildrenOnly).isEmpty());
    }

    void bluetoothModelAndMessages() {
        using namespace PirateBluetooth;
        Objects objects;
        const QDBusObjectPath adapter("/org/bluez/hci0");
        const QDBusObjectPath device("/org/bluez/hci0/dev_TEST");
        objects[adapter]["org.bluez.Adapter1"] = {
            {"Alias", "Adapter TV"}, {"Powered", QVariant::fromValue(QDBusVariant(true))}};
        objects[device]["org.bluez.Device1"] = {
            {"Adapter", QVariant::fromValue(adapter)}, {"Alias", "Słuchawki"},
            {"Address", "00:00:00:00:00:01"}, {"Paired", true},
            {"Connected", true}, {"Trusted", false}, {"Icon", "audio-headphones"}};
        objects[device]["org.bluez.Battery1"] = {{"Percentage", 82}};
        const Snapshot parsed = parseObjects(objects);
        QCOMPARE(parsed.adapters.size(), 1);
        QVERIFY(parsed.adapters.first().powered);
        QCOMPARE(parsed.devices.size(), 1);
        QCOMPARE(parsed.devices.first().adapter, adapter.path());
        QCOMPARE(parsed.devices.first().battery, 82);
        QCOMPARE(deviceIcon(parsed.devices.first()), QString("headphones"));
        objects[device]["org.bluez.Battery1"]["Percentage"] = 101;
        QCOMPARE(parseObjects(objects).devices.first().battery, -1);
        const auto power = actionCall(Action::PowerOff, adapter.path());
        QCOMPARE(power.service(), QString("org.bluez"));
        QCOMPARE(power.interface(), QString("org.freedesktop.DBus.Properties"));
        QCOMPARE(power.member(), QString("Set"));
        QCOMPARE(power.arguments().at(0).toString(), QString("org.bluez.Adapter1"));
        QCOMPARE(power.arguments().at(1).toString(), QString("Powered"));
        QVERIFY(!power.arguments().at(2).value<QDBusVariant>().variant().toBool());
        const auto trust = actionCall(Action::Trust, device.path());
        QCOMPARE(trust.arguments().at(1).toString(), QString("Trusted"));
        QVERIFY(trust.arguments().at(2).value<QDBusVariant>().variant().toBool());
        QCOMPARE(actionCall(Action::Pair, device.path()).member(), QString("Pair"));
        QVERIFY(actionCall(Action::Pair, device.path()).arguments().isEmpty());
        QCOMPARE(actionCall(Action::Connect, device.path()).member(), QString("Connect"));
        QCOMPARE(actionCall(Action::Disconnect, device.path()).member(), QString("Disconnect"));
        QCOMPARE(actionCall(Action::Discover, adapter.path()).member(), QString("StartDiscovery"));
        QCOMPARE(actionCall(Action::StopDiscovery, adapter.path()).member(), QString("StopDiscovery"));
        const auto forget = actionCall(Action::Forget, device.path(), adapter.path());
        QCOMPARE(forget.path(), adapter.path());
        QCOMPARE(forget.member(), QString("RemoveDevice"));
        QCOMPARE(forget.arguments().first().value<QDBusObjectPath>().path(), device.path());
        QVERIFY(errorText("org.bluez.Error.AuthenticationFailed").contains("Parowanie"));
        QVERIFY(!errorText("unknown.error.private-value").contains("private-value"));
    }

    void bluetoothPanelStates_data() {
        QTest::addColumn<QString>("scenario");
        QTest::addColumn<bool>("dark");
        for (const QString &scenario : {"ready", "off", "missing", "unavailable", "busy"})
            for (bool dark : {true, false})
                QTest::newRow(qPrintable(scenario + (dark ? "-dark" : "-light"))) << scenario << dark;
    }

    void bluetoothPanelStates() {
        QFETCH(QString, scenario);
        QFETCH(bool, dark);
        FakeBluetooth service;
        if (scenario == "off") {
            service.state.adapters[0].powered = false;
            for (auto &device : service.state.devices) device.connected = false;
        } else if (scenario == "missing" || scenario == "unavailable") {
            service.state.adapters.clear();
            service.state.devices.clear();
            if (scenario == "unavailable") {
                service.state.available = false;
                service.state.problem = "Usługa Bluetooth jest niedostępna.";
            }
        } else if (scenario == "busy") {
            service.state.busy = true;
        }
        PirateUi::applyTheme(dark);
        PirateBluetooth::Dialog dialog(service);
        dialog.resize(qApp->primaryScreen()->size());
        dialog.show();
        dialog.activateWindow();
        QTest::qWait(30);
        QCOMPARE(service.refreshes, 1);
        QVERIFY(service.calls.isEmpty()); // Opening is read-only, even with the radio off.
        auto *power = dialog.findChild<QPushButton *>("bluetoothPower");
        auto *scan = dialog.findChild<QPushButton *>("bluetoothScan");
        auto *list = dialog.findChild<QListWidget *>("bluetoothDevices");
        QVERIFY(power && scan && list);
        QCOMPARE(scan->isEnabled(), scenario == "ready");
        QCOMPARE(power->isEnabled(), scenario == "ready" || scenario == "off");
        if (scenario == "ready") {
            QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), service.state.devices[0].path);
            list->setFocus();
            QTRY_VERIFY(list->hasFocus());
            QTest::keyClick(list, Qt::Key_Right);
            auto *connect = dialog.findChild<QPushButton *>("bluetoothConnect");
            QTRY_VERIFY(connect->hasFocus());
            QTest::keyClick(connect, Qt::Key_Left);
            QTRY_VERIFY(list->hasFocus());
        }
        QVERIFY(dialog.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                QString("/bluetooth-%1-%2.png").arg(scenario, dark ? "dark" : "light")));
        PirateUi::applyTheme(true);
    }

    void bluetoothActionsAndConfirmation() {
        using Action = PirateBluetooth::Action;
        FakeBluetooth service;
        PirateBluetooth::Dialog dialog(service);
        dialog.show();
        dialog.activateWindow();
        QTest::qWait(20);
        auto get = [&](const char *name) { return dialog.findChild<QPushButton *>(name); };
        auto *list = dialog.findChild<QListWidget *>("bluetoothDevices");
        auto select = [&](const QString &path) {
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->data(Qt::UserRole).toString() == path) list->setCurrentRow(i);
        };
        get("bluetoothScan")->click();
        QCOMPARE(int(service.calls.last().first), int(Action::Discover));
        get("bluetoothScan")->click();
        QCOMPARE(int(service.calls.last().first), int(Action::StopDiscovery));
        const QString nearby = service.state.devices[2].path;
        select(nearby);
        const int beforePair = service.calls.size();
        get("bluetoothPair")->click();
        QCOMPARE(service.calls.size(), beforePair + 1);
        QCOMPARE(int(service.calls.last().first), int(Action::Pair));
        QVERIFY(!service.state.devices[2].connected); // No implicit connect/trust after pairing.
        QVERIFY(!service.state.devices[2].trusted);
        get("bluetoothConnect")->click();
        QCOMPARE(int(service.calls.last().first), int(Action::Connect));
        get("bluetoothTrust")->click();
        QCOMPARE(int(service.calls.last().first), int(Action::Trust));
        const int beforeForget = service.calls.size();
        get("bluetoothForget")->click();
        QTRY_VERIFY(get("bluetoothConfirmCancel")->hasFocus());
        QTest::keyClick(get("bluetoothConfirmCancel"), Qt::Key_Back);
        QVERIFY(dialog.isVisible());
        QCOMPARE(service.calls.size(), beforeForget);
        get("bluetoothForget")->click();
        get("bluetoothConfirmAccept")->click();
        QCOMPARE(int(service.calls.last().first), int(Action::Forget));
        QCOMPARE(service.state.devices.size(), 2);
        const int beforePower = service.calls.size();
        get("bluetoothPower")->click();
        QTRY_VERIFY(get("bluetoothConfirmCancel")->hasFocus());
        get("bluetoothConfirmCancel")->click();
        QCOMPARE(service.calls.size(), beforePower);
        get("bluetoothPower")->click();
        get("bluetoothConfirmAccept")->click();
        QCOMPARE(int(service.calls.last().first), int(Action::PowerOff));
        QVERIFY(!get("bluetoothScan")->isEnabled());
        get("bluetoothPower")->click();
        QCOMPARE(int(service.calls.last().first), int(Action::PowerOn));
    }

    void bluetoothDeviceDisappearsDuringConfirmation() {
        FakeBluetooth service;
        PirateBluetooth::Dialog dialog(service);
        dialog.show();
        dialog.activateWindow();
        QTest::qWait(20);
        auto *forget = dialog.findChild<QPushButton *>("bluetoothForget");
        forget->click();
        service.state.devices.removeFirst();
        service.changed();
        auto *accept = dialog.findChild<QPushButton *>("bluetoothConfirmAccept");
        QVERIFY(!accept->isVisible());
        accept->click();
        QVERIFY(service.calls.isEmpty());
    }

    void nativeBluetoothEntry() {
        Launcher launcher;
        launcher.resize(qApp->primaryScreen()->size());
        launcher.show();
        launcher.activateWindow();
        for (auto *tile : launcher.findChildren<AppTile *>())
            if (tile->accessibleName() == "Ustawienia") tile->click();
        auto *sidebar = launcher.findChild<PirateUi::Sidebar *>();
        QVERIFY(sidebar);
        sidebar->setCurrentRow(1);
        QPushButton *entry = nullptr;
        for (auto *button : launcher.findChildren<QPushButton *>())
            if (button->accessibleName() == "Urządzenia Bluetooth") entry = button;
        QVERIFY(entry);
        entry->setFocus();
        bool inspected = false;
        PresentationProcess::requests.clear();
        QTimer::singleShot(30, &launcher, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (dialog) {
                inspected = dialog->objectName() == "bluetoothPanel";
                dialog->reject();
            }
        });
        entry->click();
        QVERIFY(inspected);
        for (const auto &request : PresentationProcess::requests)
            QVERIFY(!request.contains("blueman-manager"));
        QTRY_VERIFY(entry->hasFocus());
    }

    void audioOutputModelAndCommands() {
        using namespace PirateAudioOutput;
        bool ok = false;
        const auto outputs = parseOutputs(R"([
            {"name":"alsa_output.hdmi","description":"Telewizor","mute":false,
             "state":"RUNNING","sample_specification":"s16le 2ch 48000Hz",
             "volume":{"front-left":{"value":32768},"front-right":{"value":65536}},
             "properties":{"device.bus":"pci"}},
            {"name":"bluez_output.test","mute":true,"volume":{"mono":{"value":16384}}},
            {"name":"usb_output","properties":{"device.bus":"usb","device.form_factor":"headphone"}},
            {"name":"usb_output"},{"description":"missing name"}
        ])", &ok);
        QVERIFY(ok);
        QCOMPARE(outputs.size(), 3);
        QCOMPARE(outputs[0].volume, 75);
        QCOMPARE(outputs[0].channels, 2);
        QCOMPARE(outputs[0].kind, QString("HDMI"));
        QVERIFY(outputs[1].muted);
        QCOMPARE(outputs[1].kind, QString("Bluetooth"));
        QCOMPARE(outputs[1].description, QString("bluez_output.test"));
        QCOMPARE(outputs[2].volume, -1);
        QCOMPARE(outputs[2].icon, QString("headphones"));
        QVERIFY(parseOutputs("invalid", &ok).isEmpty());
        QVERIFY(!ok);
        QVERIFY(parseOutputs("[]", &ok).isEmpty());
        QVERIFY(ok);
        QCOMPARE(actionArguments(Action::SetDefault, "sink with spaces"),
                 QStringList({"set-default-sink", "sink with spaces"}));
        QCOMPARE(actionArguments(Action::SetVolume, "sink", 150),
                 QStringList({"set-sink-volume", "sink", "100%"}));
        QCOMPARE(actionArguments(Action::SetVolume, "sink", -20),
                 QStringList({"set-sink-volume", "sink", "0%"}));
        QCOMPARE(actionArguments(Action::ToggleMute, "sink"),
                 QStringList({"set-sink-mute", "sink", "toggle"}));
        QCOMPARE(testArguments("sink", "/existing/audio-test.wav"),
                 QStringList({"--device=sink", "--volume=16384", "/existing/audio-test.wav"}));
        QVERIFY(actionArguments(Action::TestStereo, "sink").isEmpty());
    }

    void audioManagerSeparatesDiagnostics() {
        const auto cleanup = qScopeGuard([] { PresentationProcess::replies.clear(); });
        const QByteArray json = R"([{"name":"test_sink","description":"Test audio"}])";
        PresentationProcess::replies = {
            {"/usr/bin/pactl", {"--format=json", "list", "sinks"}, json, "Synthetic diagnostic on stderr\n"},
            {"/usr/bin/pactl", {"get-default-sink"}, "test_sink\n", "Synthetic diagnostic on stderr\n"}
        };
        QString result;
        QVERIFY(PirateAudio::run({"--format=json", "list", "sinks"}, result));
        QVERIFY2(QJsonDocument::fromJson(result.toUtf8()).isArray(), "Successful pactl JSON must not include stderr");
        QVERIFY(PirateAudio::run({"get-default-sink"}, result));
        QCOMPARE(result, QString("test_sink"));
        QVERIFY(PresentationProcess::replies.isEmpty());
    }

    void audioManagerCommandErrors_data() {
        QTest::addColumn<QString>("scenario");
        for (const QString &scenario : {"start", "timeout", "exit"})
            QTest::newRow(qPrintable(scenario)) << scenario;
    }

    void audioManagerCommandErrors() {
        QFETCH(QString, scenario);
        const auto cleanup = qScopeGuard([] { PresentationProcess::replies.clear(); });
        PresentationProcess::Reply reply{"/usr/bin/pactl", {"get-default-sink"}, "not-error-output", "Synthetic pactl error"};
        reply.started = scenario != "start";
        reply.completed = scenario != "timeout";
        reply.code = scenario == "exit" ? 1 : 0;
        PresentationProcess::replies = {reply};
        QString result;
        QVERIFY(!PirateAudio::run({"get-default-sink"}, result));
        QCOMPARE(result, scenario == "start" ? QString("Nie można uruchomić pactl.")
            : scenario == "timeout" ? QString("Przekroczono czas wykonania.")
            : QString("Synthetic pactl error"));
    }

    void audioManagerLegacyControls_data() {
        QTest::addColumn<QString>("scenario");
        for (const QString &scenario : {"ready", "muted", "amplified", "unknown-volume", "invalid-json", "empty"})
            QTest::newRow(qPrintable(scenario)) << scenario;
    }

    void audioManagerLegacyControls() {
        QFETCH(QString, scenario);
        const auto cleanup = qScopeGuard([] { PresentationProcess::replies.clear(); });
        QJsonObject sink{{"name", "test_sink"}, {"description", "Wyjście testowe"},
                         {"mute", scenario == "muted"}};
        const int percent = scenario == "amplified" ? 125 : 45;
        if (scenario != "unknown-volume")
            sink["volume"] = QJsonObject{{"left", QJsonObject{{"value", percent * 65536.0 / 100.0}}},
                                        {"right", QJsonObject{{"value", percent * 65536.0 / 100.0}}}};
        const QByteArray json = scenario == "invalid-json" ? QByteArray("invalid")
            : QJsonDocument(scenario == "empty" ? QJsonArray() : QJsonArray{sink}).toJson();
        PresentationProcess::replies = {
            {"/usr/bin/pactl", {"--format=json", "list", "sinks"}, json, "Synthetic diagnostic\n"}
        };
        if (scenario != "invalid-json")
            PresentationProcess::replies.append({"/usr/bin/pactl", {"get-default-sink"}, "test_sink\n", "Synthetic diagnostic\n"});
        QWidget parent;
        parent.show();
        bool inspected = false;
        PresentationProcess::requests.clear();
        QTimer::singleShot(20, &parent, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            const auto close = qScopeGuard([&] { dialog->reject(); });
            inspected = dialog->objectName() == "audioManagerPanel";
            auto *devices = dialog->findChild<QComboBox *>("audioManagerDevices");
            auto *slider = dialog->findChild<QSlider *>("audioManagerVolume");
            auto *apply = dialog->findChild<QPushButton *>("audioManagerApply");
            auto *test = dialog->findChild<QPushButton *>("audioManagerTest");
            auto *value = dialog->findChild<QLabel *>("audioManagerVolumeText");
            QVERIFY(devices && slider && apply && test && value);
            const bool valid = scenario != "invalid-json" && scenario != "empty";
            QCOMPARE(devices->count(), valid ? 1 : 0);
            QCOMPARE(slider->isEnabled(), valid);
            QVERIFY(!apply->isEnabled()); // No implicit clamp/save at 125%, nor write on initial load.
            if (!valid) {
                QCOMPARE(slider->value(), 0);
                QCOMPARE(value->text(), QString("--%"));
                return;
            }
            QCOMPARE(test->isEnabled(), scenario != "muted");
            if (scenario == "unknown-volume") QCOMPARE(value->text(), QString("--%"));
            else QVERIFY(value->text().startsWith(QString::number(percent) + "%"));
            slider->setValue(70);
            QVERIFY(apply->isEnabled());
            QVERIFY(value->text().contains("podgląd"));
            QCOMPARE(value->text().contains("wyciszony"), scenario == "muted");
            // Merely changing the slider is still read-only.
            QCOMPARE(PresentationProcess::requests.size(), 2);
            QVERIFY(dialog->grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                    QString("/audio-manager-%1.png").arg(scenario)));
        });
        PirateAudio::open(&parent);
        QVERIFY(inspected);
        QVERIFY(PresentationProcess::replies.isEmpty());
    }

    void audioManagerStereoGuards_data() {
        QTest::addColumn<QString>("scenario");
        for (const QString &scenario : {"success", "failed-start", "crash", "timeout"})
            QTest::newRow(qPrintable(scenario)) << scenario;
    }

    void audioManagerStereoGuards() {
        QFETCH(QString, scenario);
        const auto cleanup = qScopeGuard([] { PresentationProcess::replies.clear(); });
        const QString file = QDir::homePath() + "/.local/share/pirate-box/audio-test.wav";
        QDir().mkpath(QFileInfo(file).absolutePath());
        QFile fixture(file);
        const bool existed = fixture.exists();
        if (!existed) {
            QVERIFY(fixture.open(QIODevice::WriteOnly));
            fixture.write("inert-test-fixture-never-played");
            fixture.close();
        }
        const auto removeFixture = qScopeGuard([&] { if (!existed) fixture.remove(); });
        PresentationProcess::replies = {
            {"/usr/bin/pactl", {"--format=json", "list", "sinks"},
             R"([{"name":"test_sink","description":"Test","mute":false,"volume":{"mono":{"value":32768}}}])", {}},
            {"/usr/bin/pactl", {"get-default-sink"}, "test_sink", {}},
            {"/usr/bin/paplay", {"--device=test_sink", "--volume=16384", file}, {}, {}, true, 0, true}
        };
        QWidget parent;
        parent.show();
        bool inspected = false;
        QTimer::singleShot(20, &parent, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            const auto close = qScopeGuard([&] { dialog->reject(); });
            auto *test = dialog->findChild<QPushButton *>("audioManagerTest");
            auto *devices = dialog->findChild<QComboBox *>("audioManagerDevices");
            auto *refresh = dialog->findChild<QPushButton *>("audioManagerRefresh");
            auto *mute = dialog->findChild<QPushButton *>("audioManagerMute");
            auto *slider = dialog->findChild<QSlider *>("audioManagerVolume");
            auto *status = dialog->findChild<QLabel *>("audioManagerStatus");
            QVERIFY(test && devices && refresh && mute && slider && status);
            test->click();
            auto *player = PresentationProcess::heldPlayer;
            QVERIFY(player);
            QVERIFY(!test->isEnabled());
            QVERIFY(!devices->isEnabled());
            QVERIFY(!refresh->isEnabled());
            QVERIFY(!mute->isEnabled());
            QVERIFY(!slider->isEnabled());
            auto *back = dialog->findChild<QPushButton *>("dialogBack");
            QVERIFY(back && back->isEnabled());
            if (scenario == "failed-start") {
                player->holding = false;
                player->errorOccurred(QProcess::FailedToStart);
                QVERIFY(status->text().contains("Nie można uruchomić paplay"));
            } else if (scenario == "timeout") {
                player->kill(); // Same inert process completion used by the 8-second timer.
                QVERIFY(status->text().contains("Test nieudany"));
            } else {
                player->finishHeld(scenario == "success" ? 0 : 1,
                                   scenario == "success" ? QProcess::NormalExit : QProcess::CrashExit);
                QVERIFY(status->text().contains(scenario == "success" ? "zakończony" : "nieudany"));
            }
            QVERIFY(devices->isEnabled());
            QVERIFY(refresh->isEnabled());
            QVERIFY(mute->isEnabled());
            QVERIFY(slider->isEnabled());
            QVERIFY(test->isEnabled());
            inspected = true;
        });
        PirateAudio::open(&parent);
        QVERIFY(inspected);
        QVERIFY(PresentationProcess::replies.isEmpty());
        QVERIFY(!PresentationProcess::heldPlayer);
    }

    void audioOutputPanelStates_data() {
        QTest::addColumn<QString>("scenario");
        QTest::addColumn<bool>("dark");
        for (const QString &scenario : {"ready", "muted", "empty", "unavailable", "busy", "testing", "amplified"})
            for (bool dark : {true, false})
                QTest::newRow(qPrintable(scenario + (dark ? "-dark" : "-light"))) << scenario << dark;
    }

    void audioOutputPanelStates() {
        QFETCH(QString, scenario);
        QFETCH(bool, dark);
        FakeAudioOutput service;
        if (scenario == "muted") service.state.outputs[0].muted = true;
        if (scenario == "empty" || scenario == "unavailable") {
            service.state.outputs.clear();
            service.state.defaultOutput.clear();
        }
        if (scenario == "unavailable") {
            service.state.available = false;
            service.state.problem = "Serwer dźwięku jest niedostępny.";
        }
        if (scenario == "busy") service.state.busy = true;
        if (scenario == "testing") service.state.testing = true;
        if (scenario == "amplified") service.state.outputs[0].volume = 125;
        PirateUi::applyTheme(dark);
        PirateAudioOutput::Dialog dialog(service);
        dialog.resize(qApp->primaryScreen()->size());
        dialog.show();
        dialog.activateWindow();
        QTest::qWait(20);
        QCOMPARE(service.refreshes, 1);
        QVERIFY(service.calls.isEmpty()); // Opening never changes volume, default or playback.
        auto *list = dialog.findChild<QListWidget *>("audioOutputs");
        auto *mute = dialog.findChild<QPushButton *>("audioMute");
        auto *test = dialog.findChild<QPushButton *>("audioTestStereo");
        auto *volume = dialog.findChild<QSlider *>("audioVolume");
        QVERIFY(list && mute && test && volume);
        const bool idle = scenario == "ready" || scenario == "muted" || scenario == "amplified";
        QCOMPARE(mute->isEnabled(), idle);
        QCOMPARE(test->isEnabled(), scenario == "ready" || scenario == "amplified" || scenario == "testing");
        if (scenario == "ready") {
            QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), service.state.defaultOutput);
            list->setFocus();
            QTRY_VERIFY(list->hasFocus());
            QTest::keyClick(list, Qt::Key_Right);
            QTRY_VERIFY(mute->hasFocus());
            QTest::keyClick(mute, Qt::Key_Left);
            QTRY_VERIFY(list->hasFocus());
        }
        if (scenario == "amplified") {
            QCOMPARE(volume->value(), 100);
            QCOMPARE(dialog.findChild<QLabel *>("audioVolumeValue")->text(), QString("125%"));
        }
        auto *status = dialog.findChild<QLabel *>("audioOutputStatus");
        auto *scroll = dialog.findChild<QScrollArea *>();
        QVERIFY(status && scroll);
        const QRect statusRect(status->mapTo(scroll->viewport(), QPoint()), status->size());
        QVERIFY2(scroll->viewport()->rect().contains(statusRect), "Status must fit without fullscreen scrolling");
        QVERIFY(dialog.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") +
                QString("/audio-output-%1-%2.png").arg(scenario, dark ? "dark" : "light")));
        PirateUi::applyTheme(true);
    }

    void audioOutputActions() {
        using Action = PirateAudioOutput::Action;
        FakeAudioOutput service;
        PirateAudioOutput::Dialog dialog(service);
        dialog.show();
        dialog.activateWindow();
        QTest::qWait(20);
        auto get = [&](const char *name) { return dialog.findChild<QPushButton *>(name); };
        auto *list = dialog.findChild<QListWidget *>("audioOutputs");
        auto *volume = dialog.findChild<QSlider *>("audioVolume");
        list->setCurrentRow(1);
        QVERIFY(service.calls.isEmpty()); // Selecting USB is not a routing operation.
        QCOMPARE(service.state.defaultOutput, QString("alsa_output.hdmi"));
        get("audioSetDefault")->click();
        QCOMPARE(int(service.calls.last().action), int(Action::SetDefault));
        QCOMPARE(service.calls.last().name, QString("alsa_output.usb"));
        QCOMPARE(service.state.defaultOutput, QString("alsa_output.usb"));
        QVERIFY(!get("audioSetDefault")->isEnabled());
        const int beforeDraft = service.calls.size();
        get("audioVolumePlus")->click();
        QCOMPARE(volume->value(), 35);
        get("audioVolumeMinus")->click();
        QCOMPARE(volume->value(), 30);
        QVERIFY(!get("audioApplyVolume")->isEnabled());
        volume->setFocus();
        QTest::keyClick(volume, Qt::Key_Right);
        QCOMPARE(volume->value(), 35); // Slider retains normal left/right volume navigation.
        QCOMPARE(service.calls.size(), beforeDraft);
        get("audioApplyVolume")->click();
        QCOMPARE(int(service.calls.last().action), int(Action::SetVolume));
        QCOMPARE(service.calls.last().name, QString("alsa_output.usb"));
        QCOMPARE(service.calls.last().volume, 35);
        QVERIFY(!get("audioApplyVolume")->isEnabled());
        get("audioMute")->click();
        QCOMPARE(int(service.calls.last().action), int(Action::ToggleMute));
        QVERIFY(!get("audioTestStereo")->isEnabled());
        get("audioMute")->click();
        get("audioTestStereo")->click();
        QCOMPARE(int(service.calls.last().action), int(Action::TestStereo));
        QVERIFY(!list->isEnabled());
        QVERIFY(!get("audioRefresh")->isEnabled());
        get("audioTestStereo")->click();
        QCOMPARE(int(service.calls.last().action), int(Action::StopTest));
        QVERIFY(!service.state.testing);
        QVERIFY(list->isEnabled());
        // Unsaved volume changes never carry across devices.
        volume->setValue(80);
        list->setCurrentRow(2);
        QCOMPARE(volume->value(), 60);
        QVERIFY(!get("audioApplyVolume")->isEnabled());
        // Removing the selected output drops its draft and targets the new selection.
        volume->setValue(75);
        service.state.outputs.removeLast();
        service.changed();
        QCOMPARE(volume->value(), 35);
        QVERIFY(!get("audioApplyVolume")->isEnabled());
        service.defer = true;
        volume->setValue(50);
        get("audioApplyVolume")->click();
        QVERIFY(!get("audioMute")->isEnabled());
        QVERIFY(!get("audioApplyVolume")->isEnabled());
        const int calls = service.calls.size();
        get("audioApplyVolume")->click();
        QCOMPARE(service.calls.size(), calls);
    }

    void unifiedAudioEntry() {
        Launcher launcher;
        launcher.resize(qApp->primaryScreen()->size());
        launcher.show();
        launcher.activateWindow();
        for (auto *tile : launcher.findChildren<AppTile *>())
            if (tile->accessibleName() == "Ustawienia") tile->click();
        auto *sidebar = launcher.findChild<PirateUi::Sidebar *>();
        QVERIFY(sidebar);
        sidebar->setCurrentRow(1);
        QPushButton *entry = nullptr;
        int entries = 0, bluetoothEntries = 0;
        for (auto *button : launcher.findChildren<QPushButton *>()) {
            QVERIFY(button->accessibleName() != "Wyjście dźwięku");
            QVERIFY(button->accessibleName() != "Menedżer dźwięku");
            if (button->accessibleName() == "Dźwięk") {
                entry = button;
                ++entries;
            }
            if (button->accessibleName() == "Urządzenia Bluetooth") ++bluetoothEntries;
        }
        QCOMPARE(entries, 1);
        QCOMPARE(bluetoothEntries, 1);
        QVERIFY(entry);
        entry->setFocus();
        bool inspected = false;
        PresentationProcess::requests.clear();
        QTimer::singleShot(30, &launcher, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (dialog) {
                inspected = dialog->objectName() == "audioOutputPanel" &&
                            dialog->windowTitle() == "Pirate-Box — Dźwięk" &&
                            dialog->findChild<QListWidget *>("audioOutputs") &&
                            dialog->findChild<QSlider *>("audioVolume") &&
                            dialog->findChild<QPushButton *>("audioSetDefault") &&
                            dialog->findChild<QPushButton *>("audioMute") &&
                            dialog->findChild<QPushButton *>("audioTestStereo");
                dialog->reject();
            }
        });
        entry->click();
        QVERIFY(inspected);
        for (const auto &request : PresentationProcess::requests)
            QVERIFY(!request.contains("pavucontrol"));
        QTRY_VERIFY(entry->hasFocus());
    }

    void actualModulePresentation_data() {
        QTest::addColumn<int>("module");
        for (int i = 0; i < 13; ++i) QTest::newRow(qPrintable(QString::number(i))) << i;
    }

    void actualModulePresentation() {
        QFETCH(int, module);
        QWidget parent;
        parent.resize(qApp->primaryScreen()->geometry().size());
        parent.show();
        bool inspected = false;
        QTimer capture;
        capture.setInterval(20);
        connect(&capture, &QTimer::timeout, &parent, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            capture.stop();
            inspected = dialog->property("tvDialog").toBool();
            dialog->grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + QString("/module-%1.png").arg(module));
            // Deliberately bypass busy guards only in this inert test binary.
            dialog->QDialog::done(QDialog::Rejected);
        });
        capture.start();
        switch (module) {
        case 0: PirateAudioOutput::open(&parent); break;
        case 1: PirateDisplay::open(&parent); break;
        case 2: PirateNetwork::open(&parent); break;
        case 3: PirateUsb::open(&parent); break;
        case 4: PirateDiskManager::open(&parent); break;
        case 5: PirateSystemInfo::open(&parent); break;
        case 6: PirateMonitor::open(&parent); break;
        case 7: PirateDiagnostics::open(&parent); break;
        case 8: PirateNotifications::open(&parent); break;
        case 9: PirateAdguardBackup::open(&parent); break;
        case 10: PirateRecovery::open(&parent, "not-a-production-config.json"); break;
        case 11: pirateOpenWatchdog(&parent); break;
        case 12: { PirateUpdate::Dialog dialog(&parent); dialog.exec(); break; }
        }
        QVERIFY(inspected);
    }

    void speedtestAndBusyGuards() {
        QWidget parent;
        QTimer::singleShot(20, &parent, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (dialog) {
                dialog->grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + "/module-speedtest.png");
                dialog->reject();
            }
        });
        PirateSpeedtest::open(&parent);
        PirateRecovery::RecoveryDialog recovery;
        recovery.busy = true;
        recovery.show();
        recovery.reject();
        QVERIFY(recovery.isVisible());
        recovery.busy = false;
        recovery.reject();
        QVERIFY(!recovery.isVisible());
        PirateUsb::UsbDialog usb;
        usb.operation = true;
        usb.show();
        usb.reject();
        QVERIFY(usb.isVisible());
        usb.operation = false;
        usb.reject();
        QVERIFY(!usb.isVisible());
    }

    void headerBackTracksExistingGuard() {
        QDialog dialog;
        auto *layout = PirateUi::dialogLayout(dialog);
        auto *footerBack = new QPushButton("Powrót");
        layout->addWidget(footerBack);
        dialog.show();
        QTest::qWait(10);
        auto *headerBack = dialog.findChild<QPushButton *>("dialogBack");
        QVERIFY(headerBack);
        QVERIFY(headerBack->isEnabled());
        footerBack->setEnabled(false);
        QVERIFY(!headerBack->isEnabled());
        footerBack->setEnabled(true);
        QVERIFY(headerBack->isEnabled());
        QSignalSpy rejected(&dialog, &QDialog::rejected);
        QTest::keyClick(headerBack, Qt::Key_Select);
        QCOMPARE(rejected.count(), 1);
    }

    void graphRendering() {
        PirateMonitor::Graph graph(PirateUi::chartColor(0), 100);
        graph.resize(600, 160);
        graph.add(0);
        graph.add(-1);
        graph.add(70);
        graph.add(100);
        QVERIFY(!graph.grab().isNull());
        QCOMPARE(graph.minimumHeight(), PirateUi::px(100));
    }

    void tileIsIdleAfterTransition() {
        AppTile tile("Aplikacja", "Opis aplikacji", "play", QColor("#ba2334"));
        PaintCounter counter;
        tile.installEventFilter(&counter);
        tile.resize(tile.sizeHint());
        tile.show();
        tile.activateWindow();
        tile.setFocus();
        QTest::qWait(220);
        counter.paints = 0;
        QTest::qWait(120);
        QCOMPARE(counter.paints, 0);
        QSignalSpy clicks(&tile, &QAbstractButton::clicked);
        QTest::mouseClick(&tile, Qt::LeftButton);
        QCOMPARE(clicks.count(), 1);
    }

private:
    PirateUi::Navigation *m_navigation = nullptr;
};

int main(int argc, char **argv)
{
    const bool tvPreview = argc == 2 && QByteArray(argv[1]) == "--tv-preview";
    const bool bluetoothReadOnly = argc == 2 && QByteArray(argv[1]) == "--bluetooth-readonly-check";
    const bool audioReadOnly = argc == 2 && QByteArray(argv[1]) == "--audio-readonly-check";
    const QByteArray audioRuntime = qgetenv("XDG_RUNTIME_DIR");
    if (tvPreview) {
        PirateBluetooth::setServiceFactory([](QObject *parent) { return new FakeBluetooth(parent); });
        PirateAudioOutput::setServiceFactory([](QObject *parent) { return new FakeAudioOutput(parent); });
        QByteArray display = qgetenv("WAYLAND_DISPLAY");
        if (display.isEmpty()) display = "wayland-0";
        if (!display.startsWith('/')) {
            const QByteArray runtime = qgetenv("XDG_RUNTIME_DIR");
            if (runtime.isEmpty()) return 2;
            display = runtime + '/' + display;
        }
        // Keep runtime files isolated, but connect to the existing compositor
        // through its absolute socket path.
        qputenv("WAYLAND_DISPLAY", display);
    }
    const QByteArray variant = tvPreview ? QByteArray("tv-preview") : qgetenv("PIRATE_TEST_VARIANT");
    const QByteArray root = QByteArray(PIRATE_TEST_DIR);
    QDir().mkpath(QString::fromUtf8(root));
    const QByteArray captureDir = root + '/' + (variant.isEmpty() ? QByteArray("fullhd") : variant);
    QDir().mkpath(QString::fromUtf8(captureDir));
    qputenv("PIRATE_CAPTURE_DIR", captureDir);
    for (const QByteArray &name : {"config", "cache", "data", "state", "runtime"})
        QDir().mkpath(QString::fromUtf8(root + '/' + name));
    QFile::setPermissions(QString::fromUtf8(root + "/runtime"),
                         QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    qputenv("HOME", root);
    qputenv("XDG_CONFIG_HOME", root + "/config");
    qputenv("XDG_CACHE_HOME", root + "/cache");
    qputenv("XDG_DATA_HOME", root + "/data");
    qputenv("XDG_STATE_HOME", root + "/state");
    qputenv("XDG_RUNTIME_DIR", root + "/runtime");
    QFile source(PIRATE_TEST_SCREEN);
    if (!source.open(QIODevice::ReadOnly)) return 2;
    auto config = QJsonDocument::fromJson(source.readAll()).object();
    auto screens = config.value("screens").toArray();
    auto screen = screens.first().toObject();
    screen["width"] = qEnvironmentVariableIntValue("PIRATE_TEST_WIDTH") > 0
        ? qEnvironmentVariableIntValue("PIRATE_TEST_WIDTH") : 1920;
    screen["height"] = qEnvironmentVariableIntValue("PIRATE_TEST_HEIGHT") > 0
        ? qEnvironmentVariableIntValue("PIRATE_TEST_HEIGHT") : 1080;
    screen["dpr"] = qEnvironmentVariable("PIRATE_TEST_DPR", "1").toDouble();
    screens[0] = screen;
    config["screens"] = screens;
    const QByteArray configPath = root + "/screen-" + variant + ".json";
    QFile output(QString::fromUtf8(configPath));
    if (!output.open(QIODevice::WriteOnly)) return 2;
    output.write(QJsonDocument(config).toJson());
    output.close();
    qputenv("QT_QPA_PLATFORM", tvPreview ? QByteArray("wayland")
                                       : QByteArray("offscreen:configfile=") + configPath);
    qputenv("QT_QPA_OFFSCREEN_NO_GLX", "1");
    qputenv("QT_SCALE_FACTOR", "1");
    qunsetenv("QT_SCREEN_SCALE_FACTORS");
    QSettings settings(QString::fromUtf8(root + "/.config/pirate-box/settings.ini"), QSettings::IniFormat);
    settings.setValue("remote/vncEnabled", false);
    settings.sync();
    QApplication app(argc, argv);
    if (audioReadOnly) {
        // Explicit read-only smoke check, not part of CTest or TV preview.
        // Restore only the runtime directory needed to reach the existing audio socket.
        if (!audioRuntime.isEmpty()) qputenv("XDG_RUNTIME_DIR", audioRuntime);
        auto *service = new PirateAudioOutput::PulseService(&app);
        bool finished = false;
        QObject::connect(service, &PirateAudioOutput::Service::changed, &app, [&] {
            const auto snapshot = service->snapshot();
            if (snapshot.busy || finished) return;
            finished = true;
            qInfo().noquote() << "AUDIO_READ_ONLY" << "available" << snapshot.available
                             << "outputs" << snapshot.outputs.size()
                             << "defaultDetected" << !snapshot.defaultOutput.isEmpty();
            service->shutdown();
            QTimer::singleShot(0, &app, [&app, available = snapshot.available] { app.exit(available ? 0 : 1); });
        });
        QTimer::singleShot(10000, &app, [&app, &finished] {
            if (!finished) {
                qWarning("AUDIO_READ_ONLY timed out");
                app.exit(1);
            }
        });
        service->refresh(); // list sinks + get-default-sink only; never request an Action.
        return app.exec();
    }
    if (bluetoothReadOnly) {
        auto *service = new PirateBluetooth::BluezService(&app);
        bool finished = false;
        QObject::connect(service, &PirateBluetooth::Service::changed, &app, [&] {
            const auto snapshot = service->snapshot();
            if (snapshot.loading || finished) return;
            finished = true;
            qInfo().noquote() << "BLUEZ_READ_ONLY" << "available" << snapshot.available
                             << "adapters" << snapshot.adapters.size() << "devices" << snapshot.devices.size();
            service->shutdown(); // No owned discovery or pairing exists.
            QTimer::singleShot(0, &app, [&app, available = snapshot.available] { app.exit(available ? 0 : 1); });
        });
        QTimer::singleShot(7000, &app, [&app, &finished] {
            if (!finished) {
                qWarning("BLUEZ_READ_ONLY timed out");
                app.exit(1);
            }
        });
        service->refresh(); // GetManagedObjects only; never request an Action.
        return app.exec();
    }
    if (tvPreview) {
        QLocale::setDefault(QLocale(QLocale::Polish, QLocale::Poland));
        app.setApplicationName("Pirate-Box UI preview");
        app.setDesktopFileName("pirate-box-ui-preview");
        PirateUi::Navigation navigation(&app);
        Launcher launcher;
        auto *exit = new QShortcut(QKeySequence(Qt::Key_F10), &launcher);
        exit->setContext(Qt::ApplicationShortcut);
        QObject::connect(exit, &QShortcut::activated, &app, &QApplication::quit);
        launcher.showFullScreen();
        QTimer::singleShot(1000, &launcher, [&launcher] {
            const auto *screen = launcher.screen();
            qInfo().noquote() << "PIRATE_TV_READY"
                              << (screen ? screen->size() : QSize())
                              << "DPR" << (screen ? screen->devicePixelRatio() : 0);
            launcher.grab().save(qEnvironmentVariable("PIRATE_CAPTURE_DIR") + "/tv-home.png");
        });
        return app.exec();
    }
    UiTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "ui-tests.moc"
