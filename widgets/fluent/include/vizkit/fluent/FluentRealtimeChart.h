#pragma once

#include <vizkit/fluent/FluentLineChart.h>
#include <vizkit/fluent/FluentRingBuffer.h>
#include <QElapsedTimer>
#include <QStringList>
#include <QTimer>

namespace vizkit { namespace fluent {

class FluentRealtimeChart : public FluentLineChart
{
    Q_OBJECT

public:
    struct Metrics {
        double framesPerSecond = 0;
        double pushesPerSecond = 0;
        double averagePaintMs = 0;
        double averagePublishMs = 0;
    };

    explicit FluentRealtimeChart(QWidget* parent = nullptr);
    const FluentChartModel* model() const;
    // Assigning names configures the series and clears previous samples.
    void setSeriesNames(const QStringList& names);
    // Call on the GUI thread. Each series accepts nondecreasing epoch milliseconds.
    bool append(int seriesIndex, qint64 timeMs, double value);
    void setWindowDuration(qint64 milliseconds);
    void setMaximumPoints(int perSeries);
    void setRefreshRate(int framesPerSecond);
    void setPauseOnHover(bool enabled);
    void setPaused(bool paused);
    void setSeriesVisible(int index, bool visible);
    qint64 windowDuration() const { return windowMs_; }
    int maximumPoints() const { return maximumPoints_; }
    int refreshRate() const { return refreshRate_; }
    bool pauseOnHover() const { return pauseOnHover_; }
    bool isPaused() const { return manualPause_ || (pauseOnHover_ && hovering_); }
    Metrics metrics() const { return metrics_; }

signals:
    void pausedChanged(bool paused);
    void metricsChanged();

protected:
    const QVector<FluentChartSeries>& series() const override;
    FluentChartRange dataXRange() const override;
    detail::ChartPoints seriesPoints(int index) const override;
    void drawPolyline(QPainter& painter, const QPolygonF& points) const override;
    void enterEvent(QEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    class StreamModel;
    using FluentChartBase::setModel;
    void scheduleFrame();
    void publishFrame();
    void syncPause(bool wasPaused);
    void sampleMetrics();

    StreamModel* stream_;
    QTimer frameTimer_;
    QTimer metricsTimer_;
    QElapsedTimer frameClock_;
    QElapsedTimer metricsClock_;
    Metrics metrics_;
    double latest_ = 0;
    FluentChartRange displayedRange_{-30000, 0};
    qint64 windowMs_ = 30000;
    qint64 paintNs_ = 0;
    qint64 publishNs_ = 0;
    int maximumPoints_ = 4096;
    int refreshRate_ = 60;
    int frames_ = 0;
    int pushes_ = 0;
    int publications_ = 0;
    bool received_ = false;
    bool pending_ = false;
    bool manualPause_ = false;
    bool pauseOnHover_ = false;
    bool hovering_ = false;
};

}} // namespace vizkit::fluent
