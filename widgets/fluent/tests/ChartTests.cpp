#include <vizkit/fluent/Fluent.h>
#include "OffscreenPlatform.h"
#include "../src/charts/ChartAxes.h"

#include <QAccessible>
#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTest>
#include <QTextStream>
#include <algorithm>
#include <cmath>
#include <limits>

using namespace vizkit::fluent;

namespace {

template<typename Chart>
class TestPlot : public Chart
{
public:
    using Chart::chartRect;
};

class TestArea final : public FluentAreaChart
{
public:
    using FluentAreaChart::areaBands;
};

class TestScatter final : public FluentScatterChart
{
public:
    using FluentScatterChart::chartRect;
    QRegion updated;

protected:
    void paintEvent(QPaintEvent* event) override
    {
        updated += event->region();
        FluentScatterChart::paintEvent(event);
    }
};

class TestLine final : public FluentLineChart
{
public:
    int paints = 0;
    qint64 lastPaintNs = 0;
    int dataUpdates = 0;
    mutable int dataChecks = 0;

protected:
    bool hasPlotData() const override
    {
        ++dataChecks;
        return FluentLineChart::hasPlotData();
    }

    void chartDataChanged() override
    {
        ++dataUpdates;
        FluentLineChart::chartDataChanged();
    }

    void paintEvent(QPaintEvent* event) override
    {
        QElapsedTimer timer;
        timer.start();
        ++paints;
        FluentLineChart::paintEvent(event);
        lastPaintNs = timer.nsecsElapsed();
    }
};

bool nonBlank(const QImage& image)
{
    if (image.isNull())
        return false;
    const auto first = image.pixel(image.width() / 2, image.height() / 2);
    for (int y = image.height() / 8; y < image.height() * 7 / 8; ++y) {
        for (int x = image.width() / 8; x < image.width() * 7 / 8; ++x) {
            if (image.pixel(x, y) != first)
                return true;
        }
    }
    return false;
}

double luminance(QColor color)
{
    const auto linear = [](double component) {
        return component <= 0.04045 ? component / 12.92 : std::pow((component + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

void sampleModel(FluentChartModel& model)
{
    model.setSeries({
        {QStringLiteral("East"), {{0, 18}, {25, 22}, {50, 20}, {75, 25}, {100, 22}}, 0, true},
        {QStringLiteral("West"), {{0, 16}, {25, 21}, {50, 16}, {75, 19}, {100, 15}}, 1, true}
    });
}

void moveCursor(QWidget& widget, QPointF position)
{
    QMouseEvent event(QEvent::MouseMove, position, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&widget, &event);
}

bool hasChartInk(const QImage& image, QColor ink)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y) == ink)
                return true;
        }
    }
    return false;
}

int measurePerformance()
{
    QTextStream output(stdout);
    FluentTheme::instance().setMode(FluentTheme::Mode::Light);
    FluentTheme::instance().setReduceMotion(true);
    constexpr int width = 900;
    constexpr int height = 320;
    constexpr qint64 epoch = 1780653600000;
    constexpr int maxWaitMs = 6500;
    constexpr int readings = 3;
    constexpr int msPerSecond = 1000;
    constexpr double nsPerMs = 1000000;
    output << "Offscreen " << width << 'x' << height << " logical pixels\n";
    output << "Input Hz | Actual paints/s | Accepted points/s | Average paint ms\n";
    for (const int rate : {1, 5, 10, 30, 60}) {
        FluentRealtimeChart view;
        view.resize(width, height);
        view.setTitle(QStringLiteral("Workstation load"));
        view.setSeriesNames({QStringLiteral("CPU"), QStringLiteral("Memory")});
        view.setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("%"), 0});
        const auto append = [&view, epoch, msPerSecond](qint64 timestamp) {
            const double time = static_cast<double>(timestamp - epoch) / msPerSecond;
            view.append(0, timestamp, 46 + 13 * std::sin(time * 1.3) + 8 * std::cos(time * 3.8));
            view.append(1, timestamp, 64 + 9 * std::sin(time * 0.7) + 4 * std::cos(time * 1.6));
        };
        const int interval = qRound(qreal(msPerSecond) / rate);
        for (qint64 t = epoch - view.windowDuration(); t <= epoch; t += interval)
            append(t);
        QElapsedTimer clock;
        clock.start();
        QTimer feed;
        feed.setTimerType(Qt::PreciseTimer);
        QObject::connect(&feed, &QTimer::timeout, &view, [&] { append(epoch + clock.elapsed()); });
        QEventLoop loop;
        int intervals = 0;
        FluentRealtimeChart::Metrics sum;
        QObject::connect(&view, &FluentRealtimeChart::metricsChanged, &loop, [&] {
            if (++intervals == 1)
                return;
            const auto value = view.metrics();
            sum.framesPerSecond += value.framesPerSecond;
            sum.pushesPerSecond += value.pushesPerSecond;
            sum.averagePaintMs += value.averagePaintMs;
            if (intervals == readings + 1)
                loop.quit();
        });
        view.show();
        feed.start(interval);
        QTimer watchdog;
        watchdog.setSingleShot(true);
        QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
        watchdog.start(maxWaitMs);
        loop.exec();
        if (intervals != readings + 1)
            return 1;
        output << rate << " | " << QString::number(sum.framesPerSecond / readings, 'f', 2)
               << " | " << QString::number(sum.pushesPerSecond / readings, 'f', 2)
               << " | " << QString::number(sum.averagePaintMs / readings, 'f', 2) << '\n';
        output.flush();
    }

    FluentChartSeries signal{QStringLiteral("Indoor temperature"), {}};
    constexpr int sampleCount = 100000;
    signal.points.reserve(sampleCount);
    for (int i = 0; i < sampleCount; ++i)
        signal.points.append(QPointF(i, 21 + 3 * std::sin(i / 6000.0) + 0.08 * std::cos(i * 0.41)));
    FluentChartModel model;
    model.setSeries({signal});
    TestLine line;
    line.resize(width, height);
    line.setTitle(QStringLiteral("100,000 samples"));
    const FluentAxis y{FluentAxis::Scale::Numeric, QStringLiteral("C"), 1};
    line.setYAxis(y);
    line.setModel(&model);
    line.show();
    QApplication::processEvents();
    line.grab();
    QVector<qint64> rebuilt;
    QVector<qint64> cached;
    for (int i = 0; i < 20; ++i) {
        line.setYAxis(y);
        line.grab();
        rebuilt.append(line.lastPaintNs);
        line.grab();
        cached.append(line.lastPaintNs);
    }
    std::sort(rebuilt.begin(), rebuilt.end());
    std::sort(cached.begin(), cached.end());
    output << "100,000 points at DPR " << line.devicePixelRatioF()
           << " | rebuilt median " << QString::number(rebuilt.at(rebuilt.size() / 2) / nsPerMs, 'f', 2)
           << " ms | cached median " << QString::number(cached.at(cached.size() / 2) / nsPerMs, 'f', 2) << " ms\n";
    return 0;
}

} // namespace

