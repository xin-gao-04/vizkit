#include <vizkit/fluent/FluentAreaChart.h>

#include <algorithm>
#include <limits>
#include <vector>

namespace vizkit { namespace fluent {
namespace {

double interpolate(const QVector<QPointF>& points, double x, int right)
{
    if (right == 0 || x > points.last().x())
        return 0;
    const auto left = points.at(right - 1);
    if (left.x() == x || right == points.size())
        return left.y();
    const auto next = points.at(right);
    return FluentAxis::valueAt({left.y(), next.y()}, FluentAxis::fraction({left.x(), next.x()}, x));
}

double sampleAt(const QVector<QPointF>& points, double x)
{
    const auto right = std::upper_bound(points.cbegin(), points.cend(), x,
                                        [](double value, QPointF point) { return value < point.x(); });
    return interpolate(points, x, static_cast<int>(right - points.cbegin()));
}

constexpr double endOfSeries = std::numeric_limits<double>::infinity();

class StackPositions
{
public:
    explicit StackPositions(const QVector<QPointF>& points) : points_(&points) { advance(); }

    double next() const
    {
        return end_ == 0 ? endOfSeries : qMin(crossing_, points_->at(end_ - 1).x());
    }

    void consume(double x)
    {
        while (next() == x) {
            if (crossing_ == x)
                crossing_ = endOfSeries;
            else
                advance();
        }
    }

private:
    void advance()
    {
        if (end_ == points_->size()) {
            end_ = 0;
            return;
        }
        const int start = end_;
        const double x = points_->at(start).x();
        while (++end_ < points_->size() && points_->at(end_).x() == x) {}
        if (start == 0)
            return;

        // The last duplicate at each X is used to generate zero crossings.
        const auto previous = points_->at(start - 1);
        const auto point = points_->at(end_ - 1);
        if ((previous.y() < 0) != (point.y() < 0) && previous.y() != 0 && point.y() != 0) {
            const auto ascending = FluentAxis::fraction({qMin(previous.y(), point.y()), qMax(previous.y(), point.y())}, 0);
            const double fraction = previous.y() < point.y() ? ascending : 1 - ascending;
            crossing_ = FluentAxis::valueAt({previous.x(), point.x()}, fraction);
        }
    }

    const QVector<QPointF>* points_;
    int end_ = 0;
    double crossing_ = endOfSeries;
};

QVector<double> stackPositions(const QVector<FluentChartSeries>& series)
{
    std::vector<StackPositions> sources;
    for (const auto& item : series) {
        if (item.visible && !item.points.isEmpty())
            sources.emplace_back(item.points);
    }
    QVector<double> positions;
    for (;;) {
        double next = endOfSeries;
        for (const auto& source : qAsConst(sources))
            next = qMin(next, source.next());
        if (next == endOfSeries)
            return positions;
        positions.append(next);
        for (auto& source : sources)
            source.consume(next);
    }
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
        int right = 0;
        for (const double x : positions) {
            while (right < item.points.size() && item.points.at(right).x() <= x)
                ++right;
            values.append(interpolate(item.points, x, right));
        }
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
