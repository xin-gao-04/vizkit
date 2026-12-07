#include <vizkit/fluent/FluentChartModel.h>

#include <QPointer>
#include <algorithm>
#include <cmath>
#include <utility>

namespace vizkit { namespace fluent {
namespace {

void orderPoints(QVector<QPointF>& points, QVector<qreal>& sizes)
{
    const auto finite = [](QPointF point) { return std::isfinite(point.x()) && std::isfinite(point.y()); };
    const auto before = [](QPointF a, QPointF b) { return a.x() < b.x(); };
    if (!sizes.isEmpty()) {
        QVector<int> order;
        order.reserve(points.size());
        for (int i = 0; i < points.size(); ++i) {
            if (finite(points.at(i)))
                order.append(i);
        }
        std::stable_sort(order.begin(), order.end(), [&points, &before](int a, int b) {
            return before(points.at(a), points.at(b));
        });
        QVector<QPointF> sorted;
        QVector<qreal> sortedSizes;
        sorted.reserve(order.size());
        sortedSizes.reserve(order.size());
        for (int i : order) {
            sorted.append(points.at(i));
            sortedSizes.append(sizes.value(i));
        }
        points.swap(sorted);
        sizes.swap(sortedSizes);
        return;
    }
    if (!std::all_of(points.cbegin(), points.cend(), finite)) {
        points.erase(std::remove_if(points.begin(), points.end(), [&finite](QPointF point) {
            return !finite(point);
        }), points.end());
    }
    if (!std::is_sorted(points.cbegin(), points.cend(), before))
        std::stable_sort(points.begin(), points.end(), before);
}

} // namespace

void FluentChartModel::setSeries(QVector<FluentChartSeries> series)
{
    bool changed = series_.size() != series.size();
    for (int i = 0; i < series.size(); ++i) {
        auto& item = series[i];
        orderPoints(item.points, item.pointSizes);
        if (!changed) {
            const auto& old = series_.at(i);
            changed = old.name != item.name || old.colorIndex != item.colorIndex || old.visible != item.visible;
        }
    }
    series_ = std::move(series);
    notifyPointsChanged(-1, -1, changed);
}

void FluentChartModel::notifyPointsChanged(int firstSeries, int lastSeries, bool structureChanged)
{
    ++pointsRevision_;
    const QPointer<FluentChartModel> alive(this);
    if (structureChanged)
        emit seriesChanged();
    if (!alive)
        return;
    emit chartChanged(firstSeries, lastSeries, structureChanged);
    if (!alive)
        return;
    emit pointsChanged(firstSeries, lastSeries);
    if (alive)
        emit dataChanged();
}

void FluentChartModel::setPoints(int index, QVector<QPointF> points)
{
    setPoints(index, std::move(points), {});
}

void FluentChartModel::setPoints(int index, QVector<QPointF> points, QVector<qreal> pointSizes)
{
    if (index < 0 || index >= series_.size())
        return;
    orderPoints(points, pointSizes);
    series_[index].points = std::move(points);
    series_[index].pointSizes = std::move(pointSizes);
    notifyPointsChanged(index, index);
}

void FluentChartModel::setSeriesVisible(int index, bool visible)
{
    if (index < 0 || index >= series_.size() || series_.at(index).visible == visible)
        return;
    series_[index].visible = visible;
    const QPointer<FluentChartModel> alive(this);
    emit seriesChanged();
    if (alive)
        emit chartChanged(index, index, true);
}

}} // namespace vizkit::fluent
