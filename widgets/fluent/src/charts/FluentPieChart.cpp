#include <vizkit/fluent/FluentPieChart.h>

#include <vizkit/fluent/FluentChartMath.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>
#include <QPainterPath>
#include <QtMath>
#include <cmath>
#include <limits>

namespace vizkit { namespace fluent {
namespace {

using T = FluentTokens;
using S = FluentSpace;
using C = FluentColor;
using Text = FluentTextStyle;

QPointF radial(qreal degrees, qreal radius)
{
    const qreal angle = qDegreesToRadians(degrees);
    return {radius * std::sin(angle), -radius * std::cos(angle)};
}

QRectF circle(QPointF center, qreal radius)
{
    return {center - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius)};
}

QPainterPath sector(QPointF center, qreal outer, qreal inner, qreal start, qreal sweep)
{
    const auto edge = circle(center, outer);
    QPainterPath path;
    if (sweep >= 360) {
        path.addEllipse(edge);
        if (inner > 0)
            path.addEllipse(circle(center, inner));
        return path;
    }
    path.arcMoveTo(edge, 90 - start);
    path.arcTo(edge, 90 - start, -sweep);
    if (inner > 0) {
        path.lineTo(center + radial(start + sweep, inner));
        path.arcTo(circle(center, inner), 90 - start - sweep, sweep);
    } else {
        path.lineTo(center);
    }
    path.closeSubpath();
    return path;
}

} // namespace

FluentPieChart::FluentPieChart(QWidget* parent) : FluentChartBase(parent) {}

void FluentPieChart::setInnerRadiusRatio(qreal ratio)
{
    constexpr qreal maximumRatio = 0.9;
    if (std::isfinite(ratio)) {
        innerRadiusRatio_ = qBound(qreal(0), ratio, maximumRatio);
        update();
    }
}

void FluentPieChart::setLabelsVisible(bool visible)
{
    labels_ = visible;
    update();
}

void FluentPieChart::setCenterText(const QString& text)
{
    centerText_ = text;
    update();
}

bool FluentPieChart::hasPlotData() const
{
    for (const auto& item : series()) {
        if (!item.visible)
            continue;
        for (const auto point : item.points) {
            if (point.y() > 0)
                return true;
        }
    }
    return false;
}

void FluentPieChart::paintChart(QPainter& painter)
{
    double maximum = 0;
    for (const auto& item : series()) {
        if (item.visible) {
            for (const auto point : item.points)
                maximum = qMax(maximum, point.y());
        }
    }
    if (maximum <= 0)
        return;
    QVector<int> indices;
    QVector<double> weights;
    double total = 0;
    for (int i = 0; i < series().size(); ++i) {
        const auto& item = series().at(i);
        if (!item.visible)
            continue;
        double weight = 0;
        for (const auto point : item.points)
            weight += qMax(0.0, point.y()) / maximum;
        if (weight > 0) {
            indices.append(i);
            weights.append(weight);
            total += weight;
        }
    }

    const auto bounds = chartRect();
    const QPointF center = bounds.center();
    const int offset = T::space(S::S);
    const qreal outer = qMin(bounds.width(), bounds.height()) / 2 - offset;
    if (outer <= 0)
        return;
    const qreal inner = outer * innerRadiusRatio_;
    QVector<qreal> angles;
    qreal remaining = 360;
    for (int i = 0; i < weights.size(); ++i) {
        const qreal sweep = i + 1 == weights.size() ? remaining : qMin(remaining, weights.at(i) / total * 360);
        angles.append(sweep);
        remaining -= sweep;
    }
    const int hovered = hasPlotHover() ? FluentChartMath::hitPie(hoverPosition(), center, outer, inner, angles) : -1;
    const auto& tokens = FluentTheme::instance().tokens();
    const QColor surface = tokens.color(C::NeutralBackground1);
    const auto percent = [this, &weights, total](int i) {
        return tr("%1%").arg(weights.at(i) / total * 100, 0, 'f', 0);
    };

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setFont(T::font(Text::Caption1));
    const auto drawSlice = [&](int i, qreal start) {
        const qreal sweep = angles.at(i);
        if (sweep <= 0)
            return;
        const qreal middle = start + sweep / 2;
        const QPointF origin = i == hovered && angles.size() > 1 ? center + radial(middle, offset) : center;
        const QColor ink = seriesColor(indices.at(i));
        const auto shape = sector(origin, outer, inner, start, sweep);
        painter.fillPath(shape, ink);
        painter.strokePath(shape, QPen(surface, T::stroke(FluentStroke::Thick)));
        if (!labels_)
            return;
        const qreal labelRadius = inner > 0 ? (inner + outer) / 2 : outer * 0.66;
        const auto label = percent(i);
        const auto fm = painter.fontMetrics();
        const QPointF pos = origin + radial(middle, labelRadius);
        const qreal halfWidth = fm.horizontalAdvance(label) / 2.0 + T::space(S::Xxs);
        const qreal halfHeight = fm.height() / 2.0;
        const qreal clearance = std::hypot(halfWidth, halfHeight);
        const qreal side = labelRadius * std::sin(qDegreesToRadians(qMin(qreal(90), sweep / 2)));
        if (clearance <= qMin(side, qMin(outer - labelRadius, labelRadius - inner))) {
            painter.setPen(T::contrastingForeground(ink));
            painter.drawText(QRectF(pos - QPointF(halfWidth, halfHeight), QSizeF(2 * halfWidth, 2 * halfHeight)),
                             Qt::AlignCenter, label);
        }
    };
    qreal start = 0;
    qreal hoverStart = 0;
    for (int i = 0; i < angles.size(); ++i) {
        if (i == hovered)
            hoverStart = start;
        else
            drawSlice(i, start);
        start += angles.at(i);
    }
    if (hovered >= 0)
        drawSlice(hovered, hoverStart);
    if (inner > T::space(S::Sn) && !centerText_.isEmpty()) {
        painter.setFont(T::font(Text::Subtitle2));
        const auto fm = painter.fontMetrics();
        const qreal halfHeight = fm.height() / 2.0;
        const qreal halfWidth = qSqrt(qMax(qreal(0), inner * inner - halfHeight * halfHeight)) - offset;
        if (halfWidth > 0) {
            painter.setPen(tokens.color(C::NeutralForeground1));
            painter.drawText(QRectF(center - QPointF(halfWidth, halfHeight), QSizeF(2 * halfWidth, 2 * halfHeight)),
                             Qt::AlignCenter, FluentStyleHelper::elide(fm, centerText_, 2 * halfWidth));
        }
    }
    painter.restore();

    if (hovered >= 0 && toolTipsEnabled()) {
        const double value = weights.at(hovered) * maximum;
        const auto amount = std::isfinite(value) ? FluentAxis().format(value) : tr("Over range");
        paintToolTip(painter, bounds, hoverPosition(),
                     {seriesLabel(indices.at(hovered)), tr("%1 (%2)").arg(amount, percent(hovered))});
    }
}

}} // namespace vizkit::fluent