class ChartTests final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void numericTicks();
    void timeTicks();
    void ringBuffer();
    void modelOrdering();
    void modelRefresh();
    void modelAdapter();
    void modelAdapterCellRanges();
    void nearestAndDecimation();
    void hitTesting();
    void areaBands();
    void categoricalAndScatterWidgets();
    void scatterHoverDamageAndHit();
    void themesAndStates();
    void legendAndNavigation();
    void legendOverflow();
    void legendWrap();
    void legendElision();
    void realtimeMetricsAndPause();
    void realtimeWrappedWindow();
    void sparklineVariants();
    void sparklineDelegate();
};

void ChartTests::init()
{
    auto& theme = FluentTheme::instance();
    theme.setMode(FluentTheme::Mode::Light);
    theme.resetAccent();
    theme.setReduceMotion(true);
}

void ChartTests::numericTicks()
{
    const FluentAxis axis;
    const auto ticks = axis.ticks({-9, 11}, 6);
    QCOMPARE(ticks.size(), 4);
    QCOMPARE(ticks.first().value, -5.0);
    QCOMPARE(ticks.at(1).label, QStringLiteral("0"));
    QCOMPARE(ticks.last().value, 10.0);
    QCOMPARE(axis.ticks({11, -9}, 6).first().value, ticks.first().value);
    QVERIFY(FluentAxis::targetTickCount(800, 70) > FluentAxis::targetTickCount(200, 70));

    const double limit = (std::numeric_limits<double>::max)();
    const FluentChartRange ranges[] = {{-limit, limit}, {-1e-220, 1e-220}, {56, 56}, {0, 0}};
    for (const auto range : ranges) {
        const auto marks = axis.ticks(range, 7);
        const auto bounds = FluentAxis::normalized(range);
        QVERIFY(marks.size() >= 2);
        for (int i = 0; i < marks.size(); ++i) {
            QVERIFY(std::isfinite(marks.at(i).value));
            QVERIFY(marks.at(i).value >= bounds.minimum && marks.at(i).value <= bounds.maximum);
            if (i > 0) {
                QVERIFY(marks.at(i - 1).value < marks.at(i).value);
                QVERIFY(marks.at(i - 1).label != marks.at(i).label);
            }
        }
    }
    const FluentAxis meters{FluentAxis::Scale::Numeric, QStringLiteral("m"), 2};
    QCOMPARE(meters.format(1.25), QStringLiteral("1.25 m"));
    QCOMPARE(FluentAxis::fraction({-limit, limit}, 0), 0.5);
    QCOMPARE(FluentAxis::valueAt({-limit, limit}, 0.5), 0.0);
}

void ChartTests::timeTicks()
{
    const FluentAxis axis{FluentAxis::Scale::Time, {}, -1};
    QCOMPARE(axis.format(0), QStringLiteral("1970-01-01 00:00:00.000 UTC"));
    const auto milliseconds = axis.ticks({-280, 270}, 6);
    QCOMPARE(milliseconds.size(), 3);
    QCOMPARE(milliseconds.first().value, -200.0);
    QCOMPARE(milliseconds.first().label, QStringLiteral("23:59:59.800"));
    const auto seconds = axis.ticks({750, 6300}, 6);
    QCOMPARE(seconds.first().value, 2000.0);
    QCOMPARE(seconds.first().label, QStringLiteral("00:00:02"));
    const auto minutes = axis.ticks({1000, 302000}, 6);
    QCOMPARE(minutes.first().label, QStringLiteral("00:02"));
    const auto hours = axis.ticks({1000, 21601000}, 6);
    QCOMPARE(hours.first().label, QStringLiteral("02:00"));
    const auto days = axis.ticks({1000, 432002000}, 6);
    QCOMPARE(days.first().value, 172800000.0);
    QCOMPARE(days.first().label, QStringLiteral("1970-01-03"));
}

void ChartTests::ringBuffer()
{
    FluentRingBuffer<int> buffer(4);
    for (int i = 1; i <= 7; ++i)
        buffer.push(i);
    QCOMPARE(buffer.size(), 4);
    QVector<int> flattened;
    for (const auto segment : {buffer.firstSegment(), buffer.secondSegment()}) {
        for (int i = 0; i < segment.size; ++i)
            flattened.append(segment.data[i]);
    }
    QCOMPARE(flattened.size(), 4);
    for (int i = 0; i < flattened.size(); ++i)
        QCOMPARE(flattened.at(i), i + 4);
    QCOMPARE(buffer.at(0), 4);
    QCOMPARE(buffer.at(3), 7);
    buffer.setCapacity(2);
    QCOMPARE(buffer.capacity(), 2);
    QCOMPARE(buffer.at(0), 6);
    buffer.setCapacity(5);
    QCOMPARE(buffer.at(1), 7);
    buffer.clear();
    QVERIFY(buffer.isEmpty());
    QCOMPARE(buffer.firstSegment().size, 0);
    buffer.push(8);
    QCOMPARE(buffer.at(0), 8);
    buffer.setCapacity(0);
    buffer.push(9);
    QVERIFY(buffer.isEmpty());
}

