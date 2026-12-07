#include <vizkit/fluent/FluentAreaChart.h>
#include <vizkit/fluent/FluentChartModelAdapter.h>
#include <vizkit/fluent/FluentDataGrid.h>
#include <vizkit/fluent/FluentRealtimeChart.h>
#include <vizkit/fluent/FluentScatterChart.h>
#include <vizkit/fluent/FluentTheme.h>
#include "../../../tests/BenchmarkSamples.h"
#include "../../../tools/OffscreenPlatform.h"
#include <QAbstractTableModel>
#include <QApplication>
#include <QEventLoop>
#include <QMouseEvent>
#include <QScrollBar>
#include <cmath>

using namespace vizkit::fluent;
using namespace vizkit::benchmarks;

namespace {

constexpr int points = 100000;
constexpr int width = 900;
constexpr int height = 320;

class BenchApplication final : public QApplication {
public:
    using QApplication::QApplication;
    FluentRealtimeChart* chart = nullptr;
    double nextTime = 0;
    double publishMs = -1;
    double paintMs = -1;
    QEventLoop* frame = nullptr;

    bool notify(QObject* receiver, QEvent* event) override
    {
        if (!frame)
            return QApplication::notify(receiver, event);
        if (event->type() == QEvent::Timer && publishMs < 0) {
            QElapsedTimer clock;
            clock.start();
            const bool handled = QApplication::notify(receiver, event);
            if (chart->visibleRange().maximum == nextTime)
                publishMs = clock.nsecsElapsed() / 1e6;
            return handled;
        }
        if (event->type() == QEvent::Paint && receiver == chart && publishMs >= 0) {
            QElapsedTimer clock;
            clock.start();
            const bool handled = QApplication::notify(receiver, event);
            paintMs = clock.nsecsElapsed() / 1e6;
            frame->quit();
            return handled;
        }
        return QApplication::notify(receiver, event);
    }
};

class NumericModel final : public QAbstractTableModel {
public:
    explicit NumericModel(int rows) : rows_(rows) {}
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : rows_; }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 6; }
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || role != Qt::DisplayRole)
            return {};
        if (index.column() == 0)
            return index.row();
        return (index.row() * index.column()) % 1009 +
               (index.row() == rows_ / 2 && index.column() == 3 ? offset_ : 0);
    }
    void editValue(int offset)
    {
        offset_ = offset;
        const auto changed = index(rows_ / 2, 3);
        emit dataChanged(changed, changed, {Qt::DisplayRole});
    }

private:
    int rows_;
    int offset_ = 0;
};

void show(QWidget& view)
{
    view.resize(width, height);
    view.show();
    QApplication::processEvents();
}

void move(QWidget& view, const QPointF& position)
{
    QMouseEvent event(QEvent::MouseMove, position, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&view, &event);
    QApplication::processEvents();
}

void scatter()
{
    FluentChartModel model;
    FluentChartSeries cloud{QStringLiteral("Desk readings"), {}};
    cloud.points.reserve(points);
    for (int i = 0; i < points; ++i)
        cloud.points.append(QPointF(i % 500, (i * 31 + i / 500 * 37) % 307));
    model.setSeries({cloud});
    FluentScatterChart chart;
    chart.setModel(&model);
    show(chart);
    const FluentAxis axis;
    measure("scatter_100k_rebuild_paint", [&](int) {
        chart.setYAxis(axis);
        QApplication::processEvents();
    }, 15);
    measure("scatter_100k_paint", [&](int) { chart.repaint(); }, 15);
    measure("scatter_100k_hover_hit_paint", [&](int i) {
        move(chart, QPointF(200 + i * 12, 105 + i % 4 * 18));
    }, 25);
}

bool adapter()
{
    NumericModel source(points);
    FluentChartModelAdapter adapter;
    adapter.setSourceModel(&source);
    measure("adapter_100k_6_single_cell", [&](int i) { source.editValue(i + 1); });
    const auto expected = source.index(points / 2, 3).data().toDouble();
    return adapter.series().at(2).points.at(points / 2).y() == expected;
}

