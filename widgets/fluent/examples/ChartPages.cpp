#include "GalleryPages.h"

#include <vizkit/fluent/Fluent.h>
#include <QDateTime>
#include <QHBoxLayout>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <cmath>

namespace gallery {
namespace {

using namespace vizkit::fluent;
using Id = FluentIcons::Id;

constexpr qint64 sampleEpoch = 1780653600000;

FluentChartModel* sensorModel(FluentLineChart* chart)
{
    FluentChartSeries east{QStringLiteral("East studio"), {}, 0, true};
    FluentChartSeries west{QStringLiteral("West studio"), {}, 1, true};
    constexpr int sampleCount = 100000;
    east.points.reserve(sampleCount);
    west.points.reserve(sampleCount);
    for (int i = 0; i < sampleCount; ++i) {
        const double time = static_cast<double>(sampleEpoch) + 250.0 * i;
        const double hours = i / 14400.0;
        east.points.append(QPointF(time, 23 + 2.4 * std::sin(hours) + 0.06 * std::sin(i * 0.41)));
        west.points.append(QPointF(time, 20 + 1.7 * std::sin(hours + 0.6) + 0.05 * std::cos(i * 0.31)));
    }
    auto* model = new FluentChartModel(chart);
    model->setSeries({east, west});
    return model;
}

void lineCharts(QVBoxLayout* page)
{
    auto* samples = samplePanel(page, "Studio sensor readings",
        "Scroll to zoom. Drag to pan. Double-click or press Home to reset. Tab to a legend item and press Space to toggle it.");
    auto* trend = new FluentLineChart;
    trend->setTitle(QStringLiteral("Indoor temperature"));
    trend->setSubtitle(QStringLiteral("100,000 samples per sensor · UTC"));
    trend->setXAxis({FluentAxis::Scale::Time, {}, -1});
    trend->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("°C"), 1});
    trend->setModel(sensorModel(trend));
    trend->setMinimumHeight(286);
    samples->addWidget(trend);

    auto* statePanel = samplePanel(page, "Plot styles and states");
    auto* row = new QHBoxLayout;
    statePanel->addLayout(row);
    auto* step = new FluentLineChart;
    step->setTitle(QStringLiteral("Thermostat settings"));
    step->setInterpolation(FluentLineChart::Interpolation::Step);
    step->setMarkersVisible(true);
    step->setLegendPosition(FluentChartBase::LegendPosition::Top);
    auto* model = new FluentChartModel(step);
    model->setSeries({FluentChartSeries{QStringLiteral("Setpoint"), {{0, 19}, {3, 21}, {6, 23}, {8, 21}, {10, 20}}, 2, true}});
    step->setModel(model);
    row->addWidget(step, 1);
    auto* empty = new FluentLineChart;
    empty->setTitle(QStringLiteral("North studio"));
    empty->emptyState()->setDescription(QStringLiteral("Waiting for the first reading."));
    row->addWidget(empty, 1);
    auto* loading = new FluentLineChart;
    loading->setTitle(QStringLiteral("South studio"));
    loading->setSubtitle(QStringLiteral("Loading sensor history"));
    loading->setLoading(true);
    row->addWidget(loading, 1);
}

