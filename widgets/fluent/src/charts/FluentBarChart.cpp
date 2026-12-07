#include <vizkit/fluent/FluentBarChart.h>

#include "ChartAxes.h"
#include <vizkit/fluent/FluentChartMath.h>
#include <vizkit/fluent/FluentTheme.h>
#include <QPainter>
#include <QPainterPath>
#include <limits>

namespace vizkit { namespace fluent {
namespace {

using T = FluentTokens;
using S = FluentSpace;
using C = FluentColor;

struct Bar {
    int series;
    int category;
    int group;
    double value;
    double start;
    double end;
};

int categoryIndex(double x, int count)
{
    if (x < 0 || x >= count || x != static_cast<int>(x))
        return -1;
    return static_cast<int>(x);
}

QPainterPath barPath(QRectF rect, bool horizontal, bool positive)
{
    const qreal radius = qMin(qreal(T::radius(FluentRadius::Medium)), qMin(rect.width(), rect.height()) / 2);
    const qreal tl = (horizontal ? !positive : positive) ? radius : 0;
    const qreal tr = positive ? radius : 0;
    const qreal br = (horizontal ? positive : !positive) ? radius : 0;
    const qreal bl = !positive ? radius : 0;
    const auto l = rect.left(), t = rect.top(), r = rect.right(), b = rect.bottom();
    QPainterPath path;
    path.moveTo(l + tl, t);
    path.lineTo(r - tr, t);
    path.quadTo(r, t, r, t + tr);
    path.lineTo(r, b - br);
    path.quadTo(r, b, r - br, b);
    path.lineTo(l + bl, b);
    path.quadTo(l, b, l, b - bl);
    path.lineTo(l, t + tl);
    path.quadTo(l, t, l + tl, t);
    path.closeSubpath();
    return path;
}

} // namespace

FluentBarChart::FluentBarChart(QWidget* parent) : FluentChartBase(parent) {}

void FluentBarChart::setCategories(const QStringList& categories)
{
    categories_ = categories;
    syncContent();
}

void FluentBarChart::setOrientation(Orientation orientation)
{
    orientation_ = orientation;
    update();
}

void FluentBarChart::setStacked(bool stacked)
{
    stacked_ = stacked;
    update();
}

void FluentBarChart::setValueLabelsVisible(bool visible)
{
    valueLabels_ = visible;
    update();
}

void FluentBarChart::setValueAxis(const FluentAxis& axis)
{
    valueAxis_ = axis;
    valueAxis_.scale = FluentAxis::Scale::Numeric;
    update();
}

bool FluentBarChart::hasPlotData() const
{
    for (const auto& item : series()) {
        if (!item.visible)
            continue;
        for (const auto point : item.points) {
            if (categoryIndex(point.x(), categories_.size()) >= 0)
                return true;
        }
    }
    return false;
}

void FluentBarChart::paintChart(QPainter& painter)
{
    const int categories = categories_.size();
    QVector<double> positive(categories, 0);
    QVector<double> negative(categories, 0);
    FluentChartRange values{0, 0};
    QVector<Bar> bars;
    int groups = 0;
    const double limit = (std::numeric_limits<double>::max)();
    for (int i = 0; i < series().size(); ++i) {
        const auto& item = series().at(i);
        if (!item.visible || item.points.isEmpty())
            continue;
        for (int j = 0; j < item.points.size(); ++j) {
            const auto point = item.points.at(j);
            const int bin = categoryIndex(point.x(), categories);
            if (bin < 0 || point.y() == 0 || (j + 1 < item.points.size() && item.points.at(j + 1).x() == point.x()))
                continue;
            auto& total = point.y() < 0 ? negative[bin] : positive[bin];
            const double start = stacked_ ? total : 0;
            const double end = qBound(-limit, start + point.y(), limit);
            total = end;
            values = {qMin(values.minimum, end), qMax(values.maximum, end)};
            bars.append(Bar{i, bin, groups, point.y(), start, end});
        }
        ++groups;
    }
    constexpr double valuePadding = 0.08;
    const auto padded = FluentAxis::padded(values, valuePadding);
    values = {values.minimum == 0 ? 0 : padded.minimum, values.maximum == 0 ? 0 : padded.maximum};
    if (values.minimum == values.maximum)
        values.maximum = 1;

    const bool horizontal = orientation_ == Orientation::Horizontal;
    const auto bounds = chartRect();
    const auto yt = valueAxis_.ticks(values, FluentAxis::targetTickCount(bounds.height(), chart::captionHeight() + T::space(S::M)));
    const auto xt = valueAxis_.ticks(values, FluentAxis::targetTickCount(bounds.width(), chart::labelWidth(yt) + T::space(S::L)));
    QVector<FluentAxisTick> categoryTicks;
    for (int i = 0; i < categories; ++i)
        categoryTicks.append(FluentAxisTick{i + 0.5, categories_.at(horizontal ? categories - 1 - i : i)});
    const FluentChartRange categoryRange{0, static_cast<double>(categories)};
    const auto x = horizontal ? values : categoryRange;
    const auto y = horizontal ? categoryRange : values;
    const auto& xTicks = horizontal ? xt : categoryTicks;
    const auto& yTicks = horizontal ? categoryTicks : yt;
    const auto plot = chart::plotBounds(bounds, chart::labelWidth(yTicks));
    if (plot.isEmpty())
        return;
    chart::paintAxes(painter, bounds, plot, x, y, xTicks, yTicks, horizontal, !horizontal);

    const auto map = [plot, x, y, horizontal](double category, double value) {
        return chart::mapPoint(plot, x, y, horizontal ? QPointF(value, category) : QPointF(category, value));
    };
    QVector<QRectF> rectangles;
    rectangles.reserve(bars.size());
    const qreal track = (horizontal ? plot.height() : plot.width()) / categories;
    const qreal gutter = qMin(qreal(T::space(S::S)), track / 4);
    const int groupCount = stacked_ ? 1 : qMax(1, groups);
    const qreal slotSize = (track - 2 * gutter) / groupCount;
    const qreal slotGap = stacked_ ? 0 : qMin(qreal(T::space(S::Xxs)), slotSize / 4);
    for (const auto& bar : bars) {
        const double bin = horizontal ? categories - 1 - bar.category : bar.category;
        const int group = stacked_ ? 0 : (horizontal ? groupCount - bar.group - 1 : bar.group);
        const double start = bin + (gutter + group * slotSize + slotGap / 2) / track;
        const double end = start + (slotSize - slotGap) / track;
        rectangles.append(QRectF(map(start, bar.start), map(end, bar.end)).normalized());
    }

    const int hovered = hasPlotHover() ? FluentChartMath::hitBar(rectangles, hoverPosition()) : -1;
    painter.save();
    painter.setClipRect(plot);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto& palette = FluentTheme::instance().tokens();
    painter.setPen(QPen(palette.color(C::ChartGridStroke), T::stroke(FluentStroke::Thin)));
    painter.drawLine(map(0, 0), map(categories, 0));
    painter.setFont(T::font(FluentTextStyle::Caption1));
    for (int i = 0; i < bars.size(); ++i) {
        const auto& bar = bars.at(i);
        const QRectF rect = rectangles.at(i);
        if (rect.isEmpty())
            continue;
        const auto ink = seriesColor(bar.series);
        const auto& totals = bar.value > 0 ? positive : negative;
        const bool endCap = !stacked_ || bar.end == totals.at(bar.category);
        auto path = endCap ? barPath(rect, horizontal, bar.value > 0) : QPainterPath();
        if (!endCap)
            path.addRect(rect);
        painter.fillPath(path, ink);
        if (hovered == i)
            painter.strokePath(path, QPen(T::contrastingForeground(ink), T::stroke(FluentStroke::Thick)));
        if (valueLabels_) {
            const auto label = valueAxis_.format(bar.value);
            if (rect.height() >= chart::captionHeight() &&
                painter.fontMetrics().horizontalAdvance(label) + 2 * T::space(S::Xxs) <= rect.width()) {
                painter.setPen(T::contrastingForeground(ink));
                painter.drawText(rect, Qt::AlignCenter, label);
            }
        }
    }
    painter.restore();
    if (hovered >= 0 && toolTipsEnabled()) {
        const auto& bar = bars.at(hovered);
        paintToolTip(painter, bounds, hoverPosition(),
                     {categories_.at(bar.category), tr("%1: %2").arg(seriesLabel(bar.series), valueAxis_.format(bar.value))});
    }
}

}} // namespace vizkit::fluent
