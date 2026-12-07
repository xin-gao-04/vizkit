#include <vizkit/fluent/FluentRealtimeChart.h>

#include "ChartPoints.h"
#include <QPainter>
#include <cmath>

namespace vizkit { namespace fluent {
namespace {

constexpr int millisecondsPerSecond = 1000;
constexpr double nanosecondsPerMillisecond = 1000000;
constexpr int metricsIntervalMs = millisecondsPerSecond;

detail::ChartPoints viewOf(const FluentRingBuffer<QPointF>& buffer)
{
    const auto first = buffer.firstSegment();
    const auto second = buffer.secondSegment();
    return {first.data, first.size, second.data, second.size};
}

} // namespace

class FluentRealtimeChart::StreamModel final : public FluentChartModel
{
    struct Channel {
        explicit Channel(int capacity = 0) : displayed(capacity), pending(capacity) {}
        FluentRingBuffer<QPointF> displayed;
        FluentRingBuffer<QPointF> pending;
        int retained = 0;
        int windowStart = 0;
    };

public:
    explicit StreamModel(QObject* parent) : FluentChartModel(parent)
    {
        connect(this, &FluentChartModel::seriesChanged, this, [this] { materializedDirty_ = true; });
    }

    void configure(const QStringList& names, int capacity)
    {
        channels_.clear();
        QVector<FluentChartSeries> series;
        for (const auto& name : names) {
            series.append({name, {}, -1, true});
            channels_.append(Channel(capacity));
        }
        materializedDirty_ = true;
        setSeries(std::move(series));
    }

    bool append(int index, QPointF point)
    {
        if (index < 0 || index >= channels_.size())
            return false;
        auto& channel = channels_[index];
        const auto& latest = channel.pending.isEmpty() ? channel.displayed : channel.pending;
        if (!latest.isEmpty() && point.x() < latest.at(latest.size() - 1).x())
            return false;

        // Retire old displayed samples logically, preserving the last painted
        // frame until publication. Pending input can wrap independently.
        if (channel.retained > 0 && channel.retained + channel.pending.size() == channel.pending.capacity())
            --channel.retained;
        channel.pending.push(point);
        return true;
    }

    void setCapacity(int capacity)
    {
        for (auto& channel : channels_) {
            channel.pending.setCapacity(capacity);
            channel.retained = qMin(channel.retained, capacity - channel.pending.size());
        }
    }

    void publish(int capacity, double start)
    {
        for (auto& channel : channels_) {
            auto& displayed = channel.displayed;
            displayed.setCapacity(capacity);
            displayed.discardOldest(displayed.size() - channel.retained);
            for (const auto segment : {channel.pending.firstSegment(), channel.pending.secondSegment()}) {
                for (int i = 0; i < segment.size; ++i)
                    displayed.push(segment.data[i]);
            }
            channel.retained = displayed.size();
            channel.pending.clear();
            const int firstInside = viewOf(displayed).bound(start);
            // Include the sample just before the window for interpolation,
            // unless the entire channel is older than the window.
            channel.windowStart = firstInside == displayed.size() ? firstInside : qMax(0, firstInside - 1);
        }
        materializedDirty_ = true;
        notifyPointsChanged(-1, -1);
    }

    const QVector<FluentChartSeries>& metadata() const { return storedSeries(); }

