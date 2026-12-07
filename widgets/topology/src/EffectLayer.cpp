#include <vizkit/topology/EffectLayer.h>
#include <QPainter>
#include <QMap>
#include <QPolygonF>
#include <QStyleOptionGraphicsItem>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace vizkit { namespace topology {
namespace {
struct Glow {
    Halo spec;
    QBrush brush;
    QRectF bounds;
};
struct Leg {
    QPointF start;
    QPointF delta;
    qreal end, invLength;
};
struct Track {
    QPainterPath path;
    QVector<Leg> legs;
    QRectF bounds;
    qreal length = 0.;
    qint64 phaseMs = 0;
    bool reverse = false;
    QPointF position(qreal d) const {
        auto it = std::lower_bound(legs.cbegin(), legs.cend(), d,
                                   [](const Leg& leg,qreal sample){ return leg.end < sample; });
        if (it == legs.cend()) --it;
        return it->start + it->delta * qBound<qreal>(0.,1.+(d-it->end)*it->invLength,1.);
    }
};
QColor fade(QColor c, int amount) {
    c.setAlpha(qRound(c.alpha()*amount/255.)); return c;
}
}

struct EffectLayer::State {
    EffectStyle style;
    QMap<quint64,Glow> halos;
    QMap<quint64,Track> flows;
    QBrush trails[3];
    QBrush marker;
    QTransform flowTransform;
    QRect flowViewport;
    QRegion flowRegion;
    bool flowRegionDirty = true;
    explicit State(const EffectStyle& s) : style(s), marker(s.flowColor) {
        for(int i=0;i<3;++i) trails[i]=QBrush(fade(s.flowColor,81-(i+1)*18));
        style.trailDots=qBound(0,style.trailDots,3);
        style.haloThreshold=qBound(0,style.haloThreshold,100);
        if(!std::isfinite(style.markerRadius)||style.markerRadius<=0.) style.markerRadius=2.4;
    }
};
EffectLayer::EffectLayer(const EffectStyle& s) : data_(new State(s)) {}
EffectLayer::~EffectLayer() = default;

void EffectLayer::setHalo(quint64 id, const Halo& spec) {
    const auto& s=data_->style;
    if(spec.percent<0 || spec.percent<s.haloThreshold || spec.iconRadius<=0 ||
       !std::isfinite(spec.iconRadius) || !std::isfinite(spec.center.x()) || !std::isfinite(spec.center.y())) {
        removeHalo(id); return;
    }
    const auto existing=data_->halos.constFind(id);
    if(existing!=data_->halos.cend() && existing->spec.center==spec.center &&
       existing->spec.iconRadius==spec.iconRadius && existing->spec.percent==spec.percent) return;
    const qreal u=qMin(spec.percent,100)/100.;
    const auto r=spec.iconRadius, outer=r+4+8*u;
    QRadialGradient g(spec.center,outer);
    const auto transparent=fade(s.haloColor,0);
    g.setColorAt(0,transparent);
    g.setColorAt(qMax(.0,(r-1)/outer),transparent);
    g.setColorAt((r+2)/outer,fade(s.haloColor,qRound(16+59*u)));
    g.setColorAt(1,transparent);
    data_->halos.insert(id,{spec,QBrush(g),QRectF(spec.center.x()-outer,spec.center.y()-outer,2*outer,2*outer)});
}