void area()
{
    FluentChartModel model;
    QVector<FluentChartSeries> series;
    for (int s = 0; s < 3; ++s) {
        FluentChartSeries wave{QStringLiteral("Studio %1").arg(s + 1), {}};
        wave.points.reserve(points);
        for (int i = 0; i < points; ++i)
            wave.points.append(QPointF(i * 3 + s, 6 + 8 * std::sin(i * 0.0004 + s)));
        series.append(std::move(wave));
    }
    model.setSeries(std::move(series));
    FluentAreaChart chart;
    chart.setModel(&model);
    chart.setStacked(true);
    show(chart);
    const FluentAxis axis;
    measure("stacked_area_3x100k_rebuild_paint", [&](int) {
        chart.setYAxis(axis);
        QApplication::processEvents();
    });
    measure("stacked_area_3x100k_cached_paint", [&](int) { chart.repaint(); });
}

bool realtime(BenchApplication& app, int capacity, const QByteArray& name)
{
    constexpr qint64 epoch = 1800000000000;
    FluentRealtimeChart chart;
    chart.setSeriesNames({QStringLiteral("East"), QStringLiteral("West")});
    chart.setMaximumPoints(capacity);
    chart.setWindowDuration(capacity + 100);
    const auto append = [&](int i) {
        chart.append(0, epoch + i, 50 + 20 * std::sin(i * 0.016));
        chart.append(1, epoch + i, 50 + 20 * std::cos(i * 0.017));
    };
    for (int i = 0; i < capacity; ++i)
        append(i);
    show(chart);
    Samples total;
    Samples publish;
    Samples paint;
    QEventLoop loop;
    QTimer watchdog;
    watchdog.setSingleShot(true);
    QObject::connect(&watchdog, &QTimer::timeout, &loop, &QEventLoop::quit);
    app.chart = &chart;
    for (int i = -5; i < 60; ++i) {
        const int sample = capacity + i + 5;
        app.nextTime = static_cast<double>(epoch + sample);
        app.publishMs = app.paintMs = -1;
        app.frame = &loop;
        append(sample);
        watchdog.start(2000);
        loop.exec();
        watchdog.stop();
        app.frame = nullptr;
        if (app.paintMs < 0)
            return false;
        if (i >= 0) {
            total.add(app.publishMs + app.paintMs);
            publish.add(app.publishMs);
            paint.add(app.paintMs);
        }
    }
    total.report((name + "_publish_paint").constData());
    publish.report((name + "_publish_only").constData());
    paint.report((name + "_paint_only").constData());
    return true;
}

void grid()
{
    NumericModel source(5000);
    FluentDataGrid table;
    table.setModel(&source);
    table.setSelectionColumnVisible(true);
    show(table);
    auto* viewport = table.viewport();
    const int rowHeight = table.rowHeight(0);
    measure("datagrid_5000x6_hover_paint", [&](int i) {
        move(*viewport, QPointF(100, (1 + i % 5) * rowHeight + rowHeight / 2));
    });
    measure("datagrid_5000x6_scroll_paint", [&](int i) {
        table.verticalScrollBar()->setValue(i * 13);
        QApplication::processEvents();
    });
    measure("datagrid_5000x6_select_all", [&](int) {
        table.setAllRowsSelected(true);
        table.setAllRowsSelected(false);
    });
    QItemSelection fragmented;
    for (int row = 0; row < table.model()->rowCount(); row += 5)
        fragmented.select(table.model()->index(row, 0), table.model()->index(row, 5));
    table.selectionModel()->select(fragmented, QItemSelectionModel::ClearAndSelect);
    measure("datagrid_5000x6_fragmented_check_state", [&](int) {
        if (table.selectionCheckState() != Qt::PartiallyChecked)
            qFatal("Expected partial selection");
    });
}

} // namespace

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    BenchApplication app(argc, argv);
    FluentTheme::instance().setMode(FluentTheme::Mode::Light);
    FluentTheme::instance().setReduceMotion(true);
    const auto filter = app.arguments().value(1);
    const auto run = [&](const char* name) { return filter.isEmpty() || filter == QLatin1String(name); };
    std::printf("Fluent Qt %s, %dx%d logical pixels, DPR %.2f\n",
                qVersion(), width, height, app.devicePixelRatio());
    if (run("scatter"))
        scatter();
    if (run("adapter") && !adapter())
        return 1;
    if (run("area"))
        area();
    if (run("realtime") &&
        (!realtime(app, 4096, "realtime_4096x2") ||
         !realtime(app, 100000, "realtime_100k_x2")))
        return 1;
    if (run("grid"))
        grid();
    return 0;
}
