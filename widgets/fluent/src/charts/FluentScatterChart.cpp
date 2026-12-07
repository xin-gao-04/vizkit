#include <vizkit/fluent/FluentScatterChart.h>

#include "ChartAxes.h"
#include <vizkit/fluent/FluentChartMath.h>
#include <vizkit/fluent/FluentTheme.h>
#include <QPainter>
#include <cmath>

namespace vizkit { namespace fluent {
namespace {

using T = FluentTokens;
using S = FluentSpace;
using C = FluentColor;

qreal boundedDiameter(qreal diameter)
{
    return qBound(qreal(T::space(S::Xxs)), diameter, qreal(T::space(S::Xxxl)));
}

} // namespace

FluentScatterChart::FluentScatterChart(QWidget* parent)
    : FluentChartBase(parent), markerSize_(T::space(S::Sn)) {}

void FluentScatterChart::setXAxis(const FluentAxis& axis)
{
    xAxis_ = axis;
    update();
}

void FluentScatterChart::setYAxis(const FluentAxis& axis)
{
    yAxis_ = axis;
    update();
}

void FluentScatterChart::setMarkerSize(qreal diameter)
{
    if (std::isfinite(diameter)) {
        markerSize_ = boundedDiameter(diameter);
        update();
    }
}

void FluentScatterChart::paintChart(QPainter& painter)
{
    constexpr double rangePadding = 0.10;
    FluentChartRange x;
    FluentChartRange y;
    bool first = true;
    int count = 0;
    for (const auto& item : series()) {
        if (!item.visible)
            continue;
        count += item.points.size();
        for (const auto point : item.points) {
            x = first ? FluentChartRange{point.x(), point.x()}
                      : FluentChartRange{qMin(x.minimum, point.x()), qMax(x.maximum, point.x())};
            y = first ? FluentChartRange{point.y(), point.y()}
                      : FluentChartRange{qMin(y.minimum, point.y()), qMax(y.maximum, point.y())};
            first = false;
        }
    }
    if (xAxis_.scale == FluentAxis::Scale::Time && x.minimum == x.maximum) {
        constexpr double halfSecondMs = 500;
        x = {x.minimum - halfSecondMs, x.maximum + halfSecondMs};
    }
    x = FluentAxis::padded(x, rangePadding);
    y = FluentAxis::padded(y, rangePadding);
    const auto bounds = chartRect();
    const auto yt = yAxis_.ticks(y, FluentAxis::targetTickCount(bounds.height(), chart::captionHeight() + T::space(S::M)));
    const auto plot = chart::plotBounds(bounds, chart::labelWidth(yt));
    if (plot.isEmpty())
        return;
    const int xLabel = chart::labelWidth(xAxis_.ticks(x, 6));
    const auto xt = xAxis_.ticks(x, FluentAxis::targetTickCount(plot.width(), xLabel + T::space(S::L)));
    chart::paintAxes(painter, bounds, plot, x, y, xt, yt);

    QVector<FluentChartMarker> markers;
    QVector<QPair<int, int>> samples;
    const bool track = hasPlotHover() && plot.contains(hoverPosition());
    if (track) {
        markers.reserve(count);
        samples.reserve(count);
    }
    painter.save();
    painter.setClipRect(plot);
    painter.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < series().size(); ++i) {
        const auto& item = series().at(i);
        if (!item.visible)
            continue;
        const QColor ink = seriesColor(i);
        QColor fill = ink;
        fill.setAlphaF(T::chartFillOpacity());
        for (int j = 0; j < item.points.size(); ++j) {
            const auto center = chart::mapPoint(plot, x, y, item.points.at(j));
            const qreal bubble = item.pointSizes.value(j);
            const bool sized = std::isfinite(bubble) && bubble > 0;
            const qreal radius = (sized ? boundedDiameter(bubble) : markerSize_) / 2;
            painter.setBrush(sized ? fill : ink);
            painter.setPen(sized ? QPen(ink, T::stroke(FluentStroke::Thin)) : QPen(Qt::NoPen));
            painter.drawEllipse(center, radius, radius);
            if (track) {
                markers.append(FluentChartMarker{center, qMax(radius, qreal(T::radius(FluentRadius::Medium)))});
                samples.append(qMakePair(i, j));
            }
        }
    }

    const int closest = FluentChartMath::hitScatter(markers, hoverPosition());
    if (closest >= 0) {
        const auto marker = markers.at(closest);
        const int index = samples.at(closest).first;
        const auto& item = series().at(index);
        const auto point = item.points.at(samples.at(closest).second);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(seriesColor(index), T::stroke(FluentStroke::Thick)));
        const qreal radius = marker.radius + T::space(S::Xxs);
        painter.drawEllipse(marker.center, radius, radius);
        painter.restore();
        if (toolTipsEnabled()) {
            paintToolTip(painter, bounds, hoverPosition(),
                         {seriesLabel(index), tr("X  %1").arg(xAxis_.format(point.x())),
                          tr("Y  %1").arg(yAxis_.format(point.y()))});
        }
        return;
    }
    painter.restore();
}

}} // namespace vizkit::fluent