void realtimeCharts(QVBoxLayout* page)
{
    auto* samples = samplePanel(page, "Render workstation",
        "Choose an input rate or pause the view. Samples keep arriving while the view is paused.");
    auto* view = new FluentRealtimeChart;
    view->setTitle(QStringLiteral("Resource load"));
    view->setSubtitle(QStringLiteral("Trailing 30 seconds · UTC"));
    view->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("%"), 0});
    view->setSeriesNames({QStringLiteral("CPU"), QStringLiteral("Memory")});
    view->setMinimumHeight(300);

    auto* controls = new QHBoxLayout;
    auto* rateLabel = new FluentLabel(QStringLiteral("Sample rate"));
    auto* rate = new FluentComboBox;
    rate->setAccessibleName(QStringLiteral("Sample rate"));
    rate->setItems({QStringLiteral("1 Hz"), QStringLiteral("5 Hz"), QStringLiteral("10 Hz"),
                    QStringLiteral("30 Hz"), QStringLiteral("60 Hz")});
    rate->setCurrentIndex(3);
    auto* pause = new FluentToggleButton(QStringLiteral("Pause"));
    auto* hover = new FluentCheckBox(QStringLiteral("Pause on hover"));
    controls->addWidget(rateLabel);
    controls->addWidget(rate);
    controls->addWidget(pause);
    controls->addWidget(hover);
    controls->addStretch();
    samples->addLayout(controls);
    samples->addWidget(view);

    auto* metrics = new FluentLabel(QStringLiteral("Measuring frame rate…"));
    metrics->setTextStyle(FluentTextStyle::Caption1);
    const auto refreshMetrics = [view, metrics] {
        const auto measured = view->metrics();
        metrics->setText(QStringLiteral("%1 frames/s   ·   %2 points/s   ·   %3 ms average paint")
                         .arg(measured.framesPerSecond, 0, 'f', 1)
                         .arg(measured.pushesPerSecond, 0, 'f', 1)
                         .arg(measured.averagePaintMs, 0, 'f', 2));
    };
    samples->addWidget(metrics);
    QObject::connect(view, &FluentRealtimeChart::metricsChanged, metrics, refreshMetrics);
    QObject::connect(pause, &FluentToggleButton::toggled, view, [view, pause](bool paused) {
        view->setPaused(paused);
        pause->setText(paused ? QStringLiteral("Resume") : QStringLiteral("Pause"));
    });
    QObject::connect(hover, &FluentCheckBox::toggled, view, &FluentRealtimeChart::setPauseOnHover);

    const qint64 start = QDateTime::currentMSecsSinceEpoch();
    const auto feed = [view, start](qint64 time) {
        const double seconds = static_cast<double>(time - start) / 1000;
        view->append(0, time, 49 + 18 * std::sin(seconds * 1.3) + 8 * std::cos(seconds * 3.8));
        view->append(1, time, 65 + 8 * std::sin(seconds * 0.7) + 3 * std::cos(seconds * 1.6));
    };
    for (qint64 time = start - view->windowDuration(); time <= start; time += 150)
        feed(time);
    auto* timer = new QTimer(view);
    timer->setTimerType(Qt::PreciseTimer);
    QElapsedTimer elapsed;
    elapsed.start();
    QObject::connect(timer, &QTimer::timeout, view, [view, feed, start, elapsed] {
        if (view->isVisible())
            feed(start + elapsed.elapsed());
    });
    const auto setRate = [timer](int row) {
        constexpr int rates[] = {1, 5, 10, 30, 60};
        if (row >= 0 && row < static_cast<int>(sizeof(rates) / sizeof(rates[0])))
            timer->start(qRound(1000.0 / rates[row]));
    };
    QObject::connect(rate, &FluentComboBox::currentIndexChanged, timer, setRate);
    setRate(rate->currentIndex());
}

void areaCharts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Studio energy", "Compare usage by source, then stack the same readings to see total demand.");
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool stacked : {false, true}) {
        auto* view = new FluentAreaChart;
        view->setTitle(stacked ? QStringLiteral("Total usage by hour") : QStringLiteral("Usage by source"));
        view->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("kWh"), 0});
        view->setXAxis({FluentAxis::Scale::Numeric, QStringLiteral("h"), 0});
        view->setGradientEnabled(!stacked);
        view->setStacked(stacked);
        view->setMinimumHeight(324);
        auto* source = new QStandardItemModel(8, 3, view);
        source->setHorizontalHeaderLabels({QStringLiteral("Hour"), QStringLiteral("Lighting"), QStringLiteral("Cooling")});
        const int lighting[] = {5, 8, 14, 13, 11, 13, 12, 8};
        const int cooling[] = {4, 6, 8, 11, 15, 13, 10, 7};
        for (int i = 0; i < source->rowCount(); ++i) {
            source->setData(source->index(i, 0), 9 + i);
            source->setData(source->index(i, 1), lighting[i]);
            source->setData(source->index(i, 2), cooling[i]);
        }
        auto* chartModel = new FluentChartModelAdapter(view);
        chartModel->setSourceModel(source);
        view->setModel(chartModel);
        row->addWidget(view, 1);
    }
}

