#include <vizkit/fluent/FluentScatterChart.h>

#include "ChartAxes.h"
#include <vizkit/fluent/FluentTheme.h>
#include <QPainter>
#include <QRegion>
#include <QtMath>
#include <cmath>

namespace vizkit { namespace fluent {
namespace {

using T = FluentTokens;
using S = FluentSpace;

constexpr int cellSize = 24;

qreal boundedDiameter(qreal diameter)
{
    return qBound(qreal(T::space(S::Xxs)), diameter, qreal(T::space(S::Xxxl)));
}

} // namespace

struct FluentScatterChart::PlotCache
{
    struct Marker {
        QPointF center;
        qreal radius;
        qreal hitRadius;
        int series;
        int point;
        bool bubble;
    };

    QRectF bounds;
    QRectF plot;
    FluentChartRange x;
    FluentChartRange y;
    QVector<FluentAxisTick> xTicks;
    QVector<FluentAxisTick> yTicks;
    QVector<Marker> markers;
    QVector<QVector<int>> cells;
    int columns = 0;
    int rows = 0;
    qreal maxHitRadius = 0;
    QPixmap canvas;
    QRegion hoverRegion;
    QStringList tipLines;
    QPointF cursor;
    int highlighted = -1;
    bool tracking = false;
    bool tipsEnabled = true;

    int column(qreal x) const { return qBound(0, qFloor((x - plot.left()) / cellSize), columns - 1); }
    int row(qreal y) const { return qBound(0, qFloor((y - plot.top()) / cellSize), rows - 1); }

