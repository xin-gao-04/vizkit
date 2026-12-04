#include <vizkit/topology/Layout.h>
#include <cmath>
#include <algorithm>
#include <QLineF>

namespace vizkit { namespace topology {
namespace {
using Type=vizkit::topology::NetworkTopologyType;
constexpr qreal pi=3.14159265358979323846;
constexpr qreal spacing=160;
constexpr qreal lineSpacing=270;

bool freeAt(const Positions& points,const QPointF& point) {
    for(const auto& p:points)
        if(QLineF(p,point).length()<132) return false;
    return true;
}

QPointF polar(qreal radius,qreal angle) {
    return {radius*std::cos(angle),radius*std::sin(angle)};
}

QPointF circleSlot(const Positions& points,const QStringList& neighbors,qreal baseRadius) {
    if(neighbors.size()==2&&points.contains(neighbors[0])&&points.contains(neighbors[1])) {
        const auto a=points.value(neighbors[0]),b=points.value(neighbors[1]);
        const qreal first=std::atan2(a.y(),a.x()),second=std::atan2(b.y(),b.x());
        const qreal delta=std::remainder(second-first,2*pi);
        for(qreal radius=baseRadius;;radius+=spacing) {
            const auto candidate=polar(radius,first+delta/2);
            if(freeAt(points,candidate)) return candidate;
        }
    }
    QVector<qreal> angles;
    for(const auto& p:points)
        if(QLineF(QPointF(),p).length()>1) angles.append(std::atan2(p.y(),p.x()));
    std::sort(angles.begin(),angles.end());
    qreal angle=-pi/2,largestGap=0;
    for(int i=0;i<angles.size();++i) {
        const auto start=angles.at(i);
        const auto end=i+1<angles.size()?angles.at(i+1):angles.first()+2*pi;
        if(end-start>largestGap) { largestGap=end-start; angle=(start+end)/2; }
    }
    for(qreal radius=baseRadius;;radius+=spacing) {
        const auto candidate=polar(radius,angle);
        if(freeAt(points,candidate)) return candidate;
    }
}

QPointF lineSlot(const Positions& points,const QStringList& neighbors) {
    if(points.isEmpty()) return {};
    qreal left=0,right=0;
    for(const auto& point:points) {
        left=qMin(left,point.x());
        right=qMax(right,point.x());
    }
    if(neighbors.size()==1&&points.contains(neighbors.first())) {
        const auto x=points.value(neighbors.first()).x();
        if(x==left) return {left-lineSpacing,0};
        if(x==right) return {right+lineSpacing,0};
    }
    if(neighbors.size()==2&&points.contains(neighbors[0])&&points.contains(neighbors[1])) {
        const auto midpoint=(points.value(neighbors[0])+points.value(neighbors[1]))/2;
        if(freeAt(points,midpoint)) return midpoint;
    }
    return {right+lineSpacing,0};
}

Positions treePositions(const vizkit::topology::NetworkShape& shape,const QString& hub,Positions points) {
    QVector<QStringList> layers;
    QHash<QString,QString> parent;
    QHash<QString,int> depth;
    for(const auto& seed:QStringList{shape.root(hub)}+shape.ids) {
        if(seed.isEmpty()||depth.contains(seed)) continue;
        depth.insert(seed,0);
        QStringList queue{seed};
        for(int i=0;i<queue.size();++i) {
            const auto id=queue.at(i);
            const int level=depth.value(id);
            while(layers.size()<=level) layers.append(QStringList());
            layers[level].append(id);
            for(const auto& child:shape.neighbors.value(id)) {
                if(depth.contains(child)) continue;
                depth.insert(child,level+1);
                parent.insert(child,id);
                queue.append(child);
            }
        }
    }
    const bool initial=points.isEmpty();
    for(int level=0;level<layers.size();++level) {
        const auto& row=layers.at(level);
        for(int i=0;i<row.size();++i) {
            const auto& id=row.at(i);
            if(points.contains(id)) continue;
            const auto prior=points.constFind(parent.value(id));
            const qreal x=initial?(i-(row.size()-1)/2.)*spacing:
                prior==points.cend()?0:prior.value().x();
            const qreal y=initial||prior==points.cend()?level*155:prior.value().y()+155;
            QPointF candidate(x,y);
            for(int step=1;!freeAt(points,candidate);++step)
                candidate.setX(x+((step%2)?1:-1)*((step+1)/2)*spacing);
            points.insert(id,candidate);
        }
    }
    return points;
}
}

Positions positions(const vizkit::topology::DisplayGraph& graph,Type type,const QString& hub,const Positions& previous) {
    const vizkit::topology::NetworkShape shape(graph);
    Positions points;
    for(const auto& id:shape.ids)
        if(previous.contains(id)) points.insert(id,previous.value(id));
    if(type==Type::Tree) return treePositions(shape,hub,std::move(points));

    auto order=type==Type::Ring||type==Type::Bus?shape.walk(type==Type::Ring):shape.ids;
    const bool initial=points.isEmpty();
    if(type==Type::Star&&order.removeOne(hub)&&!points.contains(hub))
        points.insert(hub,freeAt(points,{})?QPointF():circleSlot(points,{},205));
    const int count=order.size();
    const qreal radius=qMax(type==Type::Star?225.:205.,spacing*count/(2*pi));
    qreal baseRadius=radius;
    if(!initial) {
        // Keep the first ring usable; larger inputs spill into another ring.
        for(const auto& point:points) {
            const auto distance=QLineF(QPointF(),point).length();
            if(distance>1) baseRadius=qMin(baseRadius,distance);
        }
    }
    const int columns=initial?qMax(1,int(std::ceil(std::sqrt(count)))):0;
    for(int i=0;i<count;++i) {
        const auto& id=order.at(i);
        if(points.contains(id)) continue;
        QPointF point;
        if(type==Type::Bus||type==Type::PointToPoint) {
            point=initial?QPointF((i-(count-1)/2.)*(type==Type::Bus?lineSpacing:spacing),0):lineSlot(points,shape.neighbors.value(id));
        } else if(type==Type::Custom) {
            if(initial) point={(i%columns-(columns-1)/2.)*spacing,(i/columns)*spacing};
            else {
                for(int slot=0;;++slot) {
                    point={qreal(slot%8)*spacing,qreal(slot/8)*spacing};
                    if(freeAt(points,point)) break;
                }
            }
        } else {
            point=initial?polar(radius,2*pi*i/count-pi/2):
                circleSlot(points,type==Type::Ring?shape.neighbors.value(id):QStringList(),baseRadius);
        }
        points.insert(id,point);
    }
    return points;
}

QRectF panelBounds(const Positions& positions) {
    QRectF bounds(-365,-265,730,575);
    for(const auto& point:positions)
        bounds|=QRectF(point.x()-100,point.y()-100,200,196);
    return bounds;
}

QVector<QRectF> tilePanels(const QVector<QRectF>& panels) {
    QVector<QRectF> result;
    qreal y=0;
    constexpr int columns=4;
    for(int i=0;i<panels.size();i+=columns) {
        qreal x=0,height=0;
        for(int j=i;j<qMin(i+columns,panels.size());++j) {
            const auto size=panels.at(j).size();
            result.append(QRectF(QPointF(x,y),size));
            x+=size.width()+28;
            height=qMax(height,size.height());
        }
        y+=height+28;
    }
    return result;
}
}} // namespace vizkit::topology
