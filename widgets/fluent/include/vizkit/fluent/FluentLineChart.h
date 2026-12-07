#pragma once

#include <vizkit/fluent/FluentAxis.h>
#include <vizkit/fluent/FluentChartBase.h>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>

namespace vizkit { namespace fluent {

namespace detail { class ChartPoints; }

class FluentLineChart : public FluentChartBase
{
    Q_OBJECT

public:
    enum class Interpolation { Linear, Smooth, Step };
    Q_ENUM(Interpolation)

    explicit FluentLineChart(QWidget* parent = nullptr);
    FluentAxis xAxis() const { return xAxis_; }
    FluentAxis yAxis() const { return yAxis_; }
    void setXAxis(const FluentAxis& axis);
    void setYAxis(const FluentAxis& axis);
    void setInterpolation(Interpolation value);
    void setMarkersVisible(bool visible);
    FluentChartRange visibleRange() const { return xRange_; }
    FluentChartRange fullRange() const { return fullRange_; }
    QRectF plotRect() const { return plot_; }
    void resetView();

signals:
    void visibleRangeChanged(double minimum, double maximum);

protected:
    struct AreaBand {
        int index;
        QVector<QPointF> edge;
        QVector<QPointF> baseline; // Empty for a zero baseline.
    };

    virtual QVector<AreaBand> areaBands() const { return {}; }
    virtual double markerY(int seriesIndex, QPointF point) const;
    virtual detail::ChartPoints seriesPoints(int index) const;
    virtual void drawPolyline(QPainter& painter, const QPolygonF& points) const;
    bool hasPlotData() const override;
    void setAreaFill(bool gradient);
    virtual FluentChartRange dataXRange() const;
    void setNavigationEnabled(bool enabled);
    void paintChart(QPainter& painter) override;
    void chartDataChanged() override;
    bool needsPointUpdate(int firstSeries, int lastSeries) const override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    struct RenderedSeries {
        int index;
        QPainterPath path;
        QPolygonF polyline;
        QPainterPath fill;
        QVector<QPointF> markers;
    };
    void setView(FluentChartRange range, bool repaint = true);
    void invalidatePlot();
    void preparePlot(qreal dpr);
    void cachePlot(qreal dpr, const QVector<FluentAxisTick>& xTicks, const QVector<FluentAxisTick>& yTicks,
                   const QVector<AreaBand>& bands);
    void paintSeries(QPainter& painter, int columns, const QVector<AreaBand>& bands) const;
    QPolygonF plotPoints(const QVector<QPointF>& points, QVector<QPointF>* markers = nullptr) const;
    QPainterPath seriesPath(const QPolygonF& points) const;
    void paintHover(QPainter& painter) const;
    QPointF mapPoint(QPointF point) const;
    FluentChartRange autoYRange(const QVector<AreaBand>& bands) const;
    void zoomAt(double position, double factor);
    bool onPlot(QPointF point) const;
    void stopDrag();

    FluentAxis xAxis_;
    FluentAxis yAxis_;
    FluentChartRange fullRange_;
    FluentChartRange xRange_;
    FluentChartRange yRange_;
    FluentChartRange dragRange_;
    QRectF plot_;
    QRectF cachedRect_;
    QPixmap canvas_;
    QPointF hover_;
    qreal dragStart_ = 0;
    qreal cachedDpr_ = 0;
    Interpolation interpolation_ = Interpolation::Linear;
    bool tracking_ = false;
    bool dragging_ = false;
    bool markersVisible_ = false;
    bool navigationEnabled_ = true;
    bool fillArea_ = false;
    bool gradient_ = false;
    bool dirty_ = true;
};

}} // namespace vizkit::fluent
