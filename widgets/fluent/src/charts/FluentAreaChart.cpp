#include <vizkit/fluent/FluentAreaChart.h>

#include <algorithm>

namespace vizkit { namespace fluent {
namespace {

double sampleAt(const QVector<QPointF>& points, double x)
{
    if (points.isEmpty() || x < points.first().x() || x > points.last().x())
        return 0;
    const auto right = std::upper_bound(points.cbegin(), points.cend(), x,
                                        [](double value, QPointF point) { return value < point.x(); });
    const QPointF left = *(right - 1);
    if (left.x() == x || right == points.cend())
        return left.y();
    return FluentAxis::valueAt({left.y(), right->y()}, FluentAxis::fraction({left.x(), right->x()}, x));
}

QVector<double> stackPositions(const QVector<FluentChartSeries>& series)
{
    QVector<double> positions;
    for (const auto& item : series) {
        if (!item.visible)
            continue;
        QPointF previous;
        bool first = true;
        for (int j = 0; j < item.points.size(); ++j) {
            const auto point = item.points.at(j);
            if (j + 1 < item.points.size() && item.points.at(j + 1).x() == point.x())
                continue;
            if (!first && previous.x() < point.x() && (previous.y() < 0) != (point.y() < 0) &&
                previous.y() != 0 && point.y() != 0) {
                const auto ascending = FluentAxis::fraction({qMin(previous.y(), point.y()), qMax(previous.y(), point.y())}, 0);
                const double fraction = previous.y() < point.y() ? ascending : 1 - ascending;
                positions.append(FluentAxis::valueAt({previous.x(), point.x()}, fraction));
            }
            positions.append(point.x());
            previous = point;
            first = false;
        }
    }
    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    return positions;
}

} // namespace

FluentAreaChart::FluentAreaChart(QWidget* parent) : FluentLineChart(parent)
{
    setAreaFill(false);
}

void FluentAreaChart::setStacked(bool stacked)
{
    if (stacked_ != stacked) {
        stacked_ = stacked;
        chartDataChanged();
        update();
    }
}

void FluentAreaChart::setGradientEnabled(bool enabled)
{
    setAreaFill(enabled);
}

QVector<FluentLineChart::AreaBand> FluentAreaChart::areaBands() const
{
    QVector<AreaBand> bands;
    if (!stacked_) {
        for (int i = 0; i < series().size(); ++i) {
            if (series().at(i).visible)
                bands.append(AreaBand{i, series().at(i).points, {}});
        }
        return bands;
    }

    const auto positions = stackPositions(series());
    QVector<double> positive(positions.size(), 0);
    QVector<double> negative(positions.size(), 0);
    for (int i = 0; i < series().size(); ++i) {
        const auto& item = series().at(i);
        if (!item.visible || item.points.isEmpty())
            continue;
        QVector<double> values;
        values.reserve(positions.size());
        for (const double x : positions)
            values.append(sampleAt(item.points, x));
        for (const bool above : {true, false}) {
            auto& totals = above ? positive : negative;
            const auto signedValue = [above](double value) { return above ? qMax(0.0, value) : qMin(0.0, value); };
            AreaBand band{i, {}, {}};
            const auto finish = [&bands, &band, i] {
                if (!band.edge.isEmpty()) {
                    bands.append(std::move(band));
                    band = AreaBand{i, {}, {}};
                }
            };
            for (int j = 0; j < values.size(); ++j) {
                const double value = signedValue(values.at(j));
                const bool hasNeighbor = (j > 0 && signedValue(values.at(j - 1)) != 0) ||
                                         (j + 1 < values.size() && signedValue(values.at(j + 1)) != 0);
                if (value == 0 && !hasNeighbor) {
                    finish();
                    continue;
                }
                const double x = positions.at(j);
                band.baseline.append(QPointF(x, totals.at(j)));
                totals[j] += value;
                band.edge.append(QPointF(x, totals.at(j)));
                if (value == 0 && (j + 1 == values.size() || signedValue(values.at(j + 1)) == 0))
                    finish();
            }
            finish();
        }
    }
    return bands;
}

double FluentAreaChart::markerY(int seriesIndex, QPointF point) const
{
    double y = point.y();
    if (stacked_) {
        for (int i = 0; i < seriesIndex; ++i) {
            const auto& item = series().at(i);
            if (item.visible) {
                const double value = sampleAt(item.points, point.x());
                y += point.y() < 0 ? qMin(0.0, value) : qMax(0.0, value);
            }
        }
    }
    return y;
}

}} // namespace vizkit::fluent