void barCharts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Regional bookings", "Grouped columns compare regions. Stacked bars show bookings and cancellations on either side of zero.");
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool horizontal : {false, true}) {
        auto* view = new FluentBarChart;
        view->setTitle(horizontal ? QStringLiteral("Weekly booking activity") : QStringLiteral("Weekly bookings"));
        view->setCategories({QStringLiteral("Week 1"), QStringLiteral("Week 2"), QStringLiteral("Week 3"), QStringLiteral("Week 4")});
        view->setMinimumHeight(324);
        view->setValueLabelsVisible(true);
        auto* model = new FluentChartModel(view);
        QVector<FluentChartSeries> results{
            {QStringLiteral("East"), {{0, 34}, {1, 28}, {2, 42}, {3, 38}}},
            {QStringLiteral("West"), {{0, 24}, {1, 31}, {2, 35}, {3, 46}}}};
        if (horizontal) {
            view->setStacked(true);
            view->setOrientation(FluentBarChart::Orientation::Horizontal);
            results.append(FluentChartSeries{QStringLiteral("Canceled"), {{0, -14}, {1, -8}, {2, -18}, {3, -10}}});
        }
        model->setSeries(std::move(results));
        view->setModel(model);
        row->addWidget(view, 1);
    }
}

void scatterCharts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Studio climate", "Each dot is a sensor reading. In the bubble view, larger circles mark more people in the studio.");
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool bubbles : {false, true}) {
        auto* view = new FluentScatterChart;
        view->setTitle(bubbles ? QStringLiteral("Readings by occupancy") : QStringLiteral("Temperature and humidity"));
        view->setXAxis({FluentAxis::Scale::Numeric, QStringLiteral("°C"), 0});
        view->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("% RH"), 0});
        view->setMinimumHeight(324);
        auto* model = new FluentChartModel(view);
        QVector<FluentChartSeries> sensors;
        for (int i = 0; i < 2; ++i) {
            FluentChartSeries sensor{i == 0 ? QStringLiteral("East studio") : QStringLiteral("West studio"), {}};
            for (int j = 0; j < 13; ++j) {
                const double temperature = 17 + i * 3 + j * 0.55 + 0.3 * std::cos(j * 3.1);
                const double humidity = 75 - j * 1.8 + i * 10 + 3.5 * std::sin(j * 2.1 + i);
                sensor.points.append(QPointF(temperature, humidity));
                if (bubbles)
                    sensor.pointSizes.append(8 + 4 * ((3 * j + i) % 6));
            }
            sensors.append(std::move(sensor));
        }
        model->setSeries(std::move(sensors));
        view->setModel(model);
        row->addWidget(view, 1);
    }
}

void pieCharts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Studio visits", "Hover a slice for its count. Toggle a legend item to see the share among the remaining studios.");
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool donut : {false, true}) {
        auto* view = new FluentPieChart;
        view->setTitle(donut ? QStringLiteral("Visits by studio") : QStringLiteral("Share of visits"));
        view->setMinimumHeight(324);
        view->setLabelsVisible(true);
        if (donut) {
            view->setInnerRadiusRatio(0.55);
            // A fixed period label stays meaningful when the legend filters slices.
            view->setCenterText(QStringLiteral("June"));
        }
        auto* model = new FluentChartModel(view);
        model->setSeries({{QStringLiteral("East"), {{0, 208}}}, {QStringLiteral("North"), {{0, 136}}},
                          {QStringLiteral("West"), {{0, 108}}}, {QStringLiteral("South"), {{0, 68}}}});
        view->setModel(model);
        row->addWidget(view, 1);
    }
}

