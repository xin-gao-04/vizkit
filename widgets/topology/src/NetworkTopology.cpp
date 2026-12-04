#include <vizkit/topology/NetworkTopology.h>

namespace vizkit { namespace topology {
namespace {
using Type=NetworkTopologyType;

// Add alternate spellings to their existing rows. Add a row and a layout
// only for a distinct topology.
const TopologyInfo types[]={
    {Type::Star,u8"\u661f\u578b","Star",{"star",u8"\u661f\u578b",u8"\u661f\u5f62","hub"}},
    {Type::Mesh,u8"\u7f51\u72b6","Mesh",{"mesh","full mesh","fullmesh",u8"\u7f51\u72b6",u8"\u7f51\u683c",u8"\u5168\u8fde\u63a5"}},
    {Type::Ring,u8"\u73af\u5f62","Ring",{"ring",u8"\u73af\u5f62",u8"\u73af\u578b"}},
    {Type::Bus,u8"\u603b\u7ebf","Bus",{"bus","line","chain",u8"\u603b\u7ebf",u8"\u94fe\u5f0f"}},
    {Type::Tree,u8"\u6811\u5f62","Tree",{"tree","hierarchical",u8"\u6811\u5f62",u8"\u6811\u72b6",u8"\u5c42\u6b21"}},
    {Type::PointToPoint,u8"\u70b9\u5bf9\u70b9","Point-to-point",{"p2p","pointtopoint","point to point",u8"\u70b9\u5bf9\u70b9"}},
    {Type::Custom,u8"\u81ea\u5b9a\u4e49","Custom",{}}
};

QString normalized(const QString& value) {
    QString result;
    for(QChar c:value.toCaseFolded())
        if(!c.isSpace()&&c!='_'&&c!='-') result.append(c);
    return result;
}
}

const TopologyInfo& topologyInfo(NetworkTopologyType type) {
    for(const auto& row:types) if(row.type==type) return row;
    return types[sizeof types/sizeof *types-1];
}

NetworkTopologyType classifyTopology(const QString& value) {
    const auto key=normalized(value);
    for(const auto& row:types)
        for(const auto* alias:row.aliases)
            if(key==normalized(QString::fromUtf8(alias))) return row.type;
    return Type::Custom;
}

NetworkShape::NetworkShape(const DisplayGraph& graph) {
    for(const auto& node:graph.nodes) {
        ids.append(node.id);
        neighbors.insert(node.id,{});
    }
    ids.sort();
    QHash<QString,QSet<QString>> adjacent;
    for(const auto& edge:graph.edges) {
        const auto& a=edge.first.nodeId;
        const auto& b=edge.second.nodeId;
        if(a==b||!neighbors.contains(a)||!neighbors.contains(b)) continue;
        incoming.insert(b);
        if(adjacent[a].contains(b)) continue;
        adjacent[a].insert(b);
        adjacent[b].insert(a);
        ++edges;
    }
    for(const auto& id:ids) {
        auto& list=neighbors[id];
        for(const auto& neighbor:adjacent.value(id)) list.append(neighbor);
        list.sort();
    }
}

QString NetworkShape::highestDegree() const {
    QString best;
    int degree=-1;
    for(const auto& id:ids) {
        const int size=neighbors.value(id).size();
        if(size>degree) { best=id; degree=size; }
    }
    return best;
}

QString NetworkShape::root(const QString& hub) const {
    if(neighbors.contains(hub)) return hub;
    for(const auto& id:ids) if(!incoming.contains(id)) return id;
    return ids.value(0);
}

QStringList NetworkShape::walk(bool cycle) const {
    QString start=ids.value(0);
    if(!cycle) {
        for(const auto& id:ids)
            if(neighbors.value(id).size()==1) { start=id; break; }
    }
    QStringList order;
    QSet<QString> used;
    for(const auto& seed:QStringList{start}+ids) {
        auto current=seed;
        while(!current.isEmpty()&&!used.contains(current)) {
            order.append(current);
            used.insert(current);
            QString next;
            for(const auto& neighbor:neighbors.value(current))
                if(!used.contains(neighbor)) { next=neighbor; break; }
            current=next;
        }
    }
    return order;
}

NetworkTopologyType NetworkShape::infer() const {
    const int count=ids.size();
    if(count==2) return Type::PointToPoint;
    if(count<3) return Type::Custom;
    QStringList queue{ids.first()};
    QSet<QString> seen{ids.first()};
    int leaves=0, degreeTwo=0;
    for(int i=0;i<queue.size();++i) {
        const auto list=neighbors.value(queue.at(i));
        leaves+=list.size()==1;
        degreeTwo+=list.size()==2;
        for(const auto& id:list) if(!seen.contains(id)) { seen.insert(id); queue.append(id); }
    }
    if(seen.size()!=count) return Type::Custom;
    if(edges==count-1&&neighbors.value(highestDegree()).size()==count-1) return Type::Star;
    if(degreeTwo==count) return Type::Ring;
    if(leaves==2&&degreeTwo==count-2) return Type::Bus;
    if(edges==count-1) return Type::Tree;
    // Dense means at least two thirds of all possible undirected node pairs.
    if(6LL*edges>=2LL*count*(count-1)) return Type::Mesh;
    return Type::Custom;
}
}} // namespace vizkit::topology
