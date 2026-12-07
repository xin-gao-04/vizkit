#include <vizkit/fluent/FluentChartMath.h>

#include "ChartPoints.h"
#include <algorithm>
#include <cmath>
#include <QtMath>

namespace vizkit { namespace fluent {
namespace {

FluentChartRange boundedWindow(FluentChartRange full, double first, double width)
{
    first = qBound(0.0, first, qMax(0.0, 1 - width));
    const FluentChartRange range{FluentAxis::valueAt(full, first),
                                 FluentAxis::valueAt(full, qMin(1.0, first + width))};
    return range.minimum < range.maximum ? range : full;
}

} // namespace

int FluentChartMath::nearestX(const QVector<QPointF>& points, double x)
{
    return detail::ChartPoints(points).nearest(x);
}

QVector<QPointF> FluentChartMath::decimate(const QVector<QPointF>& points, FluentChartRange range, int columns)
{
    return detail::decimate(detail::ChartPoints(points), range, columns);
}

QVector<QPointF> detail::decimate(ChartPoints points, FluentChartRange range, int columns)
{
    if (points.isEmpty() || columns <= 0 || points.last().x() < range.minimum || points.first().x() > range.maximum)
        return {};
    const int lower = points.bound(range.minimum);
    const int upper = points.bound(range.maximum, true, lower);
    const int first = qMax(0, lower - 1);
    const int last = qMin(points.size(), upper + 1);
    QVector<QPointF> result;
    if ((last - first) / 4 <= columns) {
        result.reserve(last - first);
        for (int point = first; point != last; ++point)
            result.append(points.at(point));
        return result;
    }

    const auto column = [range, columns](double x) {
        const double position = qBound(0.0, FluentAxis::fraction(range, x), 1.0);
        return qMin(columns - 1, static_cast<int>(position * columns));
    };
    for (int start = first; start != last;) {
        auto low = start;
        auto high = start;
        const int key = column(points.at(start).x());
        auto end = start + 1;
        for (; end != last && column(points.at(end).x()) == key; ++end) {
            if (points.at(end).y() < points.at(low).y())
                low = end;
            if (points.at(end).y() > points.at(high).y())
                high = end;
        }
        const auto selected = {start, qMin(low, high), qMax(low, high), end - 1};
        auto previous = last;
        for (auto point : selected) {
            if (point != previous)
                result.append(points.at(point));
            previous = point;
        }
        start = end;
    }
    return result;
}

FluentChartRange FluentChartMath::zoom(FluentChartRange current, FluentChartRange full,
                                    double anchor, double factor, double minimumFraction)
{
    const double first = FluentAxis::fraction(full, current.minimum);
    const double width = FluentAxis::fraction(full, current.maximum) - first;
    const double target = qBound(qBound(0.0, minimumFraction, 1.0), width * factor, 1.0);
    return boundedWindow(full, first + (width - target) * qBound(0.0, anchor, 1.0), target);
}

FluentChartRange FluentChartMath::pan(FluentChartRange current, FluentChartRange full, double delta)
{
    const double first = FluentAxis::fraction(full, current.minimum);
    const double width = FluentAxis::fraction(full, current.maximum) - first;
    return boundedWindow(full, first + width * delta, width);
}

int FluentChartMath::hitBar(const QVector<QRectF>& bars, QPointF cursor)
{
    for (int i = bars.size() - 1; i >= 0; --i) {
        if (!bars.at(i).isEmpty() && bars.at(i).contains(cursor))
            return i;
    }
    return -1;
}

int FluentChartMath::hitScatter(const QVector<FluentChartMarker>& markers, QPointF cursor)
{
    int nearest = -1;
    qreal best = 0;
    for (int i = 0; i < markers.size(); ++i) {
        const auto& marker = markers.at(i);
        const auto delta = cursor - marker.center;
        const qreal distance = QPointF::dotProduct(delta, delta);
        if (marker.radius > 0 && distance <= marker.radius * marker.radius &&
            (nearest < 0 || distance <= best)) {
            nearest = i;
            best = distance;
        }
    }
    return nearest;
}

int FluentChartMath::hitPie(QPointF cursor, QPointF center, qreal outerRadius, qreal innerRadius,
                           const QVector<qreal>& sweeps)
{
    const auto delta = cursor - center;
    const qreal radius = std::hypot(delta.x(), delta.y());
    if (radius < innerRadius || radius > outerRadius || outerRadius <= 0)
        return -1;
    const qreal degrees = qRadiansToDegrees(std::atan2(delta.x(), -delta.y()));
    const qreal angle = radius == 0 ? 0 : (degrees < 0 ? degrees + 360 : degrees);
    qreal end = 0;
    for (int i = 0; i < sweeps.size(); ++i) {
        end += sweeps.at(i);
        if (angle < end)
            return i;
    }
    return -1;
}

}} // namespace vizkit::fluent
