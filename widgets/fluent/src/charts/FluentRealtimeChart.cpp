#include <vizkit/fluent/FluentRealtimeChart.h>

#include <cmath>

namespace vizkit { namespace fluent {
namespace {

constexpr int millisecondsPerSecond = 1000;
constexpr double nanosecondsPerMillisecond = 1000000;
constexpr int metricsIntervalMs = millisecondsPerSecond;

QVector<QPointF> windowPoints(const FluentRingBuffer<QPointF>& buffer, double start)
{
    int low = 0;
    int high = buffer.size();
    while (low < high) {
        const int middle = low + (high - low) / 2;
        if (buffer.at(middle).x() < start)
            low = middle + 1;
        else
            high = middle;
    }
    if (low == buffer.size())
        return {};
    // Keep the previous point to draw a line through the left edge.
    const int first = qMax(0, low - 1);
    QVector<QPointF> points;
    points.reserve(buffer.size() - first);
    int skip = first;
    for (const auto segment : {buffer.firstSegment(), buffer.secondSegment()}) {
        for (int i = skip; i < segment.size; ++i)
            points.append(segment.data[i]);
        skip = qMax(0, skip - segment.size);
    }
    return points;
}

} // namespace

FluentRealtimeChart::FluentRealtimeChart(QWidget* parent)
    : FluentLineChart(parent), stream_(new FluentChartModel(this))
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

void FluentRealtimeChart::setSeriesNames(const QStringList& names)
{
    frameTimer_.stop();
    buffers_.clear();
    QVector<FluentChartSeries> series;
    for (const auto& name : names) {
        series.append(FluentChartSeries{name, {}, -1, true});
        buffers_.append(FluentRingBuffer<QPointF>(maximumPoints_));
    }
    latest_ = 0;
    frameClock_.invalidate();
    displayedRange_ = {-static_cast<double>(windowMs_), 0};
    received_ = pending_ = false;
    stream_->setSeries(std::move(series));
}

bool FluentRealtimeChart::append(int seriesIndex, qint64 timeMs, double value)
{
    if (seriesIndex < 0 || seriesIndex >= buffers_.size() || !std::isfinite(value))
        return false;
    const double time = static_cast<double>(timeMs);
    auto& buffer = buffers_[seriesIndex];
    if (!buffer.isEmpty() && time < buffer.at(buffer.size() - 1).x())
        return false;
    buffer.push(QPointF(time, value));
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
    for (auto& buffer : buffers_)
        buffer.setCapacity(maximumPoints_);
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
    frameClock_.start();
    pending_ = false;
    displayedRange_ = {latest_ - static_cast<double>(windowMs_), latest_};
    const double start = displayedRange_.minimum;
    auto contents = stream_->series();
    for (int i = 0; i < contents.size(); ++i)
        contents[i].points = windowPoints(buffers_.at(i), start);
    stream_->setSeries(std::move(contents));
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
    frames_ = pushes_ = 0;
    paintNs_ = 0;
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
                frames_ == 0 ? 0 : static_cast<double>(paintNs_) / frames_ / nanosecondsPerMillisecond};
    frames_ = pushes_ = 0;
    paintNs_ = 0;
    emit metricsChanged();
}

}} // namespace vizkit::fluent