    detail::ChartPoints points(int index) const
    {
        const auto& channel = channels_.at(index);
        return viewOf(channel.displayed).from(channel.windowStart);
    }

protected:
    const QVector<FluentChartSeries>& publishedSeries() const override
    {
        if (materializedDirty_) {
            auto series = storedSeries();
            for (int i = 0; i < series.size(); ++i) {
                const auto samples = points(i);
                auto& values = series[i].points;
                values.reserve(samples.size());
                for (int j = 0; j < samples.size(); ++j)
                    values.append(samples.at(j));
            }
            materialized_ = std::move(series);
            materializedDirty_ = false;
        }
        return materialized_;
    }

private:
    QVector<Channel> channels_;
    mutable QVector<FluentChartSeries> materialized_;
    mutable bool materializedDirty_ = true;
};

FluentRealtimeChart::FluentRealtimeChart(QWidget* parent)
    : FluentLineChart(parent), stream_(new StreamModel(this))
{
    setNavigationEnabled(false);
    setXAxis({FluentAxis::Scale::Time, {}, -1});
    setModel(stream_);
    frameTimer_.setSingleShot(true);
    frameTimer_.setTimerType(Qt::PreciseTimer);
    connect(&frameTimer_, &QTimer::timeout, this, &FluentRealtimeChart::publishFrame);
    metricsTimer_.setInterval(metricsIntervalMs);
    connect(&metricsTimer_, &QTimer::timeout, this, &FluentRealtimeChart::sampleMetrics);
}

const FluentChartModel* FluentRealtimeChart::model() const { return stream_; }

const QVector<FluentChartSeries>& FluentRealtimeChart::series() const
{
    return FluentChartBase::model() == stream_ ? stream_->metadata() : FluentChartBase::series();
}

detail::ChartPoints FluentRealtimeChart::seriesPoints(int index) const
{
    return FluentChartBase::model() == stream_ ? stream_->points(index) : FluentLineChart::seriesPoints(index);
}

void FluentRealtimeChart::drawPolyline(QPainter& painter, const QPolygonF& points) const
{
    // Keep the rasterizer's stroke polygons local when the trace oscillates
    // several times within a screen column. Adjacent chunks share one segment.
    constexpr int chunkPoints = 16;
    if (points.size() <= chunkPoints) {
        FluentLineChart::drawPolyline(painter, points);
        return;
    }
    for (int start = 0; start + 1 < points.size(); start += chunkPoints - 2)
        painter.drawPolyline(points.constData() + start, qMin(chunkPoints, points.size() - start));
}

void FluentRealtimeChart::setSeriesVisible(int index, bool visible)
{
    stream_->setSeriesVisible(index, visible);
}

void FluentRealtimeChart::setSeriesNames(const QStringList& names)
{
    frameTimer_.stop();
    latest_ = 0;
    frameClock_.invalidate();
    displayedRange_ = {-static_cast<double>(windowMs_), 0};
    received_ = pending_ = false;
    stream_->configure(names, maximumPoints_);
}

bool FluentRealtimeChart::append(int seriesIndex, qint64 timeMs, double value)
{
    const double time = static_cast<double>(timeMs);
    if (!std::isfinite(value) || !stream_->append(seriesIndex, QPointF(time, value)))
        return false;
    latest_ = received_ ? qMax(latest_, time) : time;
    received_ = pending_ = true;
    ++pushes_;
    scheduleFrame();
    return true;
}

void FluentRealtimeChart::setWindowDuration(qint64 milliseconds)
{
    windowMs_ = qMax(qint64(1), milliseconds);
    pending_ = true;
    scheduleFrame();
}

void FluentRealtimeChart::setMaximumPoints(int perSeries)
{
    maximumPoints_ = qMax(1, perSeries);
    stream_->setCapacity(maximumPoints_);
    pending_ = true;
    scheduleFrame();
}

void FluentRealtimeChart::setRefreshRate(int framesPerSecond)
{
    refreshRate_ = qBound(1, framesPerSecond, 60);
    frameTimer_.stop();
    scheduleFrame();
}

void FluentRealtimeChart::setPauseOnHover(bool enabled)
{
    const bool wasPaused = isPaused();
    pauseOnHover_ = enabled;
    syncPause(wasPaused);
}

void FluentRealtimeChart::setPaused(bool paused)
{
    const bool wasPaused = isPaused();
    manualPause_ = paused;
    syncPause(wasPaused);
}

void FluentRealtimeChart::syncPause(bool wasPaused)
{
    const bool paused = isPaused();
    if (paused == wasPaused)
        return;
    if (paused)
        frameTimer_.stop();
    else
        scheduleFrame();
    emit pausedChanged(paused);
}

void FluentRealtimeChart::scheduleFrame()
{
    if (pending_ && isVisible() && !isPaused() && !frameTimer_.isActive()) {
        const int interval = qRound(qreal(millisecondsPerSecond) / refreshRate_);
        const auto wait = frameClock_.isValid() ? qMax(qint64(0), interval - frameClock_.elapsed()) : 0;
        frameTimer_.start(static_cast<int>(wait));
    }
}

FluentChartRange FluentRealtimeChart::dataXRange() const
{
    return displayedRange_;
}

void FluentRealtimeChart::publishFrame()
{
    QElapsedTimer work;
    work.start();
    frameClock_.start();
    pending_ = false;
    displayedRange_ = {latest_ - static_cast<double>(windowMs_), latest_};
    stream_->publish(maximumPoints_, displayedRange_.minimum);
    publishNs_ += work.nsecsElapsed();
    ++publications_;
}

void FluentRealtimeChart::enterEvent(QEvent* event)
{
    const bool wasPaused = isPaused();
    hovering_ = true;
    syncPause(wasPaused);
    FluentLineChart::enterEvent(event);
}

void FluentRealtimeChart::leaveEvent(QEvent* event)
{
    const bool wasPaused = isPaused();
    hovering_ = false;
    syncPause(wasPaused);
    FluentLineChart::leaveEvent(event);
}

void FluentRealtimeChart::showEvent(QShowEvent* event)
{
    FluentLineChart::showEvent(event);
    frames_ = pushes_ = publications_ = 0;
    paintNs_ = publishNs_ = 0;
    metrics_ = {};
    metricsClock_.start();
    metricsTimer_.start();
    if (pending_ && !isPaused())
        publishFrame();
}

void FluentRealtimeChart::hideEvent(QHideEvent* event)
{
    frameTimer_.stop();
    metricsTimer_.stop();
    const bool wasPaused = isPaused();
    hovering_ = false;
    syncPause(wasPaused);
    FluentLineChart::hideEvent(event);
}

void FluentRealtimeChart::paintEvent(QPaintEvent* event)
{
    QElapsedTimer timer;
    timer.start();
    FluentLineChart::paintEvent(event);
    paintNs_ += timer.nsecsElapsed();
    ++frames_;
}

void FluentRealtimeChart::sampleMetrics()
{
    const double seconds = static_cast<double>(metricsClock_.nsecsElapsed()) /
                           (nanosecondsPerMillisecond * millisecondsPerSecond);
    metricsClock_.restart();
    if (seconds <= 0)
        return;
    metrics_ = {frames_ / seconds, pushes_ / seconds,
                frames_ == 0 ? 0 : static_cast<double>(paintNs_) / frames_ / nanosecondsPerMillisecond,
                publications_ == 0 ? 0 : static_cast<double>(publishNs_) / publications_ / nanosecondsPerMillisecond};
    frames_ = pushes_ = publications_ = 0;
    paintNs_ = publishNs_ = 0;
    emit metricsChanged();
}

}} // namespace vizkit::fluent
