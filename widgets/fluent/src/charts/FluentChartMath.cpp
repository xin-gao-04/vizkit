#include <vizkit/fluent/FluentChartMath.h>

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
    if (points.isEmpty() || !std::isfinite(x))
        return -1;
    const auto first = points.cbegin();
    const auto last = points.cend();
    const auto next = std::lower_bound(first, last, x, [](QPointF point, double value) { return point.x() < value; });
    if (next == first)
        return 0;
    if (next == last || x - (next - 1)->x() <= next->x() - x)
        return static_cast<int>(next - first) - 1;
    return static_cast<int>(next - first);
}

QVector<QPointF> FluentChartMath::decimate(const QVector<QPointF>& points, FluentChartRange range, int columns)
{
    if (points.isEmpty() || columns <= 0 || points.last().x() < range.minimum || points.first().x() > range.maximum)
        return {};
    const auto lower = std::lower_bound(points.cbegin(), points.cend(), range.minimum,
                                       [](QPointF point, double x) { return point.x() < x; });
    const auto upper = std::upper_bound(lower, points.cend(), range.maximum,
                                       [](double x, QPointF point) { return x < point.x(); });
    const auto first = lower == points.cbegin() ? lower : lower - 1;
    const auto last = upper == points.cend() ? upper : upper + 1;
    QVector<QPointF> result;
    if ((last - first) / 4 <= columns) {
        result.reserve(static_cast<int>(last - first));
        for (auto point = first; point != last; ++point)
            result.append(*point);
        return result;
    }

    const auto column = [range, columns](double x) {
        const double position = qBound(0.0, FluentAxis::fraction(range, x), 1.0);
        return qMin(columns - 1, static_cast<int>(position * columns));
    };
    for (auto start = first; start != last;) {
        auto low = start;
        auto high = start;
        const int key = column(start->x());
        auto end = start + 1;
        for (; end != last && column(end->x()) == key; ++end) {
            if (end->y() < low->y())
                low = end;
            if (end->y() > high->y())
                high = end;
        }
        const auto selected = {start, qMin(low, high), qMax(low, high), end - 1};
        auto previous = last;
        for (auto point : selected) {
            if (point != previous)
                result.append(*point);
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