void ChartTests::modelOrdering()
{
    FluentChartModel model;
    QSignalSpy data(&model, &FluentChartModel::dataChanged);
    QSignalSpy series(&model, &FluentChartModel::seriesChanged);
    model.setSeries({{QStringLiteral("Temperature"), {{4, 3}, {1, 2}, {4, 5}}}});
    QCOMPARE(series.count(), 1);
    QCOMPARE(data.count(), 1);
    QCOMPARE(model.series().first().points, (QVector<QPointF>{{1, 2}, {4, 3}, {4, 5}}));
    model.setPoints(0, {{3, 3}, {0, std::numeric_limits<double>::quiet_NaN()}});
    QCOMPARE(model.series().first().points, (QVector<QPointF>{{3, 3}}));
    QCOMPARE(data.count(), 2);
    QCOMPARE(series.count(), 1);
    model.setSeriesVisible(0, false);
    QCOMPARE(series.count(), 2);
    QVERIFY(!model.series().first().visible);

    model.setPoints(0, {{5, 2}, {0, std::numeric_limits<double>::quiet_NaN()}, {1, 4}}, {25, 100, 12});
    QCOMPARE(model.series().first().points, (QVector<QPointF>{{1, 4}, {5, 2}}));
    const auto& sizes = model.series().first().pointSizes;
    QCOMPARE(sizes.size(), 2);
    QCOMPARE(sizes.at(0), qreal(12));
    QCOMPARE(sizes.at(1), qreal(25));
}

void ChartTests::modelRefresh()
{
    FluentChartModel model;
    TestLine line;
    line.setModel(&model);
    line.dataChecks = line.dataUpdates = 0;

    QSignalSpy seriesChanges(&model, &FluentChartModel::seriesChanged);
    QSignalSpy pointChanges(&model, &FluentChartModel::pointsChanged);
    QSignalSpy dataChanges(&model, &FluentChartModel::dataChanged);
    model.setSeries({{QStringLiteral("Trace"), {{1, 3}, {2, 5}}, -1, true}});
    QCOMPARE(line.dataUpdates, 1);
    QCOMPARE(line.dataChecks, 1);
    QCOMPARE(seriesChanges.size(), 1);
    QCOMPARE(pointChanges.size(), 1);
    QCOMPARE(dataChanges.size(), 1);

    model.setPoints(0, {{1, 4}, {2, 8}});
    QCOMPARE(line.dataUpdates, 2);
    QCOMPARE(line.dataChecks, 2);
    QCOMPARE(seriesChanges.size(), 1);
    QCOMPARE(pointChanges.size(), 2);
    QCOMPARE(dataChanges.size(), 2);

    model.setSeriesVisible(0, false);
    QCOMPARE(line.dataUpdates, 3);
    QCOMPARE(line.dataChecks, 3);
    QCOMPARE(seriesChanges.size(), 2);
    QCOMPARE(pointChanges.size(), 2);
    QCOMPARE(dataChanges.size(), 2);
}

void ChartTests::modelAdapter()
{
    auto* source = new QStandardItemModel(3, 3);
    source->setHorizontalHeaderLabels({QStringLiteral("Time"), QStringLiteral("East"), QStringLiteral("West")});
    source->setData(source->index(0, 0), QDateTime::fromMSecsSinceEpoch(2000, Qt::UTC));
    source->setData(source->index(1, 0), 1000);
    source->setData(source->index(0, 1), 21);
    source->setData(source->index(1, 1), 20);
    source->setData(source->index(0, 2), QStringLiteral("no reading"));
    source->setData(source->index(1, 2), 15);
    source->setData(source->index(2, 1), 40);

    FluentChartModelAdapter adapter;
    adapter.setSourceModel(source);
    QCOMPARE(adapter.series().size(), 2);
    QCOMPARE(adapter.series().at(0).name, QStringLiteral("East"));
    QCOMPARE(adapter.series().at(0).points, (QVector<QPointF>{{1000, 20}, {2000, 21}}));
    QCOMPARE(adapter.series().at(1).points, (QVector<QPointF>{{1000, 15}}));
    adapter.setSeriesVisible(1, false);
    QSignalSpy changes(&adapter, &FluentChartModel::dataChanged);
    source->setData(source->index(0, 2), 18);
    QCOMPARE(changes.count(), 1);
    QVERIFY(!adapter.series().at(1).visible);
    QCOMPARE(adapter.series().at(1).points.last(), QPointF(2000, 18));
    QVERIFY(source->insertColumn(1));
    QVERIFY(!adapter.series().at(2).visible);
    QVERIFY(source->removeColumn(1));
    source->setHeaderData(2, Qt::Horizontal, QStringLiteral("West studio"));
    QCOMPARE(adapter.series().at(1).name, QStringLiteral("West studio"));
    QVERIFY(!adapter.series().at(1).visible);
    QVERIFY(source->removeRow(1));
    QCOMPARE(adapter.series().at(0).points, (QVector<QPointF>{{2000, 21}}));
    adapter.setDataRole(Qt::UserRole);
    QVERIFY(adapter.series().at(0).points.isEmpty());
    delete source;
    QVERIFY(!adapter.sourceModel());
    QVERIFY(adapter.series().isEmpty());
}

void ChartTests::modelAdapterCellRanges()
{
    QStandardItemModel source(4, 3);
    const auto put = [&](int row, int column, const QVariant& value) {
        source.setData(source.index(row, column), value);
    };
    const double x[] = {20, 10, 20, 30};
    for (int row = 0; row < 4; ++row) {
        put(row, 0, x[row]);
        put(row, 1, row + 1);
        put(row, 2, row + 10);
    }
    FluentChartModelAdapter adapter;
    adapter.setSourceModel(&source);
    adapter.setSeriesVisible(1, false);
    TestLine line;
    line.setModel(&adapter);
    QSignalSpy detail(&adapter, &FluentChartModel::pointsChanged);
    QSignalSpy legacy(&adapter, &FluentChartModel::dataChanged);
    const int initialUpdates = line.dataUpdates;
    put(2, 2, 80);
    QCOMPARE(line.dataUpdates, initialUpdates);
    QCOMPARE(detail.takeFirst(), (QList<QVariant>{1, 1}));
    QCOMPARE(legacy.size(), 1);
    QCOMPARE(adapter.series().at(1).points, (QVector<QPointF>{{10, 11}, {20, 10}, {20, 80}, {30, 13}}));

    source.setData(source.index(2, 1), 90, Qt::UserRole);
    QVERIFY(detail.isEmpty());
    {
        const QSignalBlocker block(&source);
        put(1, 0, 20);
        put(1, 1, QStringLiteral("unavailable"));
        put(2, 0, 10);
        put(2, 1, 42);
    }
    emit source.dataChanged(source.index(1, 0), source.index(2, 1), {});
    QCOMPARE(detail.takeFirst(), (QList<QVariant>{0, 1}));
    QCOMPARE(adapter.series().at(0).points, (QVector<QPointF>{{10, 42}, {20, 1}, {30, 4}}));
    QCOMPARE(adapter.series().at(1).points, (QVector<QPointF>{{10, 80}, {20, 10}, {20, 11}, {30, 13}}));
    put(1, 1, 12);
    QCOMPARE(adapter.series().at(0).points, (QVector<QPointF>{{10, 42}, {20, 1}, {20, 12}, {30, 4}}));
    put(0, 0, QVariant());
    QCOMPARE(adapter.series().at(0).points, (QVector<QPointF>{{10, 42}, {20, 12}, {30, 4}}));
    QVERIFY(!adapter.series().at(1).visible);

    // Public point setters are still available on an adapter. The next source
    // update restores the mappings even if a caller replaced that series.
    adapter.setPoints(0, {{-5, 0}});
    put(2, 1, 45);
    QCOMPARE(adapter.series().at(0).points, (QVector<QPointF>{{10, 45}, {20, 12}, {30, 4}}));
}

