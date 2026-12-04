#include <vizkit/topology/Effects.h>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <cmath>

namespace {
qreal phase(qint64 time, qint64 offset, qint64 period) {
    auto tick = ((time % period) + (offset % period)) % period;
    if (tick < 0) tick += period;
    return qreal(tick) / period;
}
QColor translucent(QColor c, int alpha) {
    c.setAlpha(qRound(c.alpha() * alpha / 255.0)); return c;
}
qreal lodOf(const QPainter& p) {
    return QStyleOptionGraphicsItem::levelOfDetailFromTransform(p.worldTransform());
}
QRectF disk(QPointF center, qreal radius) {
    return QRectF(center.x()-radius,center.y()-radius,2*radius,2*radius);
}
}
namespace vizkit { namespace topology {
void paintLoadHalo(QPainter& p,const QRectF& visible,QPointF center,qreal icon,int percent,const EffectStyle& style) {
    if (percent < 0 || percent < qBound(0,style.haloThreshold,100) ||
        icon <= 0 || !std::isfinite(icon) || lodOf(p) < .40) return;
    const qreal u=qMin(percent,100)/100.;
    const qreal outer=icon+4+8*u;
    if (!visible.intersects(disk(center,outer))) return;
    const auto transparent=translucent(style.haloColor,0);
    QRadialGradient gradient(center,outer);
    gradient.setColorAt(0,transparent);
    gradient.setColorAt(qMax(.0,(icon-1)/outer),transparent);
    gradient.setColorAt((icon+2)/outer,translucent(style.haloColor,qRound(16+59*u)));
    gradient.setColorAt(1,transparent);
    p.save(); p.setPen(Qt::NoPen); p.setBrush(gradient);
    p.drawEllipse(center,outer,outer); p.restore();
}
void paintPathFlow(QPainter& p,const QRectF& visible,const QPainterPath& path,qint64 time,qint64 offset,bool reverse,const EffectStyle& style) {
    const auto lod=lodOf(p);
    if (lod < .20 || !std::isfinite(style.markerRadius) || style.markerRadius <= 0) return;
    const auto pad=qMax<qreal>(15,style.markerRadius+12)/lod;
    if (path.isEmpty() || !path.controlPointRect().adjusted(-pad,-pad,pad,pad).intersects(visible)) return;
    const qreal length=path.length();
    if (length<1 || !std::isfinite(length)) return;
    const auto t=phase(time,offset,2480);
    const qreal d=length*(reverse?1-t:t), direction=reverse?-1.:1.;
    const auto position=[&](qreal distance){
        return path.pointAtPercent(path.percentAtLength(qBound<qreal>(0.,distance,length)));
    };
    p.save(); p.setPen(Qt::NoPen);
    for (int dot=qBound(0,style.trailDots,3);dot>=1;--dot) {
        const auto trail=d-direction*dot*3.0/lod;
        if (trail<0 || trail>length) continue;
        p.setBrush(translucent(style.flowColor,81-dot*18));
        p.drawEllipse(position(trail),(2.1-dot*.25)/lod,(4.5-dot*.38)/lod);
    }
    p.setBrush(style.flowColor); const auto r=style.markerRadius/lod;
    p.drawEllipse(position(d),r,r); p.restore();
}
void paintPulseRing(QPainter& p,const QRectF& visible,QPointF center,const QColor& color,qint64 time) {
    if (lodOf(p) < .20 || !visible.intersects(disk(center,27))) return;
    const auto t=phase(time,0,1100);
    p.save(); p.setBrush(Qt::NoBrush); p.setPen(QPen(translucent(color,int(104*(1-t))),1.0));
    const auto r=21+5*t; p.drawEllipse(center,r,r); p.restore();
}
}} // namespace vizkit::topology