    int hit(QPointF cursor) const
    {
        const int left = column(cursor.x() - maxHitRadius);
        const int right = column(cursor.x() + maxHitRadius);
        const int top = row(cursor.y() - maxHitRadius);
        const int bottom = row(cursor.y() + maxHitRadius);
        int nearest = -1;
        qreal best = 0;
        for (int y = top; y <= bottom; ++y) {
            for (int x = left; x <= right; ++x) {
                for (const int index : cells.at(y * columns + x)) {
                    const auto& marker = markers.at(index);
                    const auto delta = cursor - marker.center;
                    const qreal distance = QPointF::dotProduct(delta, delta);
                    if (distance <= marker.hitRadius * marker.hitRadius &&
                        (nearest < 0 || distance < best || (distance == best && index > nearest))) {
                        nearest = index;
                        best = distance;
                    }
                }
            }
        }
        return nearest;
    }
};

FluentScatterChart::FluentScatterChart(QWidget* parent)
    : FluentChartBase(parent), cache_(new PlotCache), markerSize_(T::space(S::Sn))
{
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, [this] { cache_->canvas = {}; });
}

FluentScatterChart::~FluentScatterChart() = default;

void FluentScatterChart::setXAxis(const FluentAxis& axis)
{
    xAxis_ = axis;
    chartDataChanged();
    update();
}

void FluentScatterChart::setYAxis(const FluentAxis& axis)
{
    yAxis_ = axis;
    chartDataChanged();
    update();
}

void FluentScatterChart::setMarkerSize(qreal diameter)
{
    if (std::isfinite(diameter) && markerSize_ != boundedDiameter(diameter)) {
        markerSize_ = boundedDiameter(diameter);
        chartDataChanged();
        update();
    }
}

void FluentScatterChart::chartDataChanged()
{
    cache_->bounds = {};
}

void FluentScatterChart::rebuildGeometry()
{
    auto& cache = *cache_;
    cache.bounds = chartRect();
    cache.canvas = {};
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
    cache.x = FluentAxis::padded(x, rangePadding);
    cache.y = FluentAxis::padded(y, rangePadding);
    cache.yTicks = yAxis_.ticks(cache.y, FluentAxis::targetTickCount(
        cache.bounds.height(), chart::captionHeight() + T::space(S::M)));
    cache.plot = chart::plotBounds(cache.bounds, chart::labelWidth(cache.yTicks));
    cache.markers.clear();
    cache.cells.clear();
    if (cache.plot.isEmpty())
        return;
    const int labelWidth = chart::labelWidth(xAxis_.ticks(cache.x, 6));
    cache.xTicks = xAxis_.ticks(cache.x, FluentAxis::targetTickCount(cache.plot.width(), labelWidth + T::space(S::L)));
    cache.columns = qCeil(cache.plot.width() / cellSize);
    cache.rows = qCeil(cache.plot.height() / cellSize);
    cache.cells.resize(cache.columns * cache.rows);
    cache.markers.reserve(count);
    cache.maxHitRadius = 0;
    for (int i = 0; i < series().size(); ++i) {
        const auto& item = series().at(i);
        if (!item.visible)
            continue;
        for (int j = 0; j < item.points.size(); ++j) {
            const auto center = chart::mapPoint(cache.plot, cache.x, cache.y, item.points.at(j));
            const qreal diameter = item.pointSizes.value(j);
            const bool bubble = std::isfinite(diameter) && diameter > 0;
            const qreal radius = (bubble ? boundedDiameter(diameter) : markerSize_) / 2;
            const qreal hitRadius = qMax(radius, qreal(T::radius(FluentRadius::Medium)));
            auto& cell = cache.cells[cache.row(center.y()) * cache.columns + cache.column(center.x())];
            cell.append(cache.markers.size());
            cache.markers.append({center, radius, hitRadius, i, j, bubble});
            cache.maxHitRadius = qMax(cache.maxHitRadius, hitRadius);
        }
    }
}

void FluentScatterChart::rebuildCanvas(qreal dpr)
{
    auto& cache = *cache_;
    cache.canvas = QPixmap(qCeil(cache.bounds.width() * dpr), qCeil(cache.bounds.height() * dpr));
    cache.canvas.setDevicePixelRatio(dpr);
    cache.canvas.fill(Qt::transparent);
    QPainter painter(&cache.canvas);
    painter.translate(-cache.bounds.topLeft());
    chart::paintAxes(painter, cache.bounds, cache.plot, cache.x, cache.y, cache.xTicks, cache.yTicks);
    painter.setClipRect(cache.plot);
    painter.setRenderHint(QPainter::Antialiasing);
    int previousSeries = -1;
    bool previousBubble = false;
    for (const auto& marker : qAsConst(cache.markers)) {
        if (marker.series != previousSeries || marker.bubble != previousBubble) {
            const QColor ink = seriesColor(marker.series);
            QColor fill = ink;
            fill.setAlphaF(T::chartFillOpacity());
            painter.setBrush(marker.bubble ? fill : ink);
            painter.setPen(marker.bubble ? QPen(ink, T::stroke(FluentStroke::Thin)) : QPen(Qt::NoPen));
            previousSeries = marker.series;
            previousBubble = marker.bubble;
        }
        painter.drawEllipse(marker.center, marker.radius, marker.radius);
    }
}

void FluentScatterChart::syncHover()
{
    auto& cache = *cache_;
    const QPointF cursor = hoverPosition();
    cache.cursor = cursor;
    cache.tracking = hasPlotHover();
    cache.tipsEnabled = toolTipsEnabled();
    cache.highlighted = cache.tracking && !cache.plot.isEmpty() && cache.plot.contains(cursor) ? cache.hit(cursor) : -1;
    cache.hoverRegion = {};
    cache.tipLines.clear();
    if (cache.highlighted < 0)
        return;

    const auto& marker = cache.markers.at(cache.highlighted);
    const qreal radius = marker.hitRadius + T::space(S::Xxs) + T::stroke(FluentStroke::Thick) / 2.0 + 2;
    const QRectF outline(marker.center.x() - radius, marker.center.y() - radius, 2 * radius, 2 * radius);
    cache.hoverRegion = outline.intersected(cache.plot).toAlignedRect();
    if (cache.tipsEnabled) {
        const auto point = series().at(marker.series).points.at(marker.point);
        cache.tipLines = QStringList{seriesLabel(marker.series), tr("X  %1").arg(xAxis_.format(point.x())),
                                    tr("Y  %1").arg(yAxis_.format(point.y()))};
        cache.hoverRegion += toolTipUpdateRect(cache.bounds, cursor, cache.tipLines);
    }
}

void FluentScatterChart::updatePlotHover()
{
    if (cache_->bounds != chartRect() || isLoading())
        return; // A data or layout change already queued a paint.
    const QRegion previous = cache_->hoverRegion;
    const int highlighted = cache_->highlighted;
    syncHover();
    if (highlighted != cache_->highlighted || !cache_->tipLines.isEmpty())
        update(previous | cache_->hoverRegion);
}

void FluentScatterChart::paintChart(QPainter& painter)
{
    auto& cache = *cache_;
    if (cache.bounds != chartRect()) {
        rebuildGeometry();
        syncHover();
    } else if (cache.tracking != hasPlotHover() || cache.tipsEnabled != toolTipsEnabled() ||
               cache.cursor != hoverPosition()) {
        syncHover();
    }
    if (cache.plot.isEmpty())
        return;
    const qreal dpr = painter.device()->devicePixelRatioF();
    if (cache.canvas.isNull() || cache.canvas.devicePixelRatioF() != dpr)
        rebuildCanvas(dpr);
    painter.drawPixmap(cache.bounds.topLeft(), cache.canvas);
    if (cache.highlighted < 0)
        return;
    const auto& marker = cache.markers.at(cache.highlighted);
    painter.save();
    painter.setClipRect(cache.plot);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(seriesColor(marker.series), T::stroke(FluentStroke::Thick)));
    const qreal radius = marker.hitRadius + T::space(S::Xxs);
    painter.drawEllipse(marker.center, radius, radius);
    painter.restore();
    paintToolTip(painter, cache.bounds, hoverPosition(), cache.tipLines);
}

}} // namespace vizkit::fluent