void ChartTests::nearestAndDecimation()
{
    const QVector<QPointF> points{{1, 3}, {5, 7}, {8, 4}};
    QCOMPARE(FluentChartMath::nearestX({}, 0), -1);
    QCOMPARE(FluentChartMath::nearestX(points, -2), 0);
    QCOMPARE(FluentChartMath::nearestX(points, 3), 0);
    QCOMPARE(FluentChartMath::nearestX(points, 6), 1);
    QCOMPARE(FluentChartMath::nearestX(points, 20), 2);
    QVector<QPointF> dense;
    for (int i = 0; i < 100000; ++i) {
        const int sample = i % 1000;
        const double value = sample == 423 ? -300 : sample == 517 ? 900 : 40;
        dense.append(QPointF(i, value));
    }
    const auto reduced = FluentChartMath::decimate(dense, {0, 100000}, 100);
    QVERIFY(reduced.size() <= 400);
    QCOMPARE(reduced.first(), dense.first());
    QCOMPARE(reduced.last(), dense.last());
    for (int i = 0; i < 100; ++i) {
        QVERIFY(reduced.contains(QPointF(i * 1000 + 423, -300)));
        QVERIFY(reduced.contains(QPointF(i * 1000 + 517, 900)));
    }
    const auto clipped = FluentChartMath::decimate(points, {2, 7}, 5);
    QCOMPARE(clipped, points);
}

void ChartTests::hitTesting()
{
    const QVector<QRectF> bars{{0, 0, 8, 12}, {12, 0, 6, 15}, {24, 0, 0, 12}};
    QCOMPARE(FluentChartMath::hitBar(bars, {7, 11}), 0);
    QCOMPARE(FluentChartMath::hitBar(bars, {15, 12}), 1);
    QCOMPARE(FluentChartMath::hitBar(bars, {10, 8}), -1);
    QCOMPARE(FluentChartMath::hitBar(bars, {24, 8}), -1);

    const QVector<FluentChartMarker> markers{{{2, 2}, 5}, {{6, 2}, 3}, {{16, 2}, 1}};
    QCOMPARE(FluentChartMath::hitScatter(markers, {2, 2}), 0);
    QCOMPARE(FluentChartMath::hitScatter(markers, {5, 2}), 1);
    QCOMPARE(FluentChartMath::hitScatter(markers, {16, 4}), -1);

    const QVector<qreal> quadrants{90, 90, 90, 90};
    QCOMPARE(FluentChartMath::hitPie({0, -7}, {}, 10, 4, quadrants), 0);
    QCOMPARE(FluentChartMath::hitPie({7, 0}, {}, 10, 4, quadrants), 1);
    QCOMPARE(FluentChartMath::hitPie({0, 7}, {}, 10, 4, quadrants), 2);
    QCOMPARE(FluentChartMath::hitPie({-7, 0}, {}, 10, 4, quadrants), 3);
    QCOMPARE(FluentChartMath::hitPie({1, 1}, {}, 10, 4, quadrants), -1);
    QCOMPARE(FluentChartMath::hitPie({0, -11}, {}, 10, 4, quadrants), -1);
}

void ChartTests::areaBands()
{
    FluentChartModel model;
    model.setSeries({
        {QStringLiteral("Base"), {{0, 4}, {2, -4}}},
        {QStringLiteral("Second"), {{0, 3}, {0.5, 3}, {2, -2}}}
    });
    TestArea area;
    area.resize(520, 300);
    area.setModel(&model);
    area.show();
    const auto overlay = area.grab().toImage();
    area.setStacked(true);
    auto bands = area.areaBands();
    QCOMPARE(bands.size(), 4);
    QCOMPARE(bands.at(0).edge.last(), QPointF(1, 0));
    QCOMPARE(bands.at(2).baseline.at(1), QPointF(0.5, 2));
    QCOMPARE(bands.at(2).edge.at(1), QPointF(0.5, 5));
    QCOMPARE(bands.at(3).edge.last(), QPointF(2, -6));
    auto stacked = area.grab().toImage();
    QVERIFY(nonBlank(stacked));
    QVERIFY(stacked != overlay);
    area.setGradientEnabled(true);
    QVERIFY(stacked != area.grab().toImage());
    model.setSeriesVisible(0, false);
    bands = area.areaBands();
    QCOMPARE(bands.size(), 2);
    QCOMPARE(bands.at(1).edge.last(), QPointF(2, -2));

    // Between duplicate positions the scalar path interpolated to the first
    // value at the next X, but used the last value at the exact position.
    model.setSeries({
        {QStringLiteral("Base"), {{0, 4}, {2, 9}, {2, 2}, {4, -2}}},
        {QStringLiteral("Second"), {{1, 1}, {3, 1}}},
        {QStringLiteral("Hidden"), {{1.5, 99}}, -1, false}
    });
    bands = area.areaBands();
    QCOMPARE(bands.size(), 3);
    QCOMPARE(bands.at(0).edge, (QVector<QPointF>{{0, 4}, {1, 6.5}, {2, 2}, {3, 0}}));
    QCOMPARE(bands.at(1).edge, (QVector<QPointF>{{3, 0}, {4, -2}}));
    QCOMPARE(bands.at(2).baseline, (QVector<QPointF>{{0, 4}, {1, 6.5}, {2, 2}, {3, 0}, {4, 0}}));
    QCOMPARE(bands.at(2).edge, (QVector<QPointF>{{0, 4}, {1, 7.5}, {2, 3}, {3, 1}, {4, 0}}));
}

