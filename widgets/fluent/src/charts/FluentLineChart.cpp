#include <vizkit/fluent/FluentLineChart.h>

#include "ChartAxes.h"
#include "ChartPoints.h"

#include <vizkit/fluent/FluentChartMath.h>
#include <vizkit/fluent/FluentTheme.h>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStringList>
#include <QtMath>
#include <algorithm>
#include <array>
#include <cmath>

namespace vizkit { namespace fluent {
namespace {

using C = FluentColor;
using T = FluentTokens;
using S = FluentSpace;

constexpr double yPadding = 0.08;
constexpr double minimumZoomFraction = 0.0001;
constexpr double zoomStep = 1.25;
constexpr double keyboardPan = 0.15;

const FluentTokens& tokens() { return FluentTheme::instance().tokens(); }
int space(S value) { return T::space(value); }

auto lowerX(const QVector<QPointF>& points, double x)
{
    return std::lower_bound(points.cbegin(), points.cend(), x,
                            [](QPointF point, double value) { return point.x() < value; });
}

auto upperX(const QVector<QPointF>& points, double x)
{
    return std::upper_bound(points.cbegin(), points.cend(), x,
                            [](double value, QPointF point) { return value < point.x(); });
}

QPair<int, int> visibleWithNeighbors(const QVector<QPointF>& points, FluentChartRange range)
{
    if (points.isEmpty() || points.last().x() < range.minimum || points.first().x() > range.maximum)
        return {0, 0};
    const int first = static_cast<int>(lowerX(points, range.minimum) - points.cbegin());
    const int last = static_cast<int>(upperX(points, range.maximum) - points.cbegin());
    return {qMax(0, first - 1), qMin(points.size(), last + 1)};
}

void addBandColumns(QVector<double>& positions, const QVector<QPointF>& edge,
                    const QVector<QPointF>& baseline, FluentChartRange range, int columns)
{
    const auto visible = visibleWithNeighbors(edge, range);
    if ((visible.second - visible.first) / 6 <= columns) {
        for (int i = visible.first; i < visible.second; ++i)
            positions.append(edge.at(i).x());
        return;
    }
    const auto column = [range, columns](double x) {
        const double fraction = qBound(0.0, FluentAxis::fraction(range, x), 1.0);
        return qMin(columns - 1, static_cast<int>(fraction * columns));
    };
    for (int start = visible.first; start < visible.second;) {
        const int key = column(edge.at(start).x());
        int edgeLow = start, edgeHigh = start, baseLow = start, baseHigh = start;
        int end = start + 1;
        for (; end < visible.second && column(edge.at(end).x()) == key; ++end) {
            if (edge.at(end).y() < edge.at(edgeLow).y()) edgeLow = end;
            if (edge.at(end).y() > edge.at(edgeHigh).y()) edgeHigh = end;
            if (baseline.at(end).y() < baseline.at(baseLow).y()) baseLow = end;
            if (baseline.at(end).y() > baseline.at(baseHigh).y()) baseHigh = end;
        }
        for (int i : std::array<int, 6>{{start, edgeLow, edgeHigh, baseLow, baseHigh, end - 1}})
            positions.append(edge.at(i).x());
        start = end;
    }
}

QPair<QVector<QPointF>, QVector<QPointF>> bandSamples(
    const QVector<QPointF>& edge, const QVector<QPointF>& baseline,
    const QVector<double>& sharedX, FluentChartRange range)
{
    const auto visible = visibleWithNeighbors(edge, range);
    QPair<QVector<QPointF>, QVector<QPointF>> result;
    if (visible.first == visible.second)
        return result;
    const auto first = std::lower_bound(sharedX.cbegin(), sharedX.cend(), edge.at(visible.first).x());
    const auto last = std::upper_bound(first, sharedX.cend(), edge.at(visible.second - 1).x());
    result.first.reserve(static_cast<int>(last - first));
    result.second.reserve(result.first.capacity());
    auto edgePoint = edge.cbegin() + visible.first;
    const auto edgeEnd = edge.cbegin() + visible.second;
    for (auto x = first; x != last; ++x) {
        edgePoint = std::lower_bound(edgePoint, edgeEnd, *x,
                                    [](QPointF point, double value) { return point.x() < value; });
        if (edgePoint == edgeEnd)
            break;
        if (edgePoint->x() == *x) {
            result.first.append(*edgePoint);
            result.second.append(baseline.at(static_cast<int>(edgePoint - edge.cbegin())));
        }
    }
    return result;
}

} // namespace

FluentLineChart::FluentLineChart(QWidget* parent) : FluentChartBase(parent)
{
    setNavigationEnabled(true);
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, &FluentLineChart::invalidatePlot);
}

void FluentLineChart::setNavigationEnabled(bool enabled)
{
    navigationEnabled_ = enabled;
    setFocusPolicy(enabled ? Qt::StrongFocus : Qt::NoFocus);
    setAccessibleDescription(enabled ? tr("Use plus or minus to zoom, left or right to pan, and Home to reset.") : QString());
}

void FluentLineChart::setXAxis(const FluentAxis& axis)
{
    xAxis_ = axis;
    chartDataChanged();
    update();
}

void FluentLineChart::setYAxis(const FluentAxis& axis)
{
    yAxis_ = axis;
    invalidatePlot();
}

void FluentLineChart::setInterpolation(Interpolation value)
{
    interpolation_ = value;
    invalidatePlot();
}

void FluentLineChart::setMarkersVisible(bool visible)
{
    markersVisible_ = visible;
    invalidatePlot();
}

void FluentLineChart::resetView() { setView(fullRange_); }

void FluentLineChart::setView(FluentChartRange range, bool repaint)
{
    if (xRange_ == range)
        return;
    xRange_ = range;
    dirty_ = true;
    if (repaint)
        update();
    emit visibleRangeChanged(range.minimum, range.maximum);
}

FluentChartRange FluentLineChart::dataXRange() const
{
    FluentChartRange result;
    bool first = true;
    for (const auto& item : series()) {
        if (item.points.isEmpty())
            continue;
        const double start = item.points.first().x();
        const double end = item.points.last().x();
        result = first ? FluentChartRange{start, end}
                       : FluentChartRange{qMin(result.minimum, start), qMax(result.maximum, end)};
        first = false;
    }
    if (!first && xAxis_.scale == FluentAxis::Scale::Time && result.minimum == result.maximum) {
        constexpr double halfSecondMs = 500;
        return {result.minimum - halfSecondMs, result.maximum + halfSecondMs};
    }
    return FluentAxis::normalized(result);
}

detail::ChartPoints FluentLineChart::seriesPoints(int index) const
{
    return detail::ChartPoints(series().at(index).points);
}

void FluentLineChart::drawPolyline(QPainter& painter, const QPolygonF& points) const
{
    painter.drawPolyline(points);
}

bool FluentLineChart::hasPlotData() const
{
    for (int i = 0; i < series().size(); ++i) {
        if (series().at(i).visible && !seriesPoints(i).isEmpty())
            return true;
    }
    return false;
}

void FluentLineChart::chartDataChanged()
{
    const bool following = xRange_ == fullRange_ || !navigationEnabled_;
    fullRange_ = dataXRange();
    dirty_ = true;
    if (following || xRange_.minimum >= fullRange_.maximum || xRange_.maximum <= fullRange_.minimum)
        setView(fullRange_, false);
    else
        setView({qMax(xRange_.minimum, fullRange_.minimum), qMin(xRange_.maximum, fullRange_.maximum)}, false);
}

bool FluentLineChart::needsPointUpdate(int firstSeries, int lastSeries) const
{
    // Hidden series still contribute to the navigation range.
    return FluentChartBase::needsPointUpdate(firstSeries, lastSeries) || !(dataXRange() == fullRange_);
}

void FluentLineChart::invalidatePlot()
{
    dirty_ = true;
    update();
}

FluentChartRange FluentLineChart::autoYRange(const QVector<AreaBand>& bands) const
{
    FluentChartRange range;
    bool first = true;
    const auto include = [&range, &first](double y) {
        range = first ? FluentChartRange{y, y} : FluentChartRange{qMin(range.minimum, y), qMax(range.maximum, y)};
        first = false;
    };
    const auto includeSeries = [this, &include](detail::ChartPoints points) {
        if (points.isEmpty() || points.last().x() < xRange_.minimum || points.first().x() > xRange_.maximum)
            return;
        const int start = points.bound(xRange_.minimum);
        const int end = points.bound(xRange_.maximum, true, start);
        for (int i = start; i < end; ++i)
            include(points.at(i).y());
        // Include interpolated values where a segment crosses an edge of the window.
        const auto includeEdge = [this, &include](QPointF left, QPointF right, double x) {
            const double fraction = FluentAxis::fraction({left.x(), right.x()}, x);
            include(interpolation_ == Interpolation::Step ? left.y()
                : FluentAxis::valueAt({left.y(), right.y()}, qBound(0.0, fraction, 1.0)));
        };
        if (start > 0 && start < points.size() && points.at(start).x() > xRange_.minimum)
            includeEdge(points.at(start - 1), points.at(start), xRange_.minimum);
        if (end < points.size() && end > 0 && points.at(end - 1).x() < xRange_.maximum)
            includeEdge(points.at(end - 1), points.at(end), xRange_.maximum);
    };
    if (fillArea_) {
        for (const auto& band : bands) {
            includeSeries(detail::ChartPoints(band.edge));
            if (band.baseline.isEmpty())
                include(0);
            else
                includeSeries(detail::ChartPoints(band.baseline));
        }
    } else {
        for (int i = 0; i < series().size(); ++i) {
            if (series().at(i).visible)
                includeSeries(seriesPoints(i));
        }
    }
    return first ? range : FluentAxis::padded(range, yPadding);
}

QPointF FluentLineChart::mapPoint(QPointF point) const
{
    return chart::mapPoint(plot_, xRange_, yRange_, point);
}

void FluentLineChart::preparePlot(qreal dpr)
{
    if (!dirty_ && cachedRect_ == chartRect() && cachedDpr_ == dpr)
        return;
    cachedRect_ = chartRect();
    cachedDpr_ = dpr;
    dirty_ = false;
    canvas_ = QPixmap();
    plot_ = {};
    if (cachedRect_.isEmpty())
        return;

    const auto bands = fillArea_ ? areaBands() : QVector<AreaBand>();
    const int row = chart::captionHeight();
    yRange_ = autoYRange(bands);
    const auto yTicks = yAxis_.ticks(yRange_, FluentAxis::targetTickCount(cachedRect_.height(), row + space(S::M)));
    plot_ = chart::plotBounds(cachedRect_, chart::labelWidth(yTicks));
    if (plot_.isEmpty())
        return;

    const int xWidth = chart::labelWidth(xAxis_.ticks(xRange_, 6));
    const auto xTicks = xAxis_.ticks(xRange_, FluentAxis::targetTickCount(plot_.width(), xWidth + space(S::L)));
    cachePlot(dpr, xTicks, yTicks, bands);
}

void FluentLineChart::cachePlot(qreal dpr, const QVector<FluentAxisTick>& xTicks,
                               const QVector<FluentAxisTick>& yTicks, const QVector<AreaBand>& bands)
{
    canvas_ = QPixmap(qCeil(cachedRect_.width() * dpr), qCeil(cachedRect_.height() * dpr));
    canvas_.setDevicePixelRatio(dpr);
    canvas_.fill(Qt::transparent);
    QPainter painter(&canvas_);
    painter.translate(-cachedRect_.topLeft());
    chart::paintAxes(painter, cachedRect_, plot_, xRange_, yRange_, xTicks, yTicks);
    paintSeries(painter, qMax(1, qCeil(plot_.width() * dpr)), bands);
}

void FluentLineChart::setAreaFill(bool gradient)
{
    fillArea_ = true;
    gradient_ = gradient;
    invalidatePlot();
}

double FluentLineChart::markerY(int, QPointF point) const
{
    return point.y();
}

QPolygonF FluentLineChart::plotPoints(const QVector<QPointF>& points, QVector<QPointF>* markers) const
{
    QPolygonF polygon;
    polygon.reserve(points.size());
    for (int j = 0; j < points.size(); ++j) {
        QPointF point = points.at(j);
        const bool inRange = point.x() >= xRange_.minimum && point.x() <= xRange_.maximum;
        if (!inRange && points.size() > 1) {
            const QPointF neighbor = points.at(j == 0 ? j + 1 : j - 1);
            const double x = qBound(xRange_.minimum, point.x(), xRange_.maximum);
            const QPointF older = point.x() < neighbor.x() ? point : neighbor;
            const QPointF newer = point.x() < neighbor.x() ? neighbor : point;
            const double fraction = FluentAxis::fraction({older.x(), newer.x()}, x);
            const double y = interpolation_ == Interpolation::Step ? older.y()
                : FluentAxis::valueAt({older.y(), newer.y()}, qBound(0.0, fraction, 1.0));
            point = QPointF(x, y);
        }
        const QPointF mapped = mapPoint(point);
        polygon.append(mapped);
        if (markers && inRange)
            markers->append(mapped);
    }
    return polygon;
}

QPainterPath FluentLineChart::seriesPath(const QPolygonF& points) const
{
    QPainterPath path(points.first());
    for (int j = 1; j < points.size(); ++j) {
        const QPointF previous = points.at(j - 1);
        const QPointF mapped = points.at(j);
        if (interpolation_ == Interpolation::Smooth) {
            const qreal middle = (previous.x() + mapped.x()) / 2;
            path.cubicTo(QPointF(middle, previous.y()), QPointF(middle, mapped.y()), mapped);
        } else {
            if (interpolation_ == Interpolation::Step)
                path.lineTo(mapped.x(), previous.y());
            path.lineTo(mapped);
        }
    }
    return path;
}

void FluentLineChart::paintSeries(QPainter& painter, int columns, const QVector<AreaBand>& bands) const
{
    QVector<RenderedSeries> rendered;
    const auto add = [this, &rendered](int index, const QVector<QPointF>& points, const QVector<QPointF>& baseline) {
        if (points.isEmpty())
            return;
        RenderedSeries line{index, {}, {}, {}, {}};
        const bool mark = points.size() == 1 || (markersVisible_ && points.size() <= plot_.width() / space(S::Sn));
        auto mapped = plotPoints(points, mark ? &line.markers : nullptr);
        if (!fillArea_ && interpolation_ == Interpolation::Linear)
            line.polyline = std::move(mapped);
        else
            line.path = seriesPath(mapped);
        if (fillArea_ && points.size() > 1) {
            line.fill = line.path;
            if (!baseline.isEmpty()) {
                line.fill.connectPath(seriesPath(plotPoints(baseline)).toReversed());
            } else {
                const qreal y = mapPoint(QPointF(xRange_.minimum, 0)).y();
                line.fill.lineTo(line.path.currentPosition().x(), y);
                line.fill.lineTo(line.path.elementAt(0).x, y);
            }
            line.fill.closeSubpath();
        }
        rendered.append(std::move(line));
    };
    if (fillArea_) {
        QVector<double> sharedX;
        const bool dense = interpolation_ == Interpolation::Linear &&
            std::any_of(bands.cbegin(), bands.cend(), [columns](const AreaBand& band) {
                return !band.baseline.isEmpty() && band.edge.size() / 6 > columns;
            });
        if (dense) {
            // Adjoining bands retain the same X positions so their shared edges still meet.
            for (const auto& band : bands) {
                if (!band.baseline.isEmpty())
                    addBandColumns(sharedX, band.edge, band.baseline, xRange_, columns);
            }
            std::sort(sharedX.begin(), sharedX.end());
            sharedX.erase(std::unique(sharedX.begin(), sharedX.end()), sharedX.end());
        }
        for (const auto& band : bands) {
            if (band.baseline.isEmpty()) {
                add(band.index, FluentChartMath::decimate(band.edge, xRange_, columns), {});
            } else if (dense) {
                const auto samples = bandSamples(band.edge, band.baseline, sharedX, xRange_);
                add(band.index, samples.first, samples.second);
            } else {
                const int limit = band.edge.size();
                add(band.index, FluentChartMath::decimate(band.edge, xRange_, limit),
                    FluentChartMath::decimate(band.baseline, xRange_, limit));
            }
        }
    } else {
        for (int i = 0; i < series().size(); ++i) {
            const auto& item = series().at(i);
            if (item.visible)
                add(i, detail::decimate(seriesPoints(i), xRange_, columns), {});
        }
    }
    painter.save();
    painter.setClipRect(plot_);
    painter.setRenderHint(QPainter::Antialiasing);
    for (const auto& line : rendered) {
        if (line.fill.isEmpty())
            continue;
        QColor fill = seriesColor(line.index);
        fill.setAlphaF(T::chartFillOpacity());
        if (gradient_) {
            QLinearGradient ramp(plot_.topLeft(), plot_.bottomLeft());
            ramp.setColorAt(0, fill);
            fill.setAlphaF(0);
            ramp.setColorAt(1, fill);
            painter.fillPath(line.fill, ramp);
        } else {
            painter.fillPath(line.fill, fill);
        }
    }
    for (const auto& line : rendered) {
        const QColor ink = seriesColor(line.index);
        if (!line.polyline.isEmpty()) {
            painter.setPen(QPen(ink, T::stroke(FluentStroke::Thick), Qt::SolidLine, Qt::FlatCap, Qt::BevelJoin));
            drawPolyline(painter, line.polyline);
        } else {
            painter.setPen(QPen(ink, T::stroke(FluentStroke::Thick), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawPath(line.path);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(ink);
        for (const auto& point : line.markers)
            painter.drawEllipse(point, space(S::Xxs), space(S::Xxs));
        painter.setBrush(Qt::NoBrush);
    }
    painter.restore();
}

void FluentLineChart::paintChart(QPainter& painter)
{
    preparePlot(painter.device()->devicePixelRatioF());
    if (plot_.isEmpty())
        return;
    painter.drawPixmap(cachedRect_.topLeft(), canvas_);
    if (!dragging_ && tracking_ && plot_.contains(hover_))
        paintHover(painter);
}

void FluentLineChart::paintHover(QPainter& painter) const
{
    const double x = FluentAxis::valueAt(xRange_, (hover_.x() - plot_.left()) / plot_.width());
    QStringList lines{xAxis_.format(x)};
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(tokens().color(C::ChartCrosshair), T::stroke(FluentStroke::Thin), Qt::DashLine));
    painter.drawLine(QPointF(hover_.x(), plot_.top()), QPointF(hover_.x(), plot_.bottom()));
    for (int i = 0; i < series().size(); ++i) {
        const auto& item = series().at(i);
        if (!item.visible)
            continue;
        const auto samples = seriesPoints(i);
        const int index = samples.nearest(x);
        if (index < 0)
            continue;
        auto point = samples.at(index);
        if (point.x() < xRange_.minimum || point.x() > xRange_.maximum) {
            const int inside = index + (point.x() < xRange_.minimum ? 1 : -1);
            if (inside < 0 || inside >= samples.size())
                continue;
            point = samples.at(inside);
            if (point.x() < xRange_.minimum || point.x() > xRange_.maximum)
                continue;
        }
        painter.setBrush(tokens().color(C::NeutralBackground1));
        painter.setPen(QPen(seriesColor(i), T::stroke(FluentStroke::Thick)));
        const int radius = T::radius(FluentRadius::Medium);
        painter.drawEllipse(mapPoint(QPointF(point.x(), markerY(i, point))), radius, radius);
        lines.append(tr("%1: %2").arg(seriesLabel(i), yAxis_.format(point.y())));
    }
    painter.restore();
    if (toolTipsEnabled() && lines.size() > 1)
        paintToolTip(painter, chartRect(), hover_, lines);
}

bool FluentLineChart::onPlot(QPointF point) const
{
    return !isLoading() && hasPlotData() && plot_.contains(point);
}

void FluentLineChart::zoomAt(double position, double factor)
{
    double minimum = minimumZoomFraction;
    if (xAxis_.scale == FluentAxis::Scale::Time)
        minimum = qMax(minimum, 1 / (fullRange_.maximum - fullRange_.minimum));
    setView(FluentChartMath::zoom(xRange_, fullRange_, position, factor, minimum));
}

void FluentLineChart::wheelEvent(QWheelEvent* event)
{
    const QPointF pos = event->posF();
    if (!navigationEnabled_ || event->angleDelta().y() == 0 || !onPlot(pos)) {
        event->ignore();
        return;
    }
    zoomAt((pos.x() - plot_.left()) / plot_.width(), std::pow(zoomStep, -event->angleDelta().y() / 120.0));
    event->accept();
}

void FluentLineChart::mousePressEvent(QMouseEvent* event)
{
    if (navigationEnabled_ && event->button() == Qt::LeftButton && onPlot(event->localPos())) {
        dragRange_ = xRange_;
        dragStart_ = event->localPos().x();
        dragging_ = true;
        setCursor(Qt::ClosedHandCursor);
        update();
        event->accept();
        return;
    }
    FluentChartBase::mousePressEvent(event);
}

void FluentLineChart::mouseMoveEvent(QMouseEvent* event)
{
    hover_ = event->localPos();
    tracking_ = onPlot(hover_);
    if (dragging_ && plot_.width() > 0)
        setView(FluentChartMath::pan(dragRange_, fullRange_, (dragStart_ - hover_.x()) / plot_.width()));
    update();
}

void FluentLineChart::stopDrag()
{
    if (dragging_) {
        dragging_ = false;
        unsetCursor();
        update();
    }
}

void FluentLineChart::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && dragging_) {
        stopDrag();
        event->accept();
        return;
    }
    FluentChartBase::mouseReleaseEvent(event);
}

void FluentLineChart::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (navigationEnabled_ && event->button() == Qt::LeftButton && onPlot(event->localPos())) {
        stopDrag();
        resetView();
        event->accept();
        return;
    }
    FluentChartBase::mouseDoubleClickEvent(event);
}

void FluentLineChart::keyPressEvent(QKeyEvent* event)
{
    if (navigationEnabled_ && !isLoading() && hasPlotData()) {
        switch (event->key()) {
        case Qt::Key_Plus: case Qt::Key_Equal: zoomAt(0.5, 1 / zoomStep); return;
        case Qt::Key_Minus: zoomAt(0.5, zoomStep); return;
        case Qt::Key_Left: setView(FluentChartMath::pan(xRange_, fullRange_, -keyboardPan)); return;
        case Qt::Key_Right: setView(FluentChartMath::pan(xRange_, fullRange_, keyboardPan)); return;
        case Qt::Key_Home: resetView(); return;
        }
    }
    FluentChartBase::keyPressEvent(event);
}

void FluentLineChart::leaveEvent(QEvent* event)
{
    tracking_ = false;
    update();
    FluentChartBase::leaveEvent(event);
}

void FluentLineChart::hideEvent(QHideEvent* event)
{
    tracking_ = false;
    stopDrag();
    FluentChartBase::hideEvent(event);
}

}} // namespace vizkit::fluent
