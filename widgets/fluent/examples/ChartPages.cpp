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
    auto* samples = samplePanel(page, QStringLiteral("工作室传感器读数"),
        QStringLiteral("滚轮缩放，拖动平移。双击或按 Home 复位。按 Tab 选中图例，再按空格键切换对应曲线。"));
    auto* trend = new FluentLineChart;
    trend->setTitle(QStringLiteral("室内温度"));
    trend->setSubtitle(QStringLiteral("每个传感器 100,000 个采样点 · UTC"));
    trend->setXAxis({FluentAxis::Scale::Time, {}, -1});
    trend->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("°C"), 1});
    trend->setModel(sensorModel(trend));
    trend->setMinimumHeight(286);
    samples->addWidget(trend);

    auto* statePanel = samplePanel(page, QStringLiteral("绘图样式与状态"));
    auto* row = new QHBoxLayout;
    statePanel->addLayout(row);
    auto* step = new FluentLineChart;
    step->setTitle(QStringLiteral("温控设置"));
    step->setInterpolation(FluentLineChart::Interpolation::Step);
    step->setMarkersVisible(true);
    step->setLegendPosition(FluentChartBase::LegendPosition::Top);
    auto* model = new FluentChartModel(step);
    model->setSeries({FluentChartSeries{QStringLiteral("Setpoint"), {{0, 19}, {3, 21}, {6, 23}, {8, 21}, {10, 20}}, 2, true}});
    step->setModel(model);
    row->addWidget(step, 1);
    auto* empty = new FluentLineChart;
    empty->setTitle(QStringLiteral("North studio"));
    empty->emptyState()->setDescription(QStringLiteral("等待首个读数。"));
    row->addWidget(empty, 1);
    auto* loading = new FluentLineChart;
    loading->setTitle(QStringLiteral("South studio"));
    loading->setSubtitle(QStringLiteral("正在加载传感器历史数据"));
    loading->setLoading(true);
    row->addWidget(loading, 1);
}

void legendOverflowChart(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("多传感器趋势"),
        QStringLiteral("点击 Legend 中的 +N，或按 Tab 选中后按 Enter，查看全部 series。"
                       "可搜索名称并勾选要显示的曲线。名称截断时，悬停可在 tooltip 中查看全名。"));
    auto* chart = new FluentLineChart;
    chart->setObjectName(QStringLiteral("gallery-legend-overflow-chart"));
    chart->setTitle(QStringLiteral("园区各楼层温度"));
    chart->setLegendPosition(FluentChartBase::LegendPosition::Top);
    chart->setXAxis({FluentAxis::Scale::Numeric, QStringLiteral("h"), 0});
    chart->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("°C"), 1});
    chart->setMinimumHeight(320);
    auto* model = new FluentChartModel(chart);
    QVector<FluentChartSeries> sensors;
    for (int i = 0; i < 15; ++i) {
        const auto name = QStringLiteral("传感器 %1 · %2 楼%3层北侧走廊环境监测点")
                          .arg(i + 1, 2, 10, QLatin1Char('0')).arg(QChar('A' + i / 5)).arg(i % 5 + 1);
        FluentChartSeries sensor{name, {}, i, i < 5};
        for (int hour = 8; hour <= 18; ++hour)
            sensor.points.append(QPointF(hour, 21 + 0.45 * i + 1.7 * std::sin(hour * 0.45 + i * 0.3)));
        sensors.append(std::move(sensor));
    }
    model->setSeries(std::move(sensors));
    chart->setModel(model);
    panel->addWidget(chart);
}