void EffectLayer::setFlow(quint64 id, const Flow& spec) {
    auto existing = data_->flows.find(id);
    if (existing != data_->flows.end() && existing->path == spec.path) {
        existing->phaseMs = spec.phaseMs % 2480;
        existing->reverse = spec.reverse;
        return;
    }
    Track track;
    track.path = spec.path;
    track.phaseMs=spec.phaseMs%2480;
    track.reverse=spec.reverse;
    track.bounds=spec.path.controlPointRect();
    // Flatten once only on geometry change. Keep separate subpaths disconnected.
    for(const auto& part:spec.path.toSubpathPolygons()) {
        for(int i=1;i<part.size();++i) {
            const auto delta=part[i]-part[i-1];
            const qreal len=std::hypot(delta.x(),delta.y());
            if(len<=0 || !std::isfinite(len)) continue;
            track.length+=len;
            track.legs.append({part[i-1],delta,track.length,1./len});
        }
    }
    if(track.length<1 || !std::isfinite(track.length)) {removeFlow(id); return;}
    data_->flows.insert(id,std::move(track));
    data_->flowRegionDirty=true;
}
void EffectLayer::removeHalo(quint64 id) {data_->halos.remove(id);}
void EffectLayer::removeFlow(quint64 id) {
    if(data_->flows.remove(id)) data_->flowRegionDirty=true;
}
void EffectLayer::clear() {
    data_->halos.clear();
    data_->flows.clear();
    data_->flowRegionDirty=true;
}

QRegion EffectLayer::flowUpdateRegion(const QTransform& sceneToViewport, const QRect& viewport) const
{
    auto& state = *data_;
    if (!state.flowRegionDirty && state.flowTransform == sceneToViewport && state.flowViewport == viewport)
        return state.flowRegion;
    state.flowRegionDirty = false;
    state.flowTransform = sceneToViewport;
    state.flowViewport = viewport;
    state.flowRegion = {};
    const auto lod = QStyleOptionGraphicsItem::levelOfDetailFromTransform(sceneToViewport);
    if (lod < .20 || viewport.isEmpty())
        return {};
    const qreal radius = qMax(qreal(4.5), state.style.markerRadius) / lod;
    for (const auto& flow : qAsConst(state.flows)) {
        const auto path = flow.bounds.adjusted(-radius, -radius, radius, radius);
        const auto pixels = sceneToViewport.mapRect(path).adjusted(-2, -2, 2, 2);
        state.flowRegion += pixels.intersected(QRectF(viewport)).toAlignedRect();
    }
    return state.flowRegion;
}

void EffectLayer::paint(QPainter& p,const QRectF& visible,qint64 time,unsigned parts) const {
    const auto lod=QStyleOptionGraphicsItem::levelOfDetailFromTransform(p.worldTransform());
    const auto& state=*data_;
    const bool halos=(parts&Halos)&&lod>=.40&&!state.halos.isEmpty();
    const bool flows=(parts&Flows)&&lod>=.20&&!state.flows.isEmpty();
    if(!halos&&!flows) return;
    p.save(); p.setPen(Qt::NoPen);
    if(halos) for(auto it=state.halos.cbegin();it!=state.halos.cend();++it) {
        if(!visible.intersects(it->bounds)) continue;
        p.setBrush(it->brush); p.drawEllipse(it->bounds);
    }
    if(flows) {
        const auto scale=1./lod, r=state.style.markerRadius*scale;
        const auto pad=qMax<qreal>(15,state.style.markerRadius+12)*scale;
        const auto expanded=visible.adjusted(-pad,-pad,pad,pad);
        const auto tick=time%2480;
        for(auto it=state.flows.cbegin();it!=state.flows.cend();++it) {
            const auto b=it->bounds;
            // Inclusive tests also preserve exactly vertical/horizontal paths.
            if(b.right()<expanded.left() || b.left()>expanded.right() ||
               b.bottom()<expanded.top() || b.top()>expanded.bottom()) continue;
            auto relative=(tick+it->phaseMs)%2480;
            if(relative<0) relative+=2480;
            const qreal t=qreal(relative)/2480., direction=it->reverse?-1.:1.;
            const qreal d=it->length*(it->reverse?1.-t:t);
            for(int dot=state.style.trailDots;dot>0;--dot) {
                const auto trail=d-direction*dot*3.*scale;
                if(trail<0||trail>it->length) continue;
                p.setBrush(state.trails[dot-1]);
                p.drawEllipse(it->position(trail),(2.1-dot*.25)*scale,(4.5-dot*.38)*scale);
            }
            p.setBrush(state.marker); p.drawEllipse(it->position(d),r,r);
        }
    }
    p.restore();
}
}} // namespace vizkit::topology
