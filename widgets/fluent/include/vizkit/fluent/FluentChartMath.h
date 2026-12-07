#pragma once

#include <vizkit/fluent/FluentAxis.h>
#include <QPointF>
#include <QRectF>

namespace vizkit { namespace fluent {

struct FluentChartMarker
{
    QPointF center;
    qreal radius;
};

class FluentChartMath
{
public:
    // Point vectors are finite and sorted by ascending X. Ties pick the earlier X.
    static int nearestX(const QVector<QPointF>& points, double x);
    // Indices immediately around the window are included to preserve clipped lines.
    static QVector<QPointF> decimate(const QVector<QPointF>& points, FluentChartRange xRange,
                                     int pixelColumns);
    static FluentChartRange zoom(FluentChartRange current, FluentChartRange full,
                                 double anchorFraction, double factor, double minimumFraction);
    // Positive delta moves the window to the right, in units of its own width.
    static FluentChartRange pan(FluentChartRange current, FluentChartRange full, double delta);
    static int hitBar(const QVector<QRectF>& bars, QPointF cursor);
    static int hitScatter(const QVector<FluentChartMarker>& markers, QPointF cursor);
    // Sweep angles are clockwise in degrees, starting at twelve o'clock.
    static int hitPie(QPointF cursor, QPointF center, qreal outerRadius, qreal innerRadius,
                      const QVector<qreal>& sweeps);
};

}} // namespace vizkit::fluent
