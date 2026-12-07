#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPainter>

namespace vizkit { namespace fluent {

class FluentStyleHelper
{
public:
    static QColor mix(const QColor& background, const QColor& foreground, qreal fraction);
    static QColor stateLayer(const QColor& background, const QColor& layer);
    static QRectF centered(const QRectF& bounds, const QSizeF& size);
    static void roundedRect(QPainter& painter, const QRectF& bounds, qreal radius, const QColor& fill,
                            const QColor& stroke = QColor(), qreal strokeWidth = 1);
    static void focusRing(QPainter& painter, const QRectF& bounds, qreal radius, const FluentTokens& tokens);
    static void shadow(QPainter& painter, const QRectF& bounds, qreal radius, FluentElevation elevation,
                       const FluentTokens& tokens);
    static QString elide(const QFontMetrics& metrics, const QString& text, qreal width);
};

}} // namespace vizkit::fluent
