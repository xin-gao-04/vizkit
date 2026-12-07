#pragma once

#include <vizkit/fluent/FluentAxis.h>
#include <QRectF>

class QPainter;

namespace vizkit { namespace fluent { namespace chart {

int captionHeight();
int labelWidth(const QVector<FluentAxisTick>& ticks);
QRectF plotBounds(QRectF bounds, int yLabelWidth);
QPointF mapPoint(QRectF plot, FluentChartRange x, FluentChartRange y, QPointF point);
void paintAxes(QPainter& painter, QRectF bounds, QRectF plot, FluentChartRange x, FluentChartRange y,
               const QVector<FluentAxisTick>& xTicks, const QVector<FluentAxisTick>& yTicks,
               bool xGrid = true, bool yGrid = true);

}}} // namespace vizkit::fluent::chart
