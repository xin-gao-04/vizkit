#pragma once
#include <QColor>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>

class QPainter;

// Read-only visual effects. Coordinates are in scene units unless specified.
namespace vizkit { namespace topology {
struct EffectStyle {
    QColor flowColor = QColor(0, 108, 229);
    QColor haloColor = QColor(67, 115, 177);
    qreal markerRadius = 2.4; // logical viewport pixels
    int trailDots = 3;       // clamped to 0 through 3
    int haloThreshold = 20;  // percentage
};

void paintLoadHalo(QPainter& painter, const QRectF& visible,
                   QPointF center, qreal iconRadius, int percent,
                   const EffectStyle& style = EffectStyle{});
void paintPathFlow(QPainter& painter, const QRectF& visible,
                   const QPainterPath& scenePath, qint64 timeMs,
                   qint64 phaseOffsetMs = 0, bool reverse = false,
                   const EffectStyle& style = EffectStyle{});
void paintPulseRing(QPainter& painter, const QRectF& visible,
                    QPointF center, const QColor& color, qint64 timeMs);
}} // namespace vizkit::topology