void realtimeCharts(QVBoxLayout* page)
{
    auto* samples = samplePanel(page, QStringLiteral("渲染工作站"),
        QStringLiteral("选择采样频率，或暂停画面。暂停期间仍会接收采样数据。"));
    auto* view = new FluentRealtimeChart;
    view->setTitle(QStringLiteral("资源负载"));
    view->setSubtitle(QStringLiteral("最近 30 秒 · UTC"));
    view->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("%"), 0});
    view->setSeriesNames({QStringLiteral("CPU"), QStringLiteral("Memory")});
    view->setMinimumHeight(300);

    auto* controls = new QHBoxLayout;
    auto* rateLabel = new FluentLabel(QStringLiteral("采样频率"));
    auto* rate = new FluentComboBox;
    rate->setAccessibleName(QStringLiteral("采样频率"));
    rate->setItems({QStringLiteral("1 Hz"), QStringLiteral("5 Hz"), QStringLiteral("10 Hz"),
                    QStringLiteral("30 Hz"), QStringLiteral("60 Hz")});
    rate->setCurrentIndex(3);
    auto* pause = new FluentToggleButton(QStringLiteral("暂停"));
    auto* hover = new FluentCheckBox(QStringLiteral("悬停时暂停"));
    controls->addWidget(rateLabel);
    controls->addWidget(rate);
    controls->addWidget(pause);
    controls->addWidget(hover);
    controls->addStretch();
    samples->addLayout(controls);
    samples->addWidget(view);

    auto* metrics = new FluentLabel(QStringLiteral("正在测量帧率…"));
    metrics->setTextStyle(FluentTextStyle::Caption1);
    const auto refreshMetrics = [view, metrics] {
        const auto measured = view->metrics();
        metrics->setText(QStringLiteral("%1 fps · %2 点/秒 · 平均绘制耗时 %3 ms")
                         .arg(measured.framesPerSecond, 0, 'f', 1)
                         .arg(measured.pushesPerSecond, 0, 'f', 1)
                         .arg(measured.averagePaintMs, 0, 'f', 2));
    };
    samples->addWidget(metrics);
    QObject::connect(view, &FluentRealtimeChart::metricsChanged, metrics, refreshMetrics);
    QObject::connect(pause, &FluentToggleButton::toggled, view, [view, pause](bool paused) {
        view->setPaused(paused);
        pause->setText(paused ? QStringLiteral("继续") : QStringLiteral("暂停"));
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
    auto* panel = samplePanel(page, QStringLiteral("工作室能耗"), QStringLiteral("比较各项能耗，再通过堆叠查看总能耗。"));
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool stacked : {false, true}) {
        auto* view = new FluentAreaChart;
        view->setTitle(stacked ? QStringLiteral("每小时总能耗") : QStringLiteral("各项能耗"));
        view->setYAxis({FluentAxis::Scale::Numeric, QStringLiteral("kWh"), 0});
        view->setXAxis({FluentAxis::Scale::Numeric, QStringLiteral("h"), 0});
        view->setGradientEnabled(!stacked);
        view->setStacked(stacked);
        view->setMinimumHeight(324);
        auto* source = new QStandardItemModel(8, 3, view);
        source->setHorizontalHeaderLabels({QStringLiteral("小时"), QStringLiteral("Lighting"), QStringLiteral("Cooling")});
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
    auto* panel = samplePanel(page, QStringLiteral("各地区预约"), QStringLiteral("用分组柱状图比较各地区。堆叠条形图在零线两侧分别显示预约和取消数量。"));
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool horizontal : {false, true}) {
        auto* view = new FluentBarChart;
        view->setTitle(horizontal ? QStringLiteral("每周预约与取消") : QStringLiteral("每周预约量"));
        view->setCategories({QStringLiteral("第 1 周"), QStringLiteral("第 2 周"), QStringLiteral("第 3 周"), QStringLiteral("第 4 周")});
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
    auto* panel = samplePanel(page, QStringLiteral("工作室温湿度"), QStringLiteral("每个点代表一次传感器读数。气泡越大，表示工作室里的人越多。"));
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool bubbles : {false, true}) {
        auto* view = new FluentScatterChart;
        view->setTitle(bubbles ? QStringLiteral("温湿度与在场人数") : QStringLiteral("温度与湿度"));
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
    auto* panel = samplePanel(page, QStringLiteral("工作室到访量"), QStringLiteral("悬停在扇区上查看数量。切换图例项，查看剩余工作室各自的占比。"));
    auto* row = new QHBoxLayout;
    panel->addLayout(row);
    for (const bool donut : {false, true}) {
        auto* view = new FluentPieChart;
        view->setTitle(donut ? QStringLiteral("各工作室到访量") : QStringLiteral("到访量占比"));
        view->setMinimumHeight(324);
        view->setLabelsVisible(true);
        if (donut) {
            view->setInnerRadiusRatio(0.55);
            // A fixed period label stays meaningful when the legend filters slices.
            view->setCenterText(QStringLiteral("6 月"));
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
    auto* samples = samplePanel(page, QStringLiteral("工作室到访量"), QStringLiteral("在紧凑的卡片或表格单元格中比较近期变化。"));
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
        spark->setAccessibleName(QStringLiteral("工作室到访量，%1 Sparkline").arg(name));
        spark->setAppearance({static_cast<FluentSparkline::Variant>(i), i, true, i == 0});
        spark->setValues(visits);
        layout->addWidget(spark);
        card->setContentWidget(content);
        row->addWidget(card, 1);
    }

    auto* table = new FluentDataGrid;
    auto* model = new QStandardItemModel(table);
    model->setHorizontalHeaderLabels({QStringLiteral("工作室"), QStringLiteral("近期趋势"),
                                      QStringLiteral("最新到访量")});
    const auto appendRow = [model](const QString& studio, const QVariantList& values) {
        const auto latest = QString::number(values.last().toInt());
        auto* trend = new QStandardItem(QStringLiteral("最新值 %1").arg(latest));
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

void timelinePage(QVBoxLayout* page);

QVector<GalleryPage> chartPages()
{
    return {
        {"line-chart", "Charts", "Line / Trend", "比较密集的时间序列，并放大查看局部区间。",
            Id::Chart, lineCharts, "FluentLineChart timeseries zoom step crosshair"},
        {"legend-overflow", "Charts", "Legend Overflow", "搜索并切换 Legend 中的 series。",
            Id::Chart, legendOverflowChart, "FluentLineChart legend overflow search series"},
        {"realtime-chart", "Charts", "Realtime Trend", "绘制实时采样数据，查看实际绘制帧率。",
            Id::Chart, realtimeCharts, "FluentRealtimeChart streaming telemetry fps ring buffer"},
        {"area-chart", "Charts", "Area", "填充曲线下方区域，并通过堆叠查看各序列的总量。",
            Id::Chart, areaCharts, "FluentAreaChart gradient stacked FluentChartModelAdapter"},
        {"bar-chart", "Charts", "Bar / Column", "用分组柱状图或堆叠条形图比较各类别。",
            Id::Chart, barCharts, "FluentBarChart categorical horizontal grouped stacked"},
        {"scatter-chart", "Charts", "Scatter", "比较两项数值，也可用气泡大小表示第三项指标。",
            Id::Chart, scatterCharts, "FluentScatterChart XY bubble correlation"},
        {"pie-chart", "Charts", "Pie / Donut", "展示各类别的占比，并查看各个扇区的详情。",
            Id::Chart, pieCharts, "FluentPieChart donut doughnut series shares"},
        {"sparkline", "Charts", "Sparkline", "在卡片或 DataGrid 单元格中显示小型趋势图。",
            Id::Chart, sparklines, "FluentSparkline FluentSparklineDelegate microchart"},
        {"timeline", "Charts", "时间轴", "控制播放进度，在时间轴上查看事件并设置循环区间。",
            Id::Clock, timelinePage, "FluentTimeline playback scrub loop"}
    };
}

} // namespace gallery
