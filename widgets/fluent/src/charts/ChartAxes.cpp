#include "ChartAxes.h"

#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>

namespace vizkit { namespace fluent { namespace chart {
namespace {

using C = FluentColor;
using S = FluentSpace;
using T = FluentTokens;
using Text = FluentTextStyle;

} // namespace

int captionHeight()
{
    return T::typography(Text::Caption1).lineHeight;
}

int labelWidth(const QVector<FluentAxisTick>& ticks)
{
    const QFontMetrics metrics(T::font(Text::Caption1));
    int width = 0;
    for (const auto& tick : ticks)
        width = qMax(width, metrics.horizontalAdvance(tick.label));
    return width;
}

QRectF plotBounds(QRectF bounds, int yLabelWidth)
{
    const auto left = qMin(qreal(yLabelWidth + T::space(S::Sn)), bounds.width() / 3);
    return bounds.adjusted(left, captionHeight() / 2.0, -T::space(S::S), -captionHeight() - T::space(S::Sn));
}

QPointF mapPoint(QRectF plot, FluentChartRange x, FluentChartRange y, QPointF point)
{
    return {plot.left() + plot.width() * FluentAxis::fraction(x, point.x()),
            plot.bottom() - plot.height() * FluentAxis::fraction(y, point.y())};
}

void paintAxes(QPainter& painter, QRectF bounds, QRectF plot, FluentChartRange x, FluentChartRange y,
               const QVector<FluentAxisTick>& xTicks, const QVector<FluentAxisTick>& yTicks,
               bool xGrid, bool yGrid)
{
    painter.save();
    painter.setFont(T::font(Text::Caption1));
    const auto metrics = painter.fontMetrics();
    const int row = captionHeight();
    const int gap = T::space(S::Xs);
    const auto& tokens = FluentTheme::instance().tokens();
    const QPen grid(tokens.color(C::ChartGridStroke), T::stroke(FluentStroke::Thin));
    const QColor ink = tokens.color(C::ChartAxisForeground);
    const qreal leftWidth = qMax(qreal(0), plot.left() - bounds.left() - gap);
    qreal occupied = plot.bottom() + row / 2.0;
    for (const auto& tick : yTicks) {
        const qreal py = mapPoint(plot, x, y, {x.minimum, tick.value}).y();
        if (yGrid) {
            painter.setPen(grid);
            painter.drawLine(QPointF(plot.left(), py), QPointF(plot.right(), py));
        }
        const QRectF label(bounds.left(), py - row / 2.0, leftWidth, row);
        if (label.bottom() > occupied)
            continue;
        occupied = label.top();
        painter.setPen(ink);
        painter.drawText(label, Qt::AlignRight | Qt::AlignVCenter,
                         FluentStyleHelper::elide(metrics, tick.label, leftWidth));
    }
    occupied = bounds.left();
    const qreal maxWidth = !xGrid && !xTicks.isEmpty() ? plot.width() / xTicks.size() - gap : bounds.width();
    for (const auto& tick : xTicks) {
        const qreal px = mapPoint(plot, x, y, {tick.value, y.minimum}).x();
        if (xGrid) {
            painter.setPen(grid);
            painter.drawLine(QPointF(px, plot.top()), QPointF(px, plot.bottom()));
        }
        const QString text = FluentStyleHelper::elide(metrics, tick.label, qMax(qreal(0), maxWidth));
        const qreal width = metrics.horizontalAdvance(text);
        const qreal left = qBound(bounds.left(), px - width / 2, bounds.right() - width);
        if (left < occupied)
            continue;
        occupied = left + width + gap;
        painter.setPen(ink);
        painter.drawText(QRectF(left, plot.bottom() + gap, width, row), Qt::AlignCenter, text);
    }
    painter.setPen(grid);
    painter.drawLine(plot.bottomLeft(), plot.bottomRight());
    painter.drawLine(plot.bottomLeft(), plot.topLeft());
    painter.restore();
}

}}} // namespace vizkit::fluent::chart
