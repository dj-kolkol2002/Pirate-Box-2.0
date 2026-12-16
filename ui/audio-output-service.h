#pragma once

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVector>
#include <functional>

namespace PirateAudioOutput {

struct Output {
    QString name, description, kind, icon, state, sampleSpec;
    int volume = -1;
    int channels = 0;
    bool muted = false;
};

struct Snapshot {
    bool available = false;
    bool busy = false;
    bool testing = false;
    QString defaultOutput, problem;
    QVector<Output> outputs;
};

enum class Action { SetDefault, SetVolume, ToggleMute, TestStereo, StopTest };
QVector<Output> parseOutputs(const QByteArray &json, bool *ok = nullptr);
QStringList actionArguments(Action action, const QString &name, int volume = 0);
QStringList testArguments(const QString &name, const QString &file);

class Service : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual Snapshot snapshot() const = 0;
    virtual void refresh() = 0;
    virtual void request(Action action, const QString &name, int volume = 0) = 0;
    virtual void shutdown() = 0;
signals:
    void changed();
    void message(const QString &text, bool error);
};

class PulseService final : public Service {
    Q_OBJECT
public:
    explicit PulseService(QObject *parent = nullptr);
    ~PulseService() override;
    Snapshot snapshot() const override { return m_state; }
    void refresh() override;
    void request(Action action, const QString &name, int volume = 0) override;
    void shutdown() override;
private:
    using Completion = std::function<void(bool, const QByteArray &)>;
    void run(const QStringList &arguments, Completion completion);
    void finishCommand(bool success);
    void load(const QString &successMessage = {});
    void finishTest(bool success, const QString &error = {});
    Snapshot m_state;
    QProcess m_command, m_player;
    QTimer m_timeout, m_testTimeout;
    Completion m_completion;
    bool m_closing = false;
    bool m_timedOut = false;
    bool m_testStopped = false;
};

using ServiceFactory = std::function<Service *(QObject *)>;
void setServiceFactory(ServiceFactory factory);
Service *createService(QObject *parent);

} // namespace PirateAudioOutput
