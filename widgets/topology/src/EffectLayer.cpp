#include <vizkit/topology/EffectLayer.h>
#include <QPainter>
#include <QImage>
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
constexpr qreal nodeRadius = 54.;
constexpr qreal linkRadius = 26.;

struct HeatNode {
    QPointF center;
    qreal heat;
};
struct HeatLink {
    QPainterPath path;
    QList<QPolygonF> parts;
    qreal heat;
};

QRgb heatColor(qreal value) {
    const QColor green(48,186,112), yellow(254,210,55), red(237,70,38);
    const bool warm=value>=.55;
    const auto& a=warm?yellow:green;
    const auto& b=warm?red:yellow;
    const qreal t=warm?(value-.55)/.45:qMax(0.,(value-.20)/.35);
    auto at=[t](int x,int y){return qRound(x+(y-x)*t);};
    return qPremultiply(qRgba(at(a.red(),b.red()),at(a.green(),b.green()),
                             at(a.blue(),b.blue()),qRound(192*value*value)));
}
struct Leg {
    QPointF start;
    QPointF delta;
    qreal end, invLength;
};
struct Track {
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

struct HeatField::State {
    QMap<quint64,HeatNode> nodes;
    QMap<quint64,HeatLink> links;
    QRectF bounds;
    QImage image;
    bool dirty = true;

    void rebuild() {
        dirty=false;
        bounds={};
        image={};
        for(const auto& node:nodes)
            bounds |= QRectF(node.center,node.center).adjusted(-nodeRadius,-nodeRadius,nodeRadius,nodeRadius);
        for(const auto& link:links)
            bounds |= link.path.controlPointRect().adjusted(-linkRadius,-linkRadius,linkRadius,linkRadius);
        if(bounds.isEmpty()) return;

        // One cell per two scene units, with a fixed upper bound on the raster size.
        const qreal step=qMax(2.,qMax(bounds.width()/768.,bounds.height()/512.));
        const int width=qCeil(bounds.width()/step), height=qCeil(bounds.height()/step);
        bounds.setSize(QSizeF(width*step,height*step));
        QVector<float> field(width*height,0.f);
        const auto splat=[&](QPointF a,QPointF b,qreal radius,qreal heat) {
            const QPointF start=(a-bounds.topLeft())/step, end=(b-bounds.topLeft())/step;
            const QPointF delta=end-start;
            const qreal lengthSquared=QPointF::dotProduct(delta,delta);
            const qreal invLengthSquared=lengthSquared>0.?1./lengthSquared:0.;
            const qreal reach=radius/step, invRadiusSquared=1./(reach*reach);
            const int left=qMax(0,qFloor(qMin(start.x(),end.x())-reach));
            const int right=qMin(width-1,qCeil(qMax(start.x(),end.x())+reach));
            const int top=qMax(0,qFloor(qMin(start.y(),end.y())-reach));
            const int bottom=qMin(height-1,qCeil(qMax(start.y(),end.y())+reach));
            for(int y=top;y<=bottom;++y) for(int x=left;x<=right;++x) {
                const QPointF offset(x+.5-start.x(),y+.5-start.y());
                const qreal along=qBound(0.,QPointF::dotProduct(offset,delta)*invLengthSquared,1.);
                const QPointF distance=offset-delta*along;
                const qreal falloff=1.-QPointF::dotProduct(distance,distance)*invRadiusSquared;
                if(falloff<=0.) continue;
                const auto contribution=float(heat*falloff*falloff*(3.-2.*falloff));
                // Max keeps a crossing of cool links as cool as its strongest link.
                auto& cell=field[y*width+x];
                cell=qMax(cell,contribution);
            }
        };
        for(const auto& node:nodes) splat(node.center,node.center,nodeRadius,node.heat);
        for(const auto& link:links) for(const auto& part:link.parts)
            for(int i=1;i<part.size();++i) splat(part[i-1],part[i],linkRadius,link.heat);

        image=QImage(width,height,QImage::Format_ARGB32_Premultiplied);
        QRgb palette[256];
        for(int i=0;i<256;++i) palette[i]=heatColor(i/255.);
        for(int y=0;y<height;++y) {
            auto* row=reinterpret_cast<QRgb*>(image.scanLine(y));
            for(int x=0;x<width;++x) row[x]=palette[qRound(field[y*width+x]*255.)];
        }
    }
};

HeatField::HeatField() : data_(new State) {}
HeatField::~HeatField() = default;

void HeatField::setNode(quint64 id,const QPointF& center,qreal heat) {
    if(!(heat>0.)||!std::isfinite(center.x())||!std::isfinite(center.y())) {removeNode(id); return;}
    heat=qMin(heat,1.);
    const auto existing=data_->nodes.constFind(id);
    if(existing!=data_->nodes.cend()&&existing->center==center&&existing->heat==heat) return;
    data_->nodes.insert(id,{center,heat});
    data_->dirty=true;
}

void HeatField::setLink(quint64 id,const QPainterPath& path,qreal heat) {
    if(!(heat>0.)||path.isEmpty()) {removeLink(id); return;}
    heat=qMin(heat,1.);
    auto existing=data_->links.find(id);
    if(existing!=data_->links.end()&&existing->path==path) {
        if(existing->heat==heat) return;
        existing->heat=heat;
    } else {
        data_->links.insert(id,{path,path.toSubpathPolygons(),heat});
    }
    data_->dirty=true;
}

void HeatField::removeNode(quint64 id) {if(data_->nodes.remove(id)) data_->dirty=true;}
void HeatField::removeLink(quint64 id) {if(data_->links.remove(id)) data_->dirty=true;}
void HeatField::clear() {
    data_->nodes.clear();
    data_->links.clear();
    data_->image={};
    data_->bounds={};
    data_->dirty=false;
}

void HeatField::paint(QPainter& p,const QRectF& visible) const {
    if(data_->dirty) data_->rebuild();
    if(data_->image.isNull()||!visible.intersects(data_->bounds)) return;
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(data_->bounds,data_->image);
    p.restore();
}

struct EffectLayer::State {
    EffectStyle style;
    QMap<quint64,Glow> halos;
    QMap<quint64,Track> flows;
    QBrush trails[3];
    QBrush marker;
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
    Track track;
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
}
void EffectLayer::removeHalo(quint64 id) {data_->halos.remove(id);}
void EffectLayer::removeFlow(quint64 id) {data_->flows.remove(id);}
void EffectLayer::clear() {data_->halos.clear(); data_->flows.clear();}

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