void ChartTests::categoricalAndScatterWidgets()
{
    FluentChartModel model;
    model.setSeries({{QStringLiteral("East"), {{0, 15}}}, {QStringLiteral("West"), {{0, 10}}}});
    TestPlot<FluentBarChart> bar;
    bar.setCategories({QStringLiteral("June")});
    bar.setStacked(true);
    bar.setValueLabelsVisible(true);
    bar.setModel(&model);
    bar.resize(540, 320);
    bar.show();
    const auto columns = bar.grab().toImage();
    moveCursor(bar, bar.chartRect().center());
    QVERIFY(columns != bar.grab().toImage());
    bar.setOrientation(FluentBarChart::Orientation::Horizontal);
    const auto horizontal = bar.grab().toImage();
    QVERIFY(nonBlank(horizontal) && horizontal != columns);

    TestPlot<FluentPieChart> pie;
    pie.setModel(&model);
    pie.setLabelsVisible(true);
    pie.resize(bar.size());
    pie.show();
    const auto whole = pie.grab().toImage();
    moveCursor(pie, pie.chartRect().center() + QPointF(72, 0));
    const auto popped = pie.grab().toImage();
    QVERIFY(popped != whole);
    pie.setInnerRadiusRatio(0.6);
    pie.setCenterText(QStringLiteral("June"));
    moveCursor(pie, pie.chartRect().center());
    const auto donut = pie.grab().toImage();
    QVERIFY(donut != whole && donut != popped);
    auto items = pie.findChildren<QCheckBox*>();
    QCOMPARE(items.size(), 2);
    items.at(0)->setFocus(Qt::TabFocusReason);
    QTest::keyClick(items.at(0), Qt::Key_Space);
    QVERIFY(!model.series().first().visible);
    QTest::mouseClick(items.at(1), Qt::LeftButton);
    QVERIFY(pie.emptyState()->isVisible());
    QTest::mouseClick(items.at(1), Qt::LeftButton);
    QVERIFY(!pie.emptyState()->isVisible());
    QVERIFY(nonBlank(pie.grab().toImage()));
    FluentTheme::instance().setMode(FluentTheme::Mode::Dark);
    QVERIFY(pie.grab().toImage() != donut);
    QVERIFY(bar.grab().toImage() != horizontal);

    model.setSeries({{QStringLiteral("Sensor"), {{10, 20}, {15, 23}, {20, 26}}}});
    TestPlot<FluentScatterChart> scatter;
    scatter.setModel(&model);
    scatter.resize(bar.size());
    scatter.show();
    const auto dots = scatter.grab().toImage();
    model.setPoints(0, model.series().first().points, {10, 48, 20});
    const auto bubbles = scatter.grab().toImage();
    QVERIFY(nonBlank(bubbles) && dots != bubbles);
    moveCursor(scatter, scatter.chartRect().center() + QPointF(9, -10));
    QVERIFY(scatter.grab().toImage() != bubbles);
    FluentTheme::instance().setMode(FluentTheme::Mode::Light);
    QVERIFY(scatter.grab().toImage() != bubbles);
}

void ChartTests::scatterHoverDamageAndHit()
{
    FluentChartModel model;
    model.setSeries({
        {QStringLiteral("East"), {{0, 0}, {21, 34}, {78, 67}, {100, 100}}, 1, true},
        {QStringLiteral("West"), {{21, 34}}, 3, true, {38}}
    });
    TestScatter scatter;
    scatter.setLegendPosition(FluentChartBase::LegendPosition::Hidden);
    scatter.setModel(&model);
    scatter.setToolTipsEnabled(false);
    scatter.resize(700, 300);
    scatter.show();
    QApplication::processEvents();

    const auto clean = scatter.grab().toImage();
    const auto bounds = scatter.chartRect();
    const auto range = FluentAxis::padded({0, 100}, .10);
    const auto ticks = FluentAxis().ticks(range, FluentAxis::targetTickCount(
        bounds.height(), chart::captionHeight() + FluentTokens::space(FluentSpace::M)));
    const auto plot = chart::plotBounds(bounds, chart::labelWidth(ticks));
    const auto left = chart::mapPoint(plot, range, range, {21, 34});
    const auto right = chart::mapPoint(plot, range, range, {78, 67});
    const auto cursor = left + QPointF(2, 0);
    const auto radius = qreal(FluentTokens::space(FluentSpace::Sn)) / 2;
    const auto bubble = qreal(qMin(38, FluentTokens::space(FluentSpace::Xxxl))) / 2;
    const QVector<FluentChartMarker> reference{{left, radius}, {right, radius}, {left, bubble}};
    const int hit = FluentChartMath::hitScatter(reference, cursor);
    QCOMPARE(hit, 2);
    auto expected = clean;
    {
        QPainter painter(&expected);
        painter.setClipRect(plot);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(FluentTheme::instance().tokens().chartColor(3), FluentTokens::stroke(FluentStroke::Thick)));
        const auto outline = reference.at(hit).radius + FluentTokens::space(FluentSpace::Xxs);
        painter.drawEllipse(reference.at(hit).center, outline, outline);
    }
    moveCursor(scatter, cursor);
    QCOMPARE(scatter.grab().toImage(), expected);

    scatter.setToolTipsEnabled(true);
    QApplication::processEvents();
    scatter.updated = {};
    moveCursor(scatter, right);
    QApplication::processEvents();
    QVERIFY(scatter.updated.contains(left.toPoint()));
    QVERIFY(scatter.updated.contains(right.toPoint()));
    QVERIFY(!scatter.updated.contains(scatter.rect().center()));
    scatter.updated = {};
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(&scatter, &leave);
    QApplication::processEvents();
    QVERIFY(scatter.updated.contains(right.toPoint()));
    QVERIFY(!scatter.updated.contains(left.toPoint()));
    QCOMPARE(scatter.grab().toImage(), clean);
}

