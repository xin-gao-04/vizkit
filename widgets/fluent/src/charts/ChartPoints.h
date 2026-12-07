#pragma once

#include <vizkit/fluent/FluentAxis.h>
#include <QPointF>
#include <cmath>

namespace vizkit { namespace fluent { namespace detail {

// Read-only, ordered points. The optional second span is the wrapped part of a ring.
class ChartPoints
{
public:
    ChartPoints(const QPointF* first, int firstSize, const QPointF* second = nullptr, int secondSize = 0)
        : first_(first), second_(second), firstSize_(firstSize), secondSize_(secondSize) {}
    explicit ChartPoints(const QVector<QPointF>& points) : ChartPoints(points.constData(), points.size()) {}

    int size() const { return firstSize_ + secondSize_; }
    bool isEmpty() const { return size() == 0; }
    const QPointF& at(int i) const { return i < firstSize_ ? first_[i] : second_[i - firstSize_]; }
    const QPointF& first() const { return at(0); }
    const QPointF& last() const { return at(size() - 1); }

    int bound(double x, bool after = false, int low = 0) const
    {
        int high = size();
        while (low < high) {
            const int middle = low + (high - low) / 2;
            const double value = at(middle).x();
            if (value < x || (after && value == x))
                low = middle + 1;
            else
                high = middle;
        }
        return low;
    }

    int nearest(double x) const
    {
        if (isEmpty() || !std::isfinite(x))
            return -1;
        const int next = bound(x);
        if (next == 0)
            return 0;
        return next == size() || x - at(next - 1).x() <= at(next).x() - x ? next - 1 : next;
    }

    ChartPoints from(int start) const
    {
        if (start == size())
            return {nullptr, 0};
        if (start < firstSize_)
            return {first_ + start, firstSize_ - start, second_, secondSize_};
        return {second_ + (start - firstSize_), size() - start};
    }

private:
    const QPointF* first_;
    const QPointF* second_;
    int firstSize_;
    int secondSize_;
};

QVector<QPointF> decimate(ChartPoints points, FluentChartRange range, int columns);

}}} // namespace vizkit::fluent::detail
