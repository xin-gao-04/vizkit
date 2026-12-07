#include <vizkit/fluent/FluentStyleHelper.h>

#include <QFontMetrics>
#include <QtMath>

namespace vizkit { namespace fluent {

QColor FluentStyleHelper::mix(const QColor& background, const QColor& foreground, qreal fraction)
{
    fraction = qBound(qreal(0), fraction, qreal(1));
    const qreal keep = 1 - fraction;
    return QColor::fromRgbF(background.redF() * keep + foreground.redF() * fraction,
                            background.greenF() * keep + foreground.greenF() * fraction,
                            background.blueF() * keep + foreground.blueF() * fraction,
                            background.alphaF() * keep + foreground.alphaF() * fraction);
}

QColor FluentStyleHelper::stateLayer(const QColor& background, const QColor& layer)
{
    const qreal alpha = layer.alphaF() + background.alphaF() * (1 - layer.alphaF());
    if (alpha <= 0)
        return Qt::transparent;
    QColor color = mix(background, layer, layer.alphaF() / alpha);
    color.setAlphaF(alpha);
    return color;
}

QRectF FluentStyleHelper::centered(const QRectF& bounds, const QSizeF& size)
{
    return QRectF(bounds.center() - QPointF(size.width() / 2, size.height() / 2), size);
}

void FluentStyleHelper::roundedRect(QPainter& painter, const QRectF& bounds, qreal radius,
                                    const QColor& fill, const QColor& stroke, qreal strokeWidth)
{
    if (bounds.isEmpty())
        return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(fill.isValid() ? QBrush(fill) : Qt::NoBrush);
    painter.setPen(stroke.isValid() ? QPen(stroke, strokeWidth) : Qt::NoPen);
    const qreal inset = stroke.isValid() ? strokeWidth / 2 : 0;
    const QRectF box = bounds.adjusted(inset, inset, -inset, -inset);
    const qreal corner = qBound(qreal(0), radius - inset, qMin(box.width(), box.height()) / 2);
    painter.drawRoundedRect(box, corner, corner);
    painter.restore();
}

void FluentStyleHelper::focusRing(QPainter& painter, const QRectF& bounds, qreal radius,
                                  const FluentTokens& tokens)
{
    using C = FluentColor;
    const auto thick = FluentTokens::stroke(FluentStroke::Thick);
    roundedRect(painter, bounds, radius, QColor(), tokens.color(C::FocusStrokeOuter), thick);
    roundedRect(painter, bounds.adjusted(thick, thick, -thick, -thick),
                radius - thick, QColor(), tokens.color(C::FocusStrokeInner));
}

void FluentStyleHelper::shadow(QPainter& painter, const QRectF& bounds, qreal radius,
                               FluentElevation elevation, const FluentTokens& tokens)
{
    using C = FluentColor;
    const int blur = FluentTokens::elevation(elevation);
    QColor ambient = tokens.color(C::ShadowAmbient);
    QColor key = tokens.color(C::ShadowKey);
    ambient.setAlphaF(ambient.alphaF() / (blur / 2));
    key.setAlphaF(key.alphaF() / (blur / 2));
    for (int spread = blur / 2; spread > 0; --spread) {
        const auto box = bounds.adjusted(-spread, -spread, spread, spread);
        roundedRect(painter, box, radius + spread, ambient);
        roundedRect(painter, box.translated(0, blur / 4), radius + spread, key);
    }
}

QString FluentStyleHelper::elide(const QFontMetrics& metrics, const QString& text, qreal width)
{
    return metrics.elidedText(text, Qt::ElideRight, qMax(0, qFloor(width)));
}

}} // namespace vizkit::fluent