void ChartTests::themesAndStates()
{
    auto& theme = FluentTheme::instance();
    const FluentTokens light(false);
    const FluentTokens dark(true);
    for (int i = 0; i < FluentTokens::chartPaletteSize(); ++i) {
        QVERIFY(light.chartColor(i) != dark.chartColor(i));
        for (const auto* palette : {&light, &dark}) {
            const double ink = luminance(palette->chartColor(i));
            const double fill = luminance(palette->color(FluentColor::NeutralBackground1));
            QVERIFY((qMax(ink, fill) + 0.05) / (qMin(ink, fill) + 0.05) >= 3.0);
        }
    }

    TestLine chart;
    chart.resize(520, 270);
    chart.show();
    QVERIFY(chart.emptyState()->isVisible());
    const auto empty = chart.grab().toImage();
    QVERIFY(nonBlank(empty));
    chart.setLoading(true);
    QVERIFY(!chart.emptyState()->isVisible());
    QVERIFY(chart.findChild<FluentSkeleton*>()->isVisible());
    const auto loading = chart.grab().toImage();
    QCOMPARE(loading.pixelColor(loading.width() / 2, loading.height() / 2),
             theme.tokens().color(FluentColor::NeutralBackground3));
    QVERIFY(empty != loading);

    auto* model = new FluentChartModel(&chart);
    sampleModel(*model);
    chart.setModel(model);
    chart.setLoading(false);
    const auto lightGrab = chart.grab().toImage();
    QVERIFY(nonBlank(lightGrab));
    QVERIFY(!chart.plotRect().isEmpty());
    const int before = chart.paints;
    theme.setMode(FluentTheme::Mode::Dark);
    QTRY_VERIFY(chart.paints > before);
    const auto darkGrab = chart.grab().toImage();
    QVERIFY(nonBlank(darkGrab));
    QVERIFY(darkGrab != lightGrab);
    const auto ink = theme.tokens().chartColor(0);
    theme.setAccent(QColor(QStringLiteral("#9B4FAA")));
    QVERIFY(ink != theme.tokens().chartColor(0));
    QVERIFY(chart.grab().toImage() != darkGrab);
    delete model;
    QVERIFY(!chart.model());
    QVERIFY(chart.emptyState()->isVisible());
}

void ChartTests::legendAndNavigation()
{
    FluentChartModel model;
    sampleModel(model);
    FluentLineChart chart;
    chart.resize(520, 270);
    chart.setModel(&model);
    chart.show();
    chart.grab();
    auto legend = chart.findChildren<QCheckBox*>();
    QCOMPARE(legend.size(), 2);
    auto* east = legend.first();
    QCOMPARE(east->accessibleName(), QStringLiteral("East"));
    const auto* accessible = QAccessible::queryAccessibleInterface(east);
    QVERIFY(accessible);
    QCOMPARE(accessible->role(), QAccessible::CheckBox);
    QTest::mouseClick(east, Qt::LeftButton);
    QVERIFY(!model.series().first().visible);
    east->setFocus(Qt::TabFocusReason);
    QTest::keyClick(east, Qt::Key_Space);
    QVERIFY(model.series().first().visible);

    const FluentChartRange full{0, 100};
    const auto leftZoom = FluentChartMath::zoom(full, full, 0.25, 0.5, 0.01);
    QCOMPARE(leftZoom.minimum, 12.5);
    QCOMPARE(leftZoom.maximum, 62.5);
    QCOMPARE(FluentChartMath::pan(leftZoom, full, 4).maximum, 100.0);
    QCOMPARE(FluentChartMath::pan(leftZoom, full, -4).minimum, 0.0);
    QCOMPARE(FluentChartMath::zoom(full, full, 0.5, 0, 0.25).minimum, 37.5);

    QSignalSpy changes(&chart, &FluentLineChart::visibleRangeChanged);
    const auto original = chart.grab().toImage();
    const QPoint cursor = chart.plotRect().center().toPoint();
    QMouseEvent hover(QEvent::MouseMove, cursor, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&chart, &hover);
    QVERIFY(chart.grab().toImage() != original);
    QWheelEvent wheel(cursor, chart.mapToGlobal(cursor), QPoint(), QPoint(0, 120),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&chart, &wheel);
    const auto zoomed = chart.visibleRange();
    QVERIFY(zoomed.minimum > full.minimum && zoomed.maximum < full.maximum);
    QTest::mousePress(&chart, Qt::LeftButton, Qt::NoModifier, cursor);
    const QPoint dragged = cursor - QPoint(30, 0);
    QMouseEvent move(QEvent::MouseMove, dragged, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&chart, &move);
    QTest::mouseRelease(&chart, Qt::LeftButton, Qt::NoModifier, dragged);
    QVERIFY(chart.visibleRange().minimum > zoomed.minimum);
    QTest::mouseDClick(&chart, Qt::LeftButton, Qt::NoModifier, cursor);
    QVERIFY(chart.visibleRange() == full);
    QCOMPARE(changes.count(), 3);

    chart.setFocus(Qt::TabFocusReason);
    QTest::keyClick(&chart, Qt::Key_Plus);
    const auto keyboardZoom = chart.visibleRange();
    QVERIFY(keyboardZoom.minimum > full.minimum);
    QTest::keyClick(&chart, Qt::Key_Right);
    QVERIFY(chart.visibleRange().minimum > keyboardZoom.minimum);
    QTest::keyClick(&chart, Qt::Key_Home);
    QVERIFY(chart.visibleRange() == full);
}

