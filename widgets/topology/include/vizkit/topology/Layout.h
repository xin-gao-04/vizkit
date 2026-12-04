#pragma once
#include <vizkit/topology/NetworkTopology.h>
#include <QRectF>

namespace vizkit { namespace topology {
using Positions=QHash<QString,QPointF>;

// Coordinates are local to a network. Existing keys are copied verbatim.
Positions positions(const vizkit::topology::DisplayGraph&,vizkit::topology::NetworkTopologyType,
                    const QString& hub,const Positions& previous={});
QRectF panelBounds(const Positions&);
QVector<QRectF> tilePanels(const QVector<QRectF>& localPanels);
}} // namespace vizkit::topology