void sparklines(QVBoxLayout* page)
{
    auto* samples = samplePanel(page, "Studio visits", "Compare recent activity in a compact card or table cell.");
    auto* row = new QHBoxLayout;
    samples->addLayout(row);
    const QVector<double> visits{8, 12, 11, 19, 14, 10, 16, 22, 20, 24, 15, 22};
    const char* names[] = {"Line", "Area", "Bar"};
    for (int i = 0; i < 3; ++i) {
        auto* card = new FluentCard;
        auto* content = new QWidget;
        auto* layout = new QVBoxLayout(content);
        const auto name = QString::fromLatin1(names[i]);
        layout->addWidget(new FluentLabel(name));
        auto* spark = new FluentSparkline;
        spark->setAccessibleName(QStringLiteral("Studio visits, %1 sparkline").arg(name));
        spark->setAppearance({static_cast<FluentSparkline::Variant>(i), i, true, i == 0});
        spark->setValues(visits);
        layout->addWidget(spark);
        card->setContentWidget(content);
        row->addWidget(card, 1);
    }

    auto* table = new FluentDataGrid;
    auto* model = new QStandardItemModel(table);
    model->setHorizontalHeaderLabels({QStringLiteral("Studio"), QStringLiteral("Recent trend"),
                                      QStringLiteral("Latest visits")});
    const auto appendRow = [model](const QString& studio, const QVariantList& values) {
        const auto latest = QString::number(values.last().toInt());
        auto* trend = new QStandardItem(QStringLiteral("Latest: %1").arg(latest));
        trend->setData(values, SparklineValuesRole);
        trend->setEditable(false);
        model->appendRow({new QStandardItem(studio), trend, new QStandardItem(latest)});
    };
    appendRow(QStringLiteral("East"), {8, 12, 11, 19, 14, 10, 16, 22, 20, 24, 15, 22});
    appendRow(QStringLiteral("North"), {34, 31, 20, 29, 16, 20, 18, 25, 21, 25, 27, 24});
    appendRow(QStringLiteral("West"), {6, 8, 12, 10, 16, 14, 23, 25, 23, 30, 32, 36});
    table->setModel(model);
    table->setColumnWidth(1, 176);
    table->setItemDelegateForColumn(1, new FluentSparklineDelegate(table));
    table->setMinimumHeight(168);
    samples->addWidget(table);
}

} // namespace

QVector<GalleryPage> chartPages()
{
    return {
        {"line-chart", "Charts", "Line / Trend", "Compare dense time series and explore a smaller range.",
            Id::Chart, lineCharts, "FluentLineChart timeseries zoom step crosshair"},
        {"realtime-chart", "Charts", "Realtime Trend", "Plot incoming samples and inspect real paint rates.",
            Id::Chart, realtimeCharts, "FluentRealtimeChart streaming telemetry fps ring buffer"},
        {"area-chart", "Charts", "Area", "Shade lines and stack series to show a total.",
            Id::Chart, areaCharts, "FluentAreaChart gradient stacked FluentChartModelAdapter"},
        {"bar-chart", "Charts", "Bar / Column", "Compare categories with grouped columns or stacked bars.",
            Id::Chart, barCharts, "FluentBarChart categorical horizontal grouped stacked"},
        {"scatter-chart", "Charts", "Scatter", "Compare pairs of values or encode a third measure with bubble size.",
            Id::Chart, scatterCharts, "FluentScatterChart XY bubble correlation"},
        {"pie-chart", "Charts", "Pie / Donut", "Show each category's share and explore individual slices.",
            Id::Chart, pieCharts, "FluentPieChart donut doughnut series shares"},
        {"sparkline", "Charts", "Sparkline", "Show a small trend in a card or DataGrid cell.",
            Id::Chart, sparklines, "FluentSparkline FluentSparklineDelegate microchart"}
    };
}

} // namespace gallery