void ChartTests::legendOverflow()
{
    QVector<FluentChartSeries> series;
    for (int i = 0; i < 15; ++i)
        series.append({QStringLiteral("Sensor %1").arg(i + 1, 2, 10, QLatin1Char('0')), {{0, 1}, {1, 2}}});
    FluentChartModel model;
    model.setSeries(series);
    FluentLineChart chart;
    chart.resize(330, 250);
    chart.setModel(&model);
    chart.show();

    const auto chips = chart.findChildren<QCheckBox*>(QString(), Qt::FindDirectChildrenOnly);
    QCOMPARE(chips.size(), series.size());
    const int hidden = int(std::count_if(chips.cbegin(), chips.cend(), [](const QCheckBox* chip) {
        return chip->isHidden();
    }));
    QVERIFY(hidden > 0 && hidden < chips.size());
    auto* overflow = chart.findChild<QPushButton*>(QStringLiteral("fluent-chart-legend-overflow"));
    QVERIFY(overflow && overflow->isVisible());
    QCOMPARE(overflow->text(), QStringLiteral("+%1").arg(hidden));
    QVERIFY(!overflow->accessibleName().isEmpty());
    QCOMPARE(overflow->focusPolicy(), Qt::StrongFocus);

    const auto popupName = QStringLiteral("fluent-chart-legend-popup");
    QVERIFY(!chart.findChild<FluentPopupSurface*>(popupName));
    overflow->setFocus(Qt::TabFocusReason);
    QTest::keyClick(overflow, Qt::Key_Return);
    QPointer<FluentPopupSurface> popup = chart.findChild<FluentPopupSurface*>(popupName);
    QVERIFY(popup && popup->isVisible());
    const auto rows = popup->findChildren<QCheckBox*>();
    QCOMPARE(rows.size(), series.size());
    for (int i = 0; i < rows.size(); ++i)
        QCOMPARE(rows.at(i)->accessibleName(), series.at(i).name);
    auto* scroll = popup->findChild<QScrollArea*>();
    QVERIFY(scroll);
    QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0);

    QTest::mouseClick(rows.first(), Qt::LeftButton);
    QVERIFY(!model.series().first().visible);
    QVERIFY(!chips.first()->isChecked());
    model.setSeriesVisible(0, true);
    QVERIFY(rows.first()->isChecked());
    QVERIFY(chips.first()->isChecked());

    auto* search = popup->findChild<QLineEdit*>();
    QVERIFY(search && search->isVisible());
    QTest::keyClicks(search, QStringLiteral("sensor 15"));
    QVERIFY(rows.first()->isHidden());
    QVERIFY(rows.last()->isVisible());
    QTest::mouseClick(rows.last(), Qt::LeftButton);
    QVERIFY(!model.series().last().visible);
    QVERIFY(!chips.last()->isChecked());
    QTest::keyClick(search, Qt::Key_Escape);
    QTRY_VERIFY(popup.isNull());

    QTest::mouseClick(chips.first(), Qt::LeftButton);
    QTest::keyClick(overflow, Qt::Key_Space);
    popup = chart.findChild<FluentPopupSurface*>(popupName);
    QVERIFY(popup && popup->isVisible());
    QVERIFY(popup->findChild<QLineEdit*>()->text().isEmpty());
    QVERIFY(!popup->findChild<QCheckBox*>()->isChecked());
    QTest::mouseClick(&chart, Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
    QTRY_VERIFY(popup.isNull());
}

void ChartTests::legendWrap()
{
    QVector<FluentChartSeries> series(10, {QStringLiteral("Temperature sensor"), {{0, 1}}});
    FluentChartModel model;
    model.setSeries(series);
    FluentLineChart chart;
    chart.setLegendPosition(FluentChartBase::LegendPosition::Top);
    chart.setModel(&model);
    const auto chips = chart.findChildren<QCheckBox*>(QString(), Qt::FindDirectChildrenOnly);
    const int inset = FluentTokens::space(FluentSpace::M);
    const int gap = FluentTokens::space(FluentSpace::Xs);
    chart.resize(2 * (chips.first()->sizeHint().width() + inset) + gap, 260);
    chart.show();
    auto* overflow = chart.findChild<QPushButton*>(QStringLiteral("fluent-chart-legend-overflow"));
    QVERIFY(overflow && overflow->isVisible());
    QCOMPARE(chart.legendMaxRows(), 1);
    QCOMPARE(overflow->text(), QStringLiteral("+9"));
    const int top = chips.first()->y();

    QSignalSpy changes(&chart, &FluentChartBase::legendMaxRowsChanged);
    chart.setLegendMaxRows(2);
    QCOMPARE(changes.count(), 1);
    QCOMPARE(chips.at(1)->y(), top);
    QVERIFY(chips.at(2)->isVisible());
    QVERIFY(chips.at(2)->y() > top);
    QCOMPARE(overflow->y(), chips.at(2)->y());
    QCOMPARE(overflow->text(), QStringLiteral("+7"));

    series.resize(4);
    model.setSeries(series);
    QVERIFY(!overflow->isVisible());
    QVERIFY(chips.at(3)->isVisible());
    QCOMPARE(chips.at(3)->y(), chips.at(2)->y());
    chart.setLegendMaxRows(0);
    QCOMPARE(chart.legendMaxRows(), 1);
    QCOMPARE(changes.count(), 2);
    QCOMPARE(overflow->text(), QStringLiteral("+3"));
    chart.setLegendMaxRows(-2);
    QCOMPARE(changes.count(), 2);
}

void ChartTests::legendElision()
{
    const QString longName(90, QLatin1Char('W'));
    FluentChartModel model;
    model.setSeries({{longName, {{0, 1}}}, {QStringLiteral("Short"), {{0, 2}}}});
    FluentLineChart chart;
    chart.resize(240, 250);
    chart.setModel(&model);
    chart.show();
    const auto chips = chart.findChildren<QCheckBox*>(QString(), Qt::FindDirectChildrenOnly);
    QVERIFY(chips.first()->isVisible());
    QCOMPARE(chips.first()->toolTip(), longName);

    auto* overflow = chart.findChild<QPushButton*>(QStringLiteral("fluent-chart-legend-overflow"));
    QVERIFY(overflow && overflow->isVisible());
    overflow->click();
    QPointer<FluentPopupSurface> popup =
        chart.findChild<FluentPopupSurface*>(QStringLiteral("fluent-chart-legend-popup"));
    QVERIFY(popup && popup->isVisible());
    QVERIFY(popup->findChild<QLineEdit*>()->isHidden());
    const auto rows = popup->findChildren<QCheckBox*>();
    QTRY_COMPARE(rows.first()->toolTip(), longName);
    QVERIFY(rows.last()->toolTip().isEmpty());

    const int inset = FluentTokens::space(FluentSpace::M);
    const int gap = FluentTokens::space(FluentSpace::Xs);
    chart.resize(chips.first()->sizeHint().width() + chips.last()->sizeHint().width() + 2 * inset + gap, 250);
    QVERIFY(chips.first()->toolTip().isEmpty());
    QVERIFY(!overflow->isVisible());
    QTRY_VERIFY(popup.isNull());
    QCOMPARE(chart.findChildren<QCheckBox*>().size(), 2);
}

