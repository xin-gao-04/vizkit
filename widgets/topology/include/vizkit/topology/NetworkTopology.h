#pragma once
#include <vizkit/topology/DisplayGraph.h>
#include <QSet>
#include <QStringList>
#include <vector>

namespace vizkit { namespace topology {
enum class NetworkTopologyType { Star, Mesh, Ring, Bus, Tree, PointToPoint, Custom };

struct TopologyInfo {
    NetworkTopologyType type;
    const char* chinese;
    const char* english;
    std::vector<const char*> aliases;
};

const TopologyInfo& topologyInfo(NetworkTopologyType type);
NetworkTopologyType classifyTopology(const QString& value);

struct NetworkShape {
    explicit NetworkShape(const DisplayGraph&);
    QStringList ids;
    QHash<QString, QStringList> neighbors;
    QSet<QString> incoming;
    int edges=0;

    NetworkTopologyType infer() const;
    QString highestDegree() const;
    QString root(const QString& hub) const;
    QStringList walk(bool cycle) const;
};
}} // namespace vizkit::topology
