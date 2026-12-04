#pragma once
#include <QLineF>
#include <QPainterPath>
#include <QPolygonF>

namespace vizkit { namespace topology {
inline QPainterPath linkPath(const QPointF& source,const QPointF& dest) {
    const QLineF axis(source,dest);
    const auto inset=axis.length()>0?qMin(.48,21./axis.length()):0.;
    QPainterPath path(axis.pointAt(inset));
    path.lineTo(axis.pointAt(1-inset));
    return path;
}

inline QVector<QPolygonF> arrowheads(const QPainterPath& path,bool forward,bool reverse) {
    const QLineF axis(path.pointAtPercent(0),path.pointAtPercent(1));
    if(axis.length()<16) return {};
    const auto unit=(axis.p2()-axis.p1())/axis.length();
    const QPointF normal(-unit.y(),unit.x());
    QVector<QPolygonF> heads;
    const auto arrow=[&](const QPointF& tip,const QPointF& direction) {
        heads.append(QPolygonF({tip,tip-13*direction+6*normal,tip-13*direction-6*normal}));
    };
    if(forward) arrow(axis.p2()-2*unit,unit);
    if(reverse) arrow(axis.p1()+2*unit,-unit);
    return heads;
}

inline qreal linkWidth(int pairs) { return 1.6+.85*qBound(0,pairs-1,5); }
}} // namespace vizkit::topology