void ChartTests::realtimeMetricsAndPause()
{
    FluentRealtimeChart chart;
    chart.resize(480, 250);
    chart.setSeriesNames({QStringLiteral("CPU")});
    chart.setMaximumPoints(32);
    chart.setWindowDuration(2000);
    chart.setRefreshRate(60);
    chart.show();
    QSignalSpy readings(&chart, &FluentRealtimeChart::metricsChanged);
    QTimer feed;
    qint64 timestamp = 1800000000000;
    connect(&feed, &QTimer::timeout, &chart, [&chart, &timestamp] {
        for (int i = 0; i < 4; ++i)
            chart.append(0, timestamp++, i);
    });
    feed.start(10);
    QTRY_VERIFY_WITH_TIMEOUT(readings.count() > 0, 2500);
    feed.stop();
    const auto metrics = chart.metrics();
    QVERIFY(metrics.framesPerSecond > 0);
    QVERIFY(metrics.pushesPerSecond > metrics.framesPerSecond);
    QVERIFY(metrics.averagePaintMs > 0);
    QVERIFY(metrics.averagePublishMs > 0);
    QVERIFY(!chart.model()->series().first().points.isEmpty());

    chart.setPaused(true);
    const auto frozen = chart.visibleRange();
    QVERIFY(chart.append(0, timestamp, 50));
    QVERIFY(!chart.append(0, timestamp - 1, 90));
    QTest::qWait(30);
    QVERIFY(chart.visibleRange() == frozen);
    chart.setPaused(false);
    QTRY_COMPARE(chart.visibleRange().maximum, static_cast<double>(timestamp));
    QCOMPARE(chart.visibleRange().maximum - chart.visibleRange().minimum, 2000.0);
    QCOMPARE(chart.model()->series().first().points.size(), 32);
    chart.setPauseOnHover(true);
    QEvent enter(QEvent::Enter);
    QApplication::sendEvent(&chart, &enter);
    QVERIFY(chart.isPaused());
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(&chart, &leave);
    QVERIFY(!chart.isPaused());
}

void ChartTests::realtimeWrappedWindow()
{
    constexpr qint64 epoch = 1800000000000;
    FluentRealtimeChart chart;
    chart.setMaximumPoints(8);
    chart.setWindowDuration(5);
    chart.setSeriesNames({QStringLiteral("East"), QStringLiteral("West")});
    for (int i = 0; i < 8; ++i)
        QVERIFY(chart.append(0, epoch + i, i));
    QVERIFY(chart.append(1, epoch, 10));
    chart.show();
    const auto* model = chart.model();
    const auto first = model->series().at(0).points;
    QCOMPARE(first.size(), 7);
    QCOMPARE(first.first(), QPointF(epoch + 1, 1)); // The point before the window for interpolation.
    QVERIFY(model->series().at(1).points.isEmpty());
    chart.setPaused(true);
    for (int i = 8; i < 19; ++i)
        QVERIFY(chart.append(0, epoch + i, i));
    chart.setMaximumPoints(3);
    chart.setMaximumPoints(10);
    for (int i = 19; i < 22; ++i)
        QVERIFY(chart.append(0, epoch + i, i));
    QVERIFY(!chart.append(0, epoch, -1));
    QCOMPARE(model->series().at(0).points, first);

    chart.setPaused(false);
    QTRY_COMPARE(chart.visibleRange().maximum, static_cast<double>(epoch + 21));
    QVector<QPointF> expected;
    for (int i = 16; i < 22; ++i)
        expected.append(QPointF(epoch + i, i));
    QCOMPARE(model->series().at(0).points, expected);
    chart.setWindowDuration(4);
    QTRY_COMPARE(chart.visibleRange().minimum, static_cast<double>(epoch + 17));
    QCOMPARE(model->series().at(0).points, expected);
    chart.setSeriesVisible(0, false);
    QVERIFY(!model->series().at(0).visible);
    QCOMPARE(model->series().at(0).points, expected);

    chart.setMaximumPoints(6);
    QVERIFY(chart.append(0, epoch + 22, -50));
    QTRY_COMPARE(chart.visibleRange().maximum, static_cast<double>(epoch + 22));
    expected.removeFirst();
    expected.append(QPointF(epoch + 22, -50));
    QCOMPARE(model->series().at(0).points, expected);
}

void ChartTests::sparklineVariants()
{
    FluentSparkline spark;
    spark.resize(spark.sizeHint());
    spark.setValues({4, 6, -1, 5, 8, 3});
    QVERIFY(!spark.accessibleDescription().isEmpty());
    const auto line = spark.grab().toImage();
    spark.setAppearance({FluentSparkline::Variant::Area, 0, true, true});
    const auto area = spark.grab().toImage();
    spark.setAppearance({FluentSparkline::Variant::Bar, 0, true, true});
    const auto bars = spark.grab().toImage();
    QVERIFY(nonBlank(line) && nonBlank(area) && nonBlank(bars));
    QVERIFY(line != area && area != bars);
}

void ChartTests::sparklineDelegate()
{
    FluentDataGrid table;
    QStandardItemModel model(1, 1);
    const auto index = model.index(0, 0);
    model.setData(index, QStringLiteral("Latest visits 22"), Qt::DisplayRole);
    model.setData(index, QVariantList{8, 14, 11, 19, 15, 22}, SparklineValuesRole);
    table.setModel(&model);
    auto* delegate = new FluentSparklineDelegate(
        FluentSparkline::Appearance{FluentSparkline::Variant::Bar, 2, true, false}, &table);
    table.setItemDelegateForColumn(0, delegate);
    table.resize(340, 140);
    table.show();
    QVERIFY(hasChartInk(table.viewport()->grab().toImage(), FluentTheme::instance().tokens().chartColor(2)));
    QCOMPARE(index.data(Qt::DisplayRole).toString(), QStringLiteral("Latest visits 22"));
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    if (app.arguments().contains(QStringLiteral("--measure")))
        return measurePerformance();
    ChartTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "ChartTests.moc"
