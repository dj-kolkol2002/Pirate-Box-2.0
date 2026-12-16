#pragma once
#include "../ui/components.h"

#include <QDialog>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>
#include <QPainter>
#include <QPainterPath>
#include <QVector>
#include <QElapsedTimer>
#include <algorithm>

namespace PirateMonitor {

inline QByteArray readFile(const QString &path)
{
    QFile file(path);

    if (!file.open(QIODevice::ReadOnly))
        return {};

    return file.readAll();
}

class Graph : public QWidget
{
public:
    Graph(const QColor &color, double maximum,
          QWidget *parent = nullptr)
        : QWidget(parent),
          m_color(color),
          m_maximum(maximum)
    {
        setMinimumHeight(PirateUi::px(100));
        setAccessibleName(PirateUi::text("Wykres historii pomiarów"));
    }

    void add(double value)
    {
        m_values.append(value);

        while (m_values.size() > 60)
            m_values.removeFirst();

        update();
    }

    void setUnit(const QString &unit) { m_unit = unit; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QRectF area = QRectF(rect()).adjusted(PirateUi::px(88), PirateUi::px(12),
                                            -PirateUi::px(12), -PirateUi::px(30));
        if (area.width() <= 0 || area.height() <= 0) return;

        p.setPen(PirateUi::color("border"));

        for (int i = 0; i <= 4; ++i) {
            double y = area.top() +
                       area.height() * i / 4.0;

            p.drawLine(
                QPointF(area.left(), y),
                QPointF(area.right(), y));
        }

        double maximum = m_maximum;

        if (maximum <= 0) {
            maximum = 1;

            for (double value : m_values)
                maximum = std::max(maximum, value);
        }
        p.setFont(PirateUi::font(16));
        p.setPen(PirateUi::color("muted"));
        auto axisValue = [this](double value) {
            if (m_unit == "KiB/s" && value >= 1024)
                return QString("%1 MiB/s").arg(value / 1024, 0, 'f', 1);
            return QString("%1 %2").arg(value, 0, 'f', 0).arg(m_unit);
        };
        p.drawText(QRectF(0, area.top() - PirateUi::px(10), PirateUi::px(80), PirateUi::px(24)),
                   Qt::AlignRight | Qt::AlignVCenter, axisValue(maximum));
        p.drawText(QRectF(0, area.bottom() - PirateUi::px(12), PirateUi::px(80), PirateUi::px(24)),
                   Qt::AlignRight | Qt::AlignVCenter, axisValue(0));
        p.drawText(QRectF(area.left(), area.bottom() + PirateUi::px(6), area.width(), PirateUi::px(24)),
                   Qt::AlignLeft, "−60 s");
        p.drawText(QRectF(area.left(), area.bottom() + PirateUi::px(6), area.width(), PirateUi::px(24)),
                   Qt::AlignRight, "teraz");
        if (m_values.isEmpty())
            p.drawText(area, Qt::AlignCenter, PirateUi::text("Oczekiwanie na dane"));

        QPainterPath line;
        bool started = false;

        for (int i = 0; i < m_values.size(); ++i) {
            if (m_values[i] < 0) {
                started = false;
                continue;
            }

            double x = area.right() -
                (m_values.size() - 1 - i)
                * area.width() / 59.0;

            double ratio = std::clamp(
                m_values[i] / maximum,
                0.0, 1.0);

            double y = area.bottom() -
                       ratio * area.height();

            if (!started) {
                line.moveTo(x, y);
                started = true;
            } else {
                line.lineTo(x, y);
            }
        }

        p.setPen(QPen(m_color, PirateUi::px(2)));
        p.drawPath(line);
    }

private:
    QColor m_color;
    double m_maximum;
    QVector<double> m_values;
    QString m_unit = "%";
};

struct CpuSample
{
    quint64 total = 0;
    quint64 idle = 0;
    bool valid = false;
};

inline CpuSample cpuSample()
{
    const auto parts = readFile("/proc/stat")
        .split('\n').value(0)
        .simplified().split(' ');

    CpuSample sample;

    if (parts.size() < 9 || parts[0] != "cpu")
        return sample;

    for (int i = 1; i <= 8; ++i)
        sample.total += parts[i].toULongLong();

    sample.idle = parts[4].toULongLong()
                + parts[5].toULongLong();

    sample.valid = true;

    return sample;
}

struct MemorySample
{
    double total = 0;
    double available = 0;
};

inline MemorySample memorySample()
{
    MemorySample sample;

    for (const auto &line :
         readFile("/proc/meminfo").split('\n')) {

        const auto parts =
            line.simplified().split(' ');

        if (parts.size() < 2)
            continue;

        if (parts[0] == "MemTotal:")
            sample.total = parts[1].toDouble();

        if (parts[0] == "MemAvailable:")
            sample.available = parts[1].toDouble();
    }

    return sample;
}

struct NetworkSample
{
    quint64 rx = 0;
    quint64 tx = 0;
    bool valid = false;
};

inline NetworkSample networkSample()
{
    NetworkSample sample;

    for (const auto &line :
         readFile("/proc/net/dev").split('\n')) {

        int colon = line.indexOf(':');

        if (colon < 0)
            continue;

        QString name = QString::fromUtf8(
            line.left(colon).trimmed());

        // Pomijamy loopback i wirtualne interfejsy Dockera.
        if (!QFileInfo::exists(
            "/sys/class/net/" + name + "/device"))
            continue;

        const auto parts = line.mid(colon + 1)
            .simplified().split(' ');

        if (parts.size() < 16)
            continue;

        sample.rx += parts[0].toULongLong();
        sample.tx += parts[8].toULongLong();
        sample.valid = true;
    }

    return sample;
}

inline QString networkSpeed(double kib)
{
    if (kib >= 1024)
        return QString("%1 MiB/s")
            .arg(kib / 1024.0, 0, 'f', 2);

    return QString("%1 KiB/s")
        .arg(kib, 0, 'f', 1);
}

inline bool isNvme(const QStorageInfo &disk)
{
    if (!disk.isValid() || !disk.isReady())
        return false;

    QString device = QFile::decodeName(disk.device());
    QString resolved = QFileInfo(device).canonicalFilePath();

    return device.startsWith("/dev/nvme") ||
           resolved.startsWith("/dev/nvme");
}

struct Metric
{
    QLabel *label;
    Graph *graph;
};

inline Metric createMetric(
    QGridLayout *grid,
    int row, int column,
    const QString &name,
    const QColor &color,
    double maximum, const QString &unit = "%")
{
    auto *group = new QGroupBox(name);
    auto *layout = new QVBoxLayout(group);
    layout->setContentsMargins(PirateUi::px(12), PirateUi::px(12), PirateUi::px(12), PirateUi::px(12));
    layout->setSpacing(PirateUi::px(8));
    auto *label = new QLabel(PirateUi::text("Odczyt danych..."));

    PirateUi::role(label, "metric");
    label->setWordWrap(true);

    auto *graph = new Graph(color, maximum);
    graph->setUnit(unit);

    layout->addWidget(label);
    layout->addWidget(graph);

    grid->addWidget(group, row, column);

    return {label, graph};
}

inline void open(QWidget *parent)
{
    QDialog dialog(parent);

    dialog.setWindowTitle(
        PirateUi::text("Pirate-Box - Monitoring systemu"));

    auto *layout = PirateUi::dialogLayout(dialog, "activity");

    auto *title = new QLabel(PirateUi::text("Monitoring systemu"));
    PirateUi::role(title, "heading");

    layout->addWidget(title);

    auto *grid = new QGridLayout;
    grid->setSpacing(PirateUi::px(20));

    auto cpu = createMetric(
        grid, 0, 0, PirateUi::text("Procesor"),
        PirateUi::chartColor(0), 100);

    auto ram = createMetric(
        grid, 0, 1, PirateUi::text("Pamięć RAM"),
        PirateUi::chartColor(1), 100);

    auto temperature = createMetric(
        grid, 1, 0, PirateUi::text("Temperatura CPU"),
        PirateUi::chartColor(2), 100, "°C");

    auto disk = createMetric(
        grid, 1, 1, PirateUi::text("Dysk NVMe"),
        PirateUi::chartColor(3), 100);

    auto download = createMetric(
        grid, 2, 0, PirateUi::text("Pobieranie"),
        PirateUi::chartColor(4), 0, "KiB/s");

    auto upload = createMetric(
        grid, 2, 1, PirateUi::text("Wysyłanie"),
        PirateUi::chartColor(5), 0, "KiB/s");

    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    layout->addLayout(grid, 1);

    auto *info = new QLabel(
        PirateUi::text("Odświeżanie: 1 s | Historia: 60 próbek"));
    PirateUi::role(info, "muted");

    layout->addWidget(info);

    auto *back = new QPushButton(PirateUi::text("Powrót"));
    layout->addWidget(back);

    QObject::connect(
        back, &QPushButton::clicked,
        &dialog, &QDialog::accept);

    CpuSample previousCpu = cpuSample();
    NetworkSample previousNet = networkSample();

    QElapsedTimer elapsed;
    elapsed.start();

    auto refresh = [&]() {

        // CPU
        CpuSample currentCpu = cpuSample();
        double cpuUsage = -1;

        if (currentCpu.valid &&
            previousCpu.valid &&
            currentCpu.total > previousCpu.total &&
            currentCpu.idle >= previousCpu.idle) {

            quint64 total =
                currentCpu.total - previousCpu.total;

            quint64 idle =
                currentCpu.idle - previousCpu.idle;

            cpuUsage = std::clamp(
                100.0 * (1.0 - double(idle) / total),
                0.0, 100.0);
        }

        previousCpu = currentCpu;

        cpu.label->setText(cpuUsage >= 0
            ? QString("%1%").arg(cpuUsage, 0, 'f', 1)
            : PirateUi::text("Brak danych"));

        cpu.graph->add(cpuUsage);

        // RAM
        MemorySample memory = memorySample();

        if (memory.total > 0) {
            double used = std::clamp(
                memory.total - memory.available,
                0.0, memory.total);

            double percent =
                used * 100.0 / memory.total;

            ram.label->setText(
                QString("%1 / %2 GiB (%3%)")
                .arg(used / 1048576.0, 0, 'f', 1)
                .arg(memory.total / 1048576.0, 0, 'f', 1)
                .arg(percent, 0, 'f', 0));

            ram.graph->add(percent);
        } else {
            ram.label->setText(PirateUi::text("Brak danych"));
            ram.graph->add(-1);
        }

        // Temperatura CPU
        bool tempOk = false;

        double temp = readFile(
            "/sys/class/thermal/thermal_zone0/temp")
            .trimmed().toDouble(&tempOk) / 1000.0;

        temperature.label->setText(tempOk
            ? QString("%1°C").arg(temp, 0, 'f', 1)
            : PirateUi::text("Brak danych"));

        temperature.graph->add(tempOk ? temp : -1);

        // NVMe
        QStorageInfo storage("/mnt/pirate-nvme");

        if (storage.rootPath() != "/mnt/pirate-nvme"
            || !isNvme(storage)) {
            storage = QStorageInfo("/");
        }

        if (isNvme(storage) && storage.bytesTotal() > 0) {

            double total = storage.bytesTotal();
            double used = total - storage.bytesFree();
            double percent = 100.0 * used / total;

            disk.label->setText(
                QString(PirateUi::text("%1 GiB wolne (%2% zajęte)"))
                .arg(storage.bytesAvailable()
                     / 1073741824.0, 0, 'f', 1)
                .arg(percent, 0, 'f', 0));

            disk.graph->add(percent);
        } else {
            disk.label->setText(PirateUi::text("Nie wykryto NVMe"));
            disk.graph->add(-1);
        }

        // Sieć
        NetworkSample currentNet = networkSample();
        double seconds = elapsed.restart() / 1000.0;

        double rx = -1;
        double tx = -1;

        if (seconds > 0 &&
            currentNet.valid &&
            previousNet.valid &&
            currentNet.rx >= previousNet.rx &&
            currentNet.tx >= previousNet.tx) {

            rx = (currentNet.rx - previousNet.rx)
                 / seconds / 1024.0;

            tx = (currentNet.tx - previousNet.tx)
                 / seconds / 1024.0;
        }

        previousNet = currentNet;

        download.label->setText(rx >= 0
            ? networkSpeed(rx) : PirateUi::text("Brak danych"));

        upload.label->setText(tx >= 0
            ? networkSpeed(tx) : PirateUi::text("Brak danych"));

        download.graph->add(rx);
        upload.graph->add(tx);
    };

    QTimer timer(&dialog);

    QObject::connect(
        &timer, &QTimer::timeout,
        &dialog, refresh);

    timer.start(1000);

    back->setFocus();

    dialog.exec();
}

}
